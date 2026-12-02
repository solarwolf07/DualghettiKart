// DualghettiKart: settings menu on the bottom screen. See DuoBottomMenu.h.
// Ported from Dualkinian (soh/soh/Enhancements/DualScreenHUD/DuoBottomMenu.cpp), including its on-device
// fixes: 1.25x menu scale by default, no scroll bars, touch (tap / drag-to-scroll / hold-to-drag) and
// controller navigation (D-pad/stick, A/B, L/R tabs, L2/R2 sections).
//
// libultraship draws all ImGui (including the game picture itself) in one context onto the main window. To
// move only the settings menu, Menu::Draw calls DuoBottomMenu_Draw, which switches to a second ImGui context
// that shares the main font atlas, runs the menu's normal drawing code there at the bottom screen's size,
// renders the result into our own GL texture with ImGui's OpenGL3 backend (the one libultraship uses), and
// hands the texture to DualScreen_PresentFrame.
#include "DuoBottomMenu.h"

#include "DualScreen.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <ship/Context.h>
#include <ship/controller/controldeck/ControlDeck.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "port/ui/UIWidgets.h"

void DuoBottomMenu_ApplyDefaultMenuScale() {
    // Bigger menu text on the Duo: 1.25x, as Dualkinian settled on after on-device testing. SpaghettiKart only
    // applies Menu Scale with the "Stretched" menu extent, so that is selected too. Applied once; afterwards
    // both settings are the user's to change.
    if (CVarGetInteger("gDuo.MenuScaleDefaultApplied", 0) >= 1) {
        return;
    }
    CVarSetInteger("gSettings.Menu.Extent", UIWidgets::MenuExtent::Stretched);
    CVarSetFloat("gSettings.Menu.Scale", 1.25f);
    CVarSetInteger("gDuo.MenuScaleDefaultApplied", 1);
    CVarSave();
}

#if defined(__ANDROID__)

#include <imgui_impl_opengl3.h>
#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <jni.h>

#include <algorithm>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <mutex>
#include <vector>

namespace {

constexpr int32_t kGameInputBlockId = 0xD0A1; // arbitrary id, unique to this feature
constexpr float kTapSlopPixels = 24.0f;       // finger movement beyond this turns a tap into a scroll
constexpr long long kLongPressMs = 350;       // holding still this long turns a touch into a mouse drag

// Touch events from the bottom screen's SurfaceView (Android UI thread), consumed on the game thread.
struct TouchEvent {
    int action; // MotionEvent.ACTION_DOWN = 0, UP = 1, MOVE = 2, CANCEL = 3
    float x;
    float y;
};
std::mutex sTouchMutex;
std::vector<TouchEvent> sTouchQueue;

ImGuiContext* sContext = nullptr;
GLuint sFbo = 0;
GLuint sTexture = 0;
int32_t sTexWidth = 0;
int32_t sTexHeight = 0;

// Touch state (game thread only).
enum class TouchMode { None, Pending, Scroll, Drag };
TouchMode sTouchMode = TouchMode::None;
float sStartX = 0.0f, sStartY = 0.0f, sCurX = 0.0f, sCurY = 0.0f, sLastScrollY = 0.0f;
float sScrollAccum = 0.0f;   // finger movement (pixels) to apply as scrolling this frame
ImGuiID sScrollWindowId = 0; // panel being scrolled by the current drag
std::chrono::steady_clock::time_point sDownTime;
float sLastSentX = -FLT_MAX, sLastSentY = -FLT_MAX;

// Controller state for edge detection.
uint32_t sFrame = 0;         // counts UpdateGameInputBlock calls (one per frame)
uint32_t sLastMenuFrame = 0; // last frame the bottom menu was drawn
bool sPrevL = false, sPrevR = false, sPrevZL = false, sPrevZR = false, sPrevB = false;
bool sBPressedWhileIdle = false;
bool sRequestNavInit = false; // put controller focus on the first option at the next menu frame
bool sDrawingOnBottom = false;

std::vector<TouchEvent> TakeTouchEvents() {
    std::vector<TouchEvent> events;
    std::lock_guard<std::mutex> lock(sTouchMutex);
    events.swap(sTouchQueue);
    return events;
}

bool MenuOnBottomEnabled() {
    return CVarGetInteger(CVAR_DUO_MENU_ON_BOTTOM, 1) != 0;
}

bool EnsureRenderTarget(int32_t width, int32_t height) {
    if (sFbo != 0 && width == sTexWidth && height == sTexHeight) {
        return true;
    }
    GLint prevTexture = 0;
    GLint prevFbo = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTexture);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);

    if (sTexture == 0) {
        glGenTextures(1, &sTexture);
    }
    glBindTexture(GL_TEXTURE_2D, sTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (sFbo == 0) {
        glGenFramebuffers(1, &sFbo);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, sFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTexture, 0);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint) prevFbo);
    glBindTexture(GL_TEXTURE_2D, (GLuint) prevTexture);

    sTexWidth = width;
    sTexHeight = height;
    return complete;
}

void SendMousePos(ImGuiIO& io, float x, float y) {
    if (x != sLastSentX || y != sLastSentY) {
        io.AddMousePosEvent(x, y);
        sLastSentX = x;
        sLastSentY = y;
    }
}

// Turns this frame's touch events into at most one mouse move plus button changes, so ImGui's input queue
// never builds up a backlog (it processes a move and a button/wheel change in separate frames).
//   tap                       -> click where the finger went down
//   drag                      -> scroll the panel under the finger, 1:1 (see ApplyTouchScroll)
//   hold still, then drag     -> real mouse drag (for sliders)
void FeedTouch(ImGuiIO& io) {
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    const auto now = std::chrono::steady_clock::now();
    bool pressNow = false;
    bool releaseNow = false;

    for (const TouchEvent& ev : TakeTouchEvents()) {
        switch (ev.action) {
            case 0: // DOWN
                sTouchMode = TouchMode::Pending;
                sStartX = sCurX = ev.x;
                sStartY = sCurY = ev.y;
                sDownTime = now;
                sScrollWindowId = 0;
                break;
            case 2: // MOVE
                if (sTouchMode == TouchMode::None) {
                    break;
                }
                sCurX = ev.x;
                sCurY = ev.y;
                if (sTouchMode == TouchMode::Pending &&
                    (std::fabs(sCurX - sStartX) > kTapSlopPixels || std::fabs(sCurY - sStartY) > kTapSlopPixels)) {
                    sTouchMode = TouchMode::Scroll;
                    sLastScrollY = sStartY;
                }
                if (sTouchMode == TouchMode::Scroll) {
                    sScrollAccum += sCurY - sLastScrollY;
                    sLastScrollY = sCurY;
                }
                break;
            case 1: // UP
                if (sTouchMode == TouchMode::Pending) {
                    pressNow = true; // tap: press and release at the down position
                    releaseNow = true;
                } else if (sTouchMode == TouchMode::Drag) {
                    releaseNow = true;
                }
                sTouchMode = TouchMode::None;
                break;
            default: // CANCEL
                if (sTouchMode == TouchMode::Drag) {
                    releaseNow = true;
                }
                sTouchMode = TouchMode::None;
                break;
        }
    }

    // Held still long enough: becomes a mouse drag (press now, follow the finger, release on lift).
    if (sTouchMode == TouchMode::Pending &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - sDownTime).count() >= kLongPressMs) {
        sTouchMode = TouchMode::Drag;
        pressNow = true;
    }

    if (pressNow) {
        SendMousePos(io, sStartX, sStartY);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    }
    if (sTouchMode == TouchMode::Drag) {
        SendMousePos(io, sCurX, sCurY);
    } else if (sTouchMode == TouchMode::Pending || sTouchMode == TouchMode::Scroll) {
        SendMousePos(io, sStartX, sStartY); // hover stays where the finger went down
    }
    if (releaseNow) {
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    }
    if (sTouchMode == TouchMode::None && !pressNow && !releaseNow) {
        SendMousePos(io, -FLT_MAX, -FLT_MAX); // no finger: no hover highlight
    }
}

// Scrolls the panel under the finger by this frame's finger movement. Call between NewFrame and drawing.
void ApplyTouchScroll() {
    if (sTouchMode != TouchMode::Scroll) {
        sScrollAccum = 0.0f;
        return;
    }
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* window = sScrollWindowId != 0 ? ImGui::FindWindowByID(sScrollWindowId) : nullptr;
    if (window == nullptr) {
        // The innermost panel under the finger that can actually scroll.
        window = g.HoveredWindow;
        while (window != nullptr && window->ScrollMax.y <= 0.0f) {
            window = window->ParentWindow;
        }
        sScrollWindowId = window != nullptr ? window->ID : 0;
    }
    if (window != nullptr && sScrollAccum != 0.0f) {
        ImGui::SetScrollY(window, window->Scroll.y - sScrollAccum);
    }
    sScrollAccum = 0.0f;
}

bool ReadButton(SDL_GameController* gc, SDL_GameControllerButton button) {
    return SDL_GameControllerGetButton(gc, button) != 0;
}

// Physical controller buttons (SDL game controllers, the same devices the game reads) become ImGui gamepad
// navigation keys for the bottom-screen context. L/R, L2/R2 and B are handled here directly.
void FeedGamepad(ImGuiIO& io, const DuoBottomMenuHooks& hooks, bool& closeRequested) {
    const bool swapAB = CVarGetInteger(CVAR_DUO_MENU_SWAP_AB, 0) != 0;
    bool up = false, down = false, left = false, right = false, a = false, b = false, x = false, y = false;
    bool l = false, r = false, zl = false, zr = false;
    float leftX = 0.0f;
    float leftY = 0.0f;

    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i)) {
            continue;
        }
        SDL_GameController* gc = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (gc == nullptr) {
            gc = SDL_GameControllerOpen(i); // kept open; SDL reference-counts controllers
        }
        if (gc == nullptr) {
            continue;
        }
        up |= ReadButton(gc, SDL_CONTROLLER_BUTTON_DPAD_UP);
        down |= ReadButton(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        left |= ReadButton(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        right |= ReadButton(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        a |= ReadButton(gc, SDL_CONTROLLER_BUTTON_A);
        b |= ReadButton(gc, SDL_CONTROLLER_BUTTON_B);
        x |= ReadButton(gc, SDL_CONTROLLER_BUTTON_X);
        y |= ReadButton(gc, SDL_CONTROLLER_BUTTON_Y);
        l |= ReadButton(gc, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        r |= ReadButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        zl |= SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
        zr |= SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
        float sx = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
        float sy = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
        if (std::fabs(sx) > std::fabs(leftX)) {
            leftX = sx;
        }
        if (std::fabs(sy) > std::fabs(leftY)) {
            leftY = sy;
        }
    }
    if (swapAB) {
        std::swap(a, b);
    }

    // First frame after the menu (re)appears: take the current state as the baseline, so buttons still
    // held from before don't count as new presses.
    if (sLastMenuFrame + 1 != sFrame) {
        sRequestNavInit = true;
        sPrevL = l;
        sPrevR = r;
        sPrevZL = zl;
        sPrevZR = zr;
        sPrevB = b;
        sBPressedWhileIdle = false;
    }
    sLastMenuFrame = sFrame;

    int headerStep = (l && !sPrevL ? -1 : 0) + (r && !sPrevR ? 1 : 0);
    int sidebarStep = (zl && !sPrevZL ? -1 : 0) + (zr && !sPrevZR ? 1 : 0);
    if ((headerStep != 0 || sidebarStep != 0) && hooks.step) {
        hooks.step(headerStep, sidebarStep);
        sRequestNavInit = true;
    }

    // B: ImGui's "back" (leaves a widget being edited). Releasing B also closes the menu if it was pressed
    // while nothing was being edited and no popup was open (state from the previous frame).
    ImGuiContext& g = *ImGui::GetCurrentContext();
    if (b && !sPrevB) {
        sBPressedWhileIdle = g.ActiveId == 0 && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    }
    if (!b && sPrevB && sBPressedWhileIdle) {
        closeRequested = true;
        sBPressedWhileIdle = false;
    }
    sPrevL = l;
    sPrevR = r;
    sPrevZL = zl;
    sPrevZR = zr;
    sPrevB = b;

    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, up); // ImGui ignores repeats of the same state
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, right);
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, a);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, b);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, x);
    io.AddKeyEvent(ImGuiKey_GamepadFaceUp, y);
    auto stick = [](float v) {
        const float deadZone = 0.35f;
        return v > deadZone ? std::min(1.0f, (v - deadZone) / (1.0f - deadZone)) : 0.0f;
    };
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickLeft, stick(-leftX) > 0.0f, stick(-leftX));
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickRight, stick(leftX) > 0.0f, stick(leftX));
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp, stick(-leftY) > 0.0f, stick(-leftY));
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickDown, stick(leftY) > 0.0f, stick(leftY));
}

} // namespace

bool DuoBottomMenu_Draw(const DuoBottomMenuHooks& hooks) {
    if (!MenuOnBottomEnabled()) {
        return false;
    }
    int32_t width = 0;
    int32_t height = 0;
    if (!DualScreen_GetSecondarySize(&width, &height)) {
        return false;
    }

    ImGuiContext* mainContext = ImGui::GetCurrentContext();
    if (mainContext == nullptr) {
        return false;
    }
    ImGuiIO& mainIo = ImGui::GetIO();
    const ImGuiStyle mainStyle = ImGui::GetStyle();
    const float deltaTime = mainIo.DeltaTime > 0.0f ? mainIo.DeltaTime : (1.0f / 60.0f);

    if (sContext == nullptr) {
        sContext = ImGui::CreateContext(mainIo.Fonts); // share fonts with the main context
        ImGui::SetCurrentContext(sContext);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        ImGui_ImplOpenGL3_Init("#version 300 es");
        ImGui::SetCurrentContext(mainContext);
    }

    if (!EnsureRenderTarget(width, height)) {
        return false;
    }

    ImGui::SetCurrentContext(sContext);
    ImGuiIO& io = ImGui::GetIO();
    // Set every frame: the menu's own close button rewrites the nav flags of the current context.
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
    io.DisplaySize = ImVec2((float) width, (float) height);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    io.DeltaTime = deltaTime;
    ImGui::GetStyle() = mainStyle;
    ImGui::GetStyle().ScrollbarSize = 0.0f; // touch scrolls by dragging; no scroll bars on the bottom screen
    bool closeRequested = false;
    FeedGamepad(io, hooks, closeRequested);
    FeedTouch(io);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    ApplyTouchScroll();
    if (sRequestNavInit) {
        // Restart controller navigation so the next press lands on the settings column's first option
        // (Menu.cpp marks it with SetItemDefaultFocus) instead of the sidebar.
        ImGuiWindow* menuWindow = ImGui::FindWindowByName("Main Menu");
        if (menuWindow != nullptr) {
            ImGui::FocusWindow(menuWindow);
            ImGui::NavInitWindow(menuWindow, true);
        }
        sRequestNavInit = false;
    }
    sDrawingOnBottom = true;
    hooks.draw();
    sDrawingOnBottom = false;
    ImGui::Render();

    // Render into our texture, preserving the main renderer's GL state.
    GLint prevFbo = 0;
    GLint prevViewport[4];
    GLfloat prevClear[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClear);
    GLboolean scissorOn = glIsEnabled(GL_SCISSOR_TEST);

    glBindFramebuffer(GL_FRAMEBUFFER, sFbo);
    glViewport(0, 0, width, height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint) prevFbo);
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    glClearColor(prevClear[0], prevClear[1], prevClear[2], prevClear[3]);
    if (scissorOn) {
        glEnable(GL_SCISSOR_TEST);
    } else {
        glDisable(GL_SCISSOR_TEST);
    }

    ImGui::SetCurrentContext(mainContext);
    DualScreen_ShowMenuTextureThisFrame(sTexture);
    if (closeRequested && hooks.close) {
        hooks.close();
    }
    return true;
}

void DuoBottomMenu_UpdateGameInputBlock(bool menuVisible) {
    sFrame++;
    int32_t width = 0;
    int32_t height = 0;
    const bool menuOnBottom = menuVisible && MenuOnBottomEnabled() && DualScreen_GetSecondarySize(&width, &height);
    // Touch is only used by the menu; drop it otherwise so old touches aren't replayed later.
    if (!menuOnBottom) {
        TakeTouchEvents();
    }

    // Block the game's controller input only while the menu is on the bottom screen (the controller is
    // navigating it then); the single-screen menu keeps its normal behaviour.
    static bool sBlocked = false;
    if (menuOnBottom == sBlocked) {
        return;
    }
    auto controlDeck = Ship::Context::GetRawInstance()->GetControlDeck();
    if (controlDeck == nullptr) {
        return;
    }
    if (menuOnBottom) {
        controlDeck->BlockGameInput(kGameInputBlockId);
    } else {
        controlDeck->UnblockGameInput(kGameInputBlockId);
    }
    sBlocked = menuOnBottom;
}

bool DuoBottomMenu_WantsDefaultFocus() {
    return sDrawingOnBottom;
}

extern "C" JNIEXPORT void JNICALL Java_com_izzy_kart_DualScreenPresentation_nativeTouch(JNIEnv*, jclass,
                                                                                       jint action, jfloat x,
                                                                                       jfloat y) {
    std::lock_guard<std::mutex> lock(sTouchMutex);
    if (sTouchQueue.size() < 256) {
        sTouchQueue.push_back({ (int) action, (float) x, (float) y });
    }
}

#else // !defined(__ANDROID__)

bool DuoBottomMenu_Draw(const DuoBottomMenuHooks& hooks) {
    return false;
}

void DuoBottomMenu_UpdateGameInputBlock(bool menuVisible) {
}

bool DuoBottomMenu_WantsDefaultFocus() {
    return false;
}

#endif
