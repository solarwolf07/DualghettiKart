// DualghettiKart: presents the bottom-screen framebuffer on a secondary display. See DualScreen.h.
// Ported from Dualkinian's soh/soh/Enhancements/DualScreenHUD/DualScreenHUD.cpp (same libultraship APIs).
#include "DualScreen.h"

#include <libultraship/libultraship.h>
#include <fast/Fast3dWindow.h>
#include <fast/interpreter.h>
#include <fast/backends/gfx_rendering_api.h>
#include <ship/Context.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "port/ui/PortMenu.h"
#include "DuoBottomMenu.h"

// Returns null if the window is not a Fast3D window.
static std::shared_ptr<Fast::Interpreter> DualScreen_GetInterpreter() {
    auto fastWnd = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
    if (fastWnd == nullptr) {
        return nullptr;
    }
    return fastWnd->GetInterpreterWeak().lock();
}

static int32_t sFrameBufferId = -1;
// True when the latest frame drew the bottom screen; false when the game is in a state that doesn't (the
// podium ceremony and credits end their own display lists), so the present shows black instead of a stale
// race screen.
static bool sHasContent = false;

int32_t DualScreen_GetFrameBufferId(void) {
    if (sFrameBufferId == -1) {
        // resize: follow the game's render resolution so the bottom screen stays sharp. forceFixedAspect:
        // map the 320x240 space onto the whole buffer with no widescreen adjustment.
        sFrameBufferId =
            gfx_create_framebuffer(DUO_SCREEN_WIDTH, DUO_SCREEN_HEIGHT, DUO_SCREEN_WIDTH, DUO_SCREEN_HEIGHT, true, true);
    }
    return sFrameBufferId;
}

void DualScreen_SetFrameContent(uint8_t hasContent) {
    sHasContent = hasContent != 0;
}

static float sSavedAspectRatio = 0.0f;
static bool sAspectRatioOverridden = false;

void DualScreen_BeginPass(void) {
    auto intp = DualScreen_GetInterpreter();
    if (intp == nullptr) {
        return;
    }
    sSavedAspectRatio = intp->mCurDimensions.aspect_ratio;
    intp->mCurDimensions.aspect_ratio = (float) DUO_SCREEN_WIDTH / (float) DUO_SCREEN_HEIGHT;
    sAspectRatioOverridden = true;
}

void DualScreen_EndPass(void) {
    if (!sAspectRatioOverridden) {
        return;
    }
    auto intp = DualScreen_GetInterpreter();
    if (intp != nullptr) {
        intp->mCurDimensions.aspect_ratio = sSavedAspectRatio;
    }
    sAspectRatioOverridden = false;
}

static bool BottomScreenEnabled() {
    return CVarGetInteger(CVAR_DUO_BOTTOM_SCREEN, 1) != 0;
}

// Settings > Dual Screen page in the in-game menu.
namespace GameUI {
extern std::shared_ptr<PortMenu> mPortMenu;

static void RegisterDualScreenWidgets() {
    mPortMenu->AddSidebarEntry("Settings", "Dual Screen", 1);
    WidgetPath path = { "Settings", "Dual Screen", SECTION_COLUMN_1 };
    mPortMenu->AddWidget(path, "Bottom Screen", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_DUO_BOTTOM_SCREEN)
        .Options(UIWidgets::CheckboxOptions({ { .tooltip = "Show the course map, standings and lap times on the "
                                                           "second screen of dual-screen devices. Turn off for "
                                                           "normal single-screen play." } })
                     .DefaultValue(true));
    mPortMenu->AddWidget(path,
                         "The bottom screen is used only on devices with a second display, such as the "
                         "Retroid Pocket Duo.",
                         WIDGET_TEXT);
    mPortMenu->AddWidget(path, "Settings Menu on Bottom Screen", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_DUO_MENU_ON_BOTTOM)
        .Options(UIWidgets::CheckboxOptions({ { .tooltip = "Shows this settings menu on the bottom screen (touch "
                                                           "or controller to navigate) instead of over the "
                                                           "game." } })
                     .DefaultValue(true));
    mPortMenu->AddWidget(path, "Swap A/B in Menu", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_DUO_MENU_SWAP_AB)
        .Options(UIWidgets::CheckboxOptions({ { .tooltip = "Swaps the select (A) and back (B) buttons in the "
                                                           "bottom-screen menu." } })
                     .DefaultValue(false));
    DuoBottomMenu_ApplyDefaultMenuScale();
}

static RegisterMenuInitFunc sDualScreenMenuInit(RegisterDualScreenWidgets);
} // namespace GameUI

#if defined(__ANDROID__)

#include <jni.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <mutex>

namespace {

constexpr const char* kLogTag = "DualghettiKart";

struct DualScreenState {
    std::mutex mutex;

    // Set by the JNI callbacks (Android UI thread), consumed on the render thread by the next present.
    ANativeWindow* pendingWindow = nullptr;
    bool pendingDestroy = false;
    int32_t surfaceWidth = 0;
    int32_t surfaceHeight = 0;

    // Only touched on the render thread.
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    ANativeWindow* window = nullptr;
    bool swapIntervalSet = false;
    bool blankShown = false;

    GLuint shaderProgram = 0;
    GLuint vbo = 0;        // texture rows stored top-down (libultraship framebuffers)
    GLuint vboFlipped = 0; // texture rows stored bottom-up (plain GL render targets, e.g. the menu)
    bool glResourcesReady = false;
};

DualScreenState sState;

// Set on the render thread by DuoBottomMenu during the frame; consumed by the next present.
GLuint sMenuTextureThisFrame = 0;

const char* kVertexShaderSrc = "attribute vec2 aPosition;\n"
                               "attribute vec2 aTexCoord;\n"
                               "varying vec2 vTexCoord;\n"
                               "void main() {\n"
                               "    vTexCoord = aTexCoord;\n"
                               "    gl_Position = vec4(aPosition, 0.0, 1.0);\n"
                               "}\n";

const char* kFragmentShaderSrc = "precision mediump float;\n"
                                 "varying vec2 vTexCoord;\n"
                                 "uniform sampler2D uTexture;\n"
                                 "void main() {\n"
                                 "    gl_FragColor = texture2D(uTexture, vTexCoord);\n"
                                 "}\n";

GLuint CompileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    return shader;
}

// Must only be called while sState.surface is current.
void EnsureGlResources() {
    if (sState.glResourcesReady) {
        return;
    }

    GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, kVertexShaderSrc);
    GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, kFragmentShaderSrc);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glBindAttribLocation(program, 0, "aPosition");
    glBindAttribLocation(program, 1, "aTexCoord");
    glLinkProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    // Fullscreen quad (triangle strip). libultraship framebuffer textures are sampled with (0,0) top-left.
    static const float verts[] = {
        // x,     y,     u,    v
        -1.0f, -1.0f, 0.0f, 1.0f, //
        1.0f,  -1.0f, 1.0f, 1.0f, //
        -1.0f, 1.0f,  0.0f, 0.0f, //
        1.0f,  1.0f,  1.0f, 0.0f, //
    };
    glGenBuffers(1, &sState.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, sState.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    static const float vertsFlipped[] = {
        -1.0f, -1.0f, 0.0f, 0.0f, //
        1.0f,  -1.0f, 1.0f, 0.0f, //
        -1.0f, 1.0f,  0.0f, 1.0f, //
        1.0f,  1.0f,  1.0f, 1.0f, //
    };
    glGenBuffers(1, &sState.vboFlipped);
    glBindBuffer(GL_ARRAY_BUFFER, sState.vboFlipped);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertsFlipped), vertsFlipped, GL_STATIC_DRAW);

    sState.shaderProgram = program;
    sState.glResourcesReady = true;
}

// Draws `texture` over the current viewport. Must be called while sState.surface is current.
void DrawTexturedQuad(GLuint texture, bool flipped) {
    glUseProgram(sState.shaderProgram);
    glBindBuffer(GL_ARRAY_BUFFER, flipped ? sState.vboFlipped : sState.vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*) 0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*) (2 * sizeof(float)));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(sState.shaderProgram, "uTexture"), 0);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
}

// Must be called with sState.mutex held, on the render thread.
void DestroySecondarySurfaceLocked() {
    if (sState.display != EGL_NO_DISPLAY) {
        // Only unbind if our context is current; otherwise this would also unbind the game's context.
        if (eglGetCurrentContext() == sState.context) {
            eglMakeCurrent(sState.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        }
        if (sState.surface != EGL_NO_SURFACE) {
            eglDestroySurface(sState.display, sState.surface);
        }
        if (sState.context != EGL_NO_CONTEXT) {
            eglDestroyContext(sState.display, sState.context);
        }
    }
    if (sState.window != nullptr) {
        ANativeWindow_release(sState.window);
    }
    sState.display = EGL_NO_DISPLAY;
    sState.context = EGL_NO_CONTEXT;
    sState.surface = EGL_NO_SURFACE;
    sState.window = nullptr;
    sState.swapIntervalSet = false;
    sState.blankShown = false;
    sState.glResourcesReady = false;
}

// Must be called with sState.mutex held, on the render thread, while the game's GL context is current.
// Takes ownership of `window` on success; the caller releases it on failure.
bool CreateSecondarySurfaceLocked(ANativeWindow* window) {
    EGLDisplay mainDisplay = eglGetCurrentDisplay();
    EGLContext mainContext = eglGetCurrentContext();
    if (mainDisplay == EGL_NO_DISPLAY || mainContext == EGL_NO_CONTEXT) {
        return false;
    }

    const EGLint configAttribs[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                                     EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
                                     EGL_RED_SIZE,        8,
                                     EGL_GREEN_SIZE,      8,
                                     EGL_BLUE_SIZE,       8,
                                     EGL_ALPHA_SIZE,      8,
                                     EGL_NONE };
    EGLConfig config;
    EGLint numConfigs = 0;
    if (eglChooseConfig(mainDisplay, configAttribs, &config, 1, &numConfigs) != EGL_TRUE || numConfigs == 0) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Bottom screen: no matching EGL config");
        return false;
    }

    const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    // Shares textures with the game's context, so the bottom-screen framebuffer's texture id is valid here.
    EGLContext context = eglCreateContext(mainDisplay, config, mainContext, ctxAttribs);
    if (context == EGL_NO_CONTEXT) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Bottom screen: eglCreateContext failed (0x%x)",
                            eglGetError());
        return false;
    }

    EGLSurface surface = eglCreateWindowSurface(mainDisplay, config, window, nullptr);
    if (surface == EGL_NO_SURFACE) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Bottom screen: eglCreateWindowSurface failed (0x%x)",
                            eglGetError());
        eglDestroyContext(mainDisplay, context);
        return false;
    }

    sState.display = mainDisplay;
    sState.context = context;
    sState.surface = surface;
    sState.window = window;
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Bottom screen: surface ready (%dx%d)", sState.surfaceWidth,
                        sState.surfaceHeight);
    return true;
}

} // namespace

uint8_t DualScreen_IsActive(void) {
    std::lock_guard<std::mutex> lock(sState.mutex);
    bool hasSecondaryDisplay = sState.window != nullptr || sState.pendingWindow != nullptr;
    return hasSecondaryDisplay && BottomScreenEnabled();
}

uint8_t DualScreen_GetSecondarySize(int32_t* width, int32_t* height) {
    std::lock_guard<std::mutex> lock(sState.mutex);
    bool hasSecondaryDisplay = sState.window != nullptr || sState.pendingWindow != nullptr;
    if (!hasSecondaryDisplay || sState.surfaceWidth <= 0 || sState.surfaceHeight <= 0) {
        return 0;
    }
    *width = sState.surfaceWidth;
    *height = sState.surfaceHeight;
    return 1;
}

void DualScreen_ShowMenuTextureThisFrame(uint32_t glTexture) {
    sMenuTextureThisFrame = glTexture;
}

void DualScreen_PresentFrame(void) {
    std::lock_guard<std::mutex> lock(sState.mutex);

    if (sState.pendingDestroy) {
        DestroySecondarySurfaceLocked();
        sState.pendingDestroy = false;
    }

    if (sState.pendingWindow != nullptr) {
        ANativeWindow* newWindow = sState.pendingWindow;
        sState.pendingWindow = nullptr;
        DestroySecondarySurfaceLocked();
        if (!CreateSecondarySurfaceLocked(newWindow)) {
            ANativeWindow_release(newWindow);
        }
    }

    GLuint menuTexture = sMenuTextureThisFrame;
    sMenuTextureThisFrame = 0;

    if (sState.surface == EGL_NO_SURFACE) {
        return;
    }

    GLuint texture = 0;
    bool enabled = BottomScreenEnabled();
    if (enabled && sHasContent && sFrameBufferId != -1) {
        auto intp = DualScreen_GetInterpreter();
        Fast::GfxRenderingAPI* rapi = intp != nullptr ? intp->GetCurrentRenderingAPI() : nullptr;
        if (rapi != nullptr) {
            texture = (GLuint) (uintptr_t) rapi->GetFramebufferTextureId(sFrameBufferId);
        }
    }
    // Nothing to show: put up black once, then stop swapping until there is something again.
    if (texture == 0 && menuTexture == 0 && sState.blankShown) {
        return;
    }

    // Save the game's EGL bindings so this call doesn't disturb the main render loop.
    EGLDisplay prevDisplay = eglGetCurrentDisplay();
    EGLSurface prevDraw = eglGetCurrentSurface(EGL_DRAW);
    EGLSurface prevRead = eglGetCurrentSurface(EGL_READ);
    EGLContext prevContext = eglGetCurrentContext();

    if (eglMakeCurrent(sState.display, sState.surface, sState.surface, sState.context) != EGL_TRUE) {
        return;
    }
    if (!sState.swapIntervalSet) {
        // DualghettiKart: never wait for the second display's vsync, so it can't slow the top screen down.
        eglSwapInterval(sState.display, 0);
        sState.swapIntervalSet = true;
    }
    EnsureGlResources();

    EGLint width = 0;
    EGLint height = 0;
    eglQuerySurface(sState.display, sState.surface, EGL_WIDTH, &width);
    eglQuerySurface(sState.display, sState.surface, EGL_HEIGHT, &height);

    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (menuTexture != 0) {
        // The settings menu is rendered at the surface's own size: draw it 1:1, full screen.
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        DrawTexturedQuad(menuTexture, true);
        sState.blankShown = false;
    } else if (texture != 0) {
        // Letterbox the 4:3 buffer into the surface instead of stretching it.
        int viewportX = 0, viewportY = 0, viewportWidth = width, viewportHeight = height;
        if (width > 0 && height > 0) {
            const float bufferAspect = (float) DUO_SCREEN_WIDTH / (float) DUO_SCREEN_HEIGHT;
            const float surfaceAspect = (float) width / (float) height;
            if (surfaceAspect > bufferAspect) {
                viewportWidth = (int) (height * bufferAspect);
                viewportX = (width - viewportWidth) / 2;
            } else {
                viewportHeight = (int) (width / bufferAspect);
                viewportY = (height - viewportHeight) / 2;
            }
        }
        glViewport(viewportX, viewportY, viewportWidth, viewportHeight);
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        DrawTexturedQuad(texture, false);
        sState.blankShown = false;
    } else {
        sState.blankShown = true;
    }

    eglSwapBuffers(sState.display, sState.surface);

    // Restore the game's context and surfaces.
    eglMakeCurrent(prevDisplay, prevDraw, prevRead, prevContext);
}

extern "C" JNIEXPORT void JNICALL Java_com_izzy_kart_DualScreenPresentation_nativeSurfaceChanged(
    JNIEnv* env, jclass, jobject surface, jint width, jint height) {
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (window == nullptr) {
        return;
    }

    std::lock_guard<std::mutex> lock(sState.mutex);
    if (sState.pendingWindow != nullptr) {
        ANativeWindow_release(sState.pendingWindow);
    }
    sState.pendingWindow = window;
    sState.pendingDestroy = false;
    sState.surfaceWidth = width;
    sState.surfaceHeight = height;
}

extern "C" JNIEXPORT void JNICALL Java_com_izzy_kart_DualScreenPresentation_nativeSurfaceDestroyed(JNIEnv*,
                                                                                                  jclass) {
    std::lock_guard<std::mutex> lock(sState.mutex);
    if (sState.pendingWindow != nullptr) {
        ANativeWindow_release(sState.pendingWindow);
        sState.pendingWindow = nullptr;
    }
    sState.pendingDestroy = true;
    sState.surfaceWidth = 0;
    sState.surfaceHeight = 0;
}

#else // !defined(__ANDROID__)

uint8_t DualScreen_IsActive(void) {
    return 0;
}

uint8_t DualScreen_GetSecondarySize(int32_t* width, int32_t* height) {
    return 0;
}

void DualScreen_ShowMenuTextureThisFrame(uint32_t glTexture) {
}

void DualScreen_PresentFrame(void) {
}

#endif
