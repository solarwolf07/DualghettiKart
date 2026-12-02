#ifndef DUO_DUAL_SCREEN_H
#define DUO_DUAL_SCREEN_H

// DualghettiKart: the second (bottom) screen of dual-screen Android handhelds such as the Retroid Pocket Duo.
// Ported from Dualkinian (our Ship of Harkinian Duo build), soh/soh/Enhancements/DualScreenHUD/.
//
// How it works:
//   1. Java (DualScreenManager / DualScreenPresentation) finds a secondary display with FLAG_PRESENTATION,
//      shows a Presentation with a SurfaceView on it, and passes the Surface to native code (JNI below).
//   2. At the end of each game frame's display list, DuoBottomScreen_Draw (DuoBottomScreen.c) draws the
//      bottom screen with ordinary N64 commands into an off-screen libultraship framebuffer.
//   3. After libultraship renders the frame, DualScreen_PresentFrame copies that framebuffer onto the
//      secondary display's Surface through a small EGL context shared with the game's.
// Single-screen devices are unaffected: DualScreen_IsActive() is always false for them.

#include <stdint.h>
#include <libultraship/libultra.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DUO_SCREEN_WIDTH 320
#define DUO_SCREEN_HEIGHT 240

// Settings (console variables, saved in the config file).
#define CVAR_DUO_BOTTOM_SCREEN "gDuo.BottomScreen"

// True when a secondary display is attached and the "Bottom Screen" option is on.
uint8_t DualScreen_IsActive(void);

// Id of the off-screen framebuffer the bottom screen is drawn into (created on first use), or -1.
int32_t DualScreen_GetFrameBufferId(void);

// Element positions use the renderer's current aspect ratio; these switch it to the buffer's fixed 4:3 while
// the bottom screen is drawn.
void DualScreen_BeginPass(void);
void DualScreen_EndPass(void);

// Called once per frame by DuoBottomScreen_Draw: nonzero when it drew the bottom screen this frame, zero
// when the current game state has nothing to show (the screen then goes black).
void DualScreen_SetFrameContent(uint8_t hasContent);

// Size of the secondary display's surface in pixels. Returns 0 when no secondary display is attached.
uint8_t DualScreen_GetSecondarySize(int32_t* width, int32_t* height);

// Present this GL texture (the settings menu, see DuoBottomMenu.cpp) full screen on the secondary display at
// the next DualScreen_PresentFrame, instead of the bottom-screen framebuffer.
void DualScreen_ShowMenuTextureThisFrame(uint32_t glTexture);

// Presents the bottom-screen framebuffer on the secondary display. Call after each
// DrawAndRunGraphicsCommands, on the render thread, while the game's GL context is current.
void DualScreen_PresentFrame(void);

// Draws the bottom screen at the end of the frame's display list (`*gfxp` = gDisplayListHead). Does nothing
// unless DualScreen_IsActive(). Defined in DuoBottomScreen.c.
void DuoBottomScreen_Draw(Gfx** gfxp);

#ifdef __cplusplus
}
#endif

#endif // DUO_DUAL_SCREEN_H
