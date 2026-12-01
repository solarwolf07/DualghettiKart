# Phase 0 Recon: SpaghettiKart Duo

Date: 2026-12-01. Read-only recon; no code changed.

Status key: **VERIFIED** (checked in code or with git), **UNVERIFIED** (belief, must check before relying on it).

Checkouts used:
- SpaghettiKart upstream: `HarbourMasters/SpaghettiKart` `main` @ `ce0f9358f` (2026-10-22), cloned to `./DualghettiKart`.
- SoH Duo (Dualkinian): `/home/solarwolf07/Documents/projects/ootrandods` @ `2ce9ef697` (duo 0.6.0), base `linkzenic` tag `v9.3.1-android.2`.
- izzy2lost Android fork: added as remote `izzy` in the SpaghettiKart clone, `izzy/main`.

---

## 1. Headline finding: the plan's starting assumption is out of date

The plan says *"there's no existing SpaghettiKart Android fork to build on"*. **That is no longer true (VERIFIED):**

- **izzy2lost/SpaghettiKart** released **"Spaghetti Kart 2.0.0" on 2026-08-03** (126 stars). It is the head branch of
  upstream draft PR **#490 "Added Android build very wip"**, which is still open.
- It is only **12 commits behind upstream** (merge base `33817cd11`, 2026-08-01) and carries 137 commits of Android work.
- It uses the **same libultraship pin as upstream** (`60c9bb71`) **with no LUS patch**: current LUS already has basic
  Android support (`src/ship/port/mobile/MobileImpl.cpp`, `__ANDROID__` paths in Context/Gui/Fast3dWindow).
- Game-side changes are small: CMake guards (`add_library SHARED` on Android, skip the host Torch executable and CPack),
  9 lines in `src/port/Engine.cpp`, 4 in `src/port/Game.cpp`, `src/port/android/AndroidBridge.cpp` (219 lines),
  `cmake/SetFlags.cmake`, `cmake/dependencies/FindLib.cmake`, `src/engine/mods/ModManager.cpp`.
- Android app: Kotlin (`com.izzy.kart`), launcher activity, **on-device ROM → `mk64.o2r` extraction** via the
  in-process Torch library, save manager, mods manager, touch overlay, landscape lock. CI builds `spaghetti.o2r` on
  the host and ships it as an APK asset (the same split SoH uses for `soh.o2r`).
- Toolchain: compileSdk/targetSdk 36, NDK 30.0.15729638, CMake 3.30.3, Gradle 8.13, JDK 17, ABIs arm64-v8a + armeabi-v7a.
- Upstream maintainers (coco875, MegaMech) want Android support to go into LUS first and then a clean SK branch.
  Issue #557 was closed pending that.

Per the plan's rule ("when something from SoH doesn't map cleanly … stop and explain"), choosing the Phase 1 base is
**the user's decision**. See section 7.

---

## 2. libultraship: SpaghettiKart vs. our SoH fork

| | SpaghettiKart | SoH Duo |
|---|---|---|
| Submodule URL | `Kenix3/libultraship` | `kenix3/libultraship` (branch `port-maintenance`) |
| Commit | `60c9bb71` (`1.3.1-479`) | `da6daf1a` (`1.3.1-504`) |

- **VERIFIED:** SK's LUS is a direct **ancestor** of SoH's. SoH is 25 commits ahead and SK has nothing SoH lacks.
- Those 25 commits are fixes to Fast3D (HD texture clamps, lookat/env-map, SpTri1), resource loading (`.meta` alias
  priority, path memoization), config atomic save, crash handler, WASAPI. **None touch Android, windowing, EGL, or
  framebuffers.** None of them affect multi-window support.
- Every LUS API the SoH Duo code uses exists in SK's LUS (VERIFIED): `gfx_create_framebuffer(w,h,nw,nh,…)`
  (`include/fast/interpreter.h:568`), `gsSPSetFB`/`gsSPResetFB` (`gbi.h:2774`), `GfxRenderingAPI::GetFramebufferTextureId`,
  `Fast::Fast3dWindow::GetInterpreterWeak()`, `Interpreter::mCurDimensions`.

### SoH's Android LUS patches applied to SK's LUS (dry run with `git apply --check`)
| Patch (SoH `CMake/patches/`) | Result on SK LUS |
|---|---|
| `libultraship-powervr.patch` (GLES shader WRAP fix) | applies cleanly |
| `libultraship-android-fullscreen.patch` | applies cleanly |
| `libultraship-android.patch` (781 lines: data-root path, gyro, rumble, default mappings, Android input, O2R, GUI) | everything applies **except one hunk** in `src/fast/interpreter.cpp` |

The failing hunk is the **arm64 pointer-tagging fix** (masks the top byte before range checks on resource pointers).
Upstream LUS merged the same fix as **Kenix3/libultraship#1228** (2026-11-03), after SK's pin. Fix options: rebase the
hunk (small), or bump SK's LUS pin past #1228 (needs a user OK, since it changes a submodule pin).
**UNVERIFIED:** whether izzy's fork hits the tagged-pointer crash. It has no visible workaround (none in the manifest or
`AndroidBridge.cpp`).

---

## 3. How the SoH Duo second screen works (what we would reuse)

Files: `Android/.../DualScreenManager.java`, `DualScreenHudPresentation.java`, `MainActivity.java` (hooks),
`soh/soh/Enhancements/DualScreenHUD/*`.

1. **Detection (Java):** `DualScreenManager` registers a `DisplayManager.DisplayListener` and shows an Android
   **`Presentation`** on the first display with `Display.FLAG_PRESENTATION` (category `DISPLAY_CATEGORY_PRESENTATION`).
   No hard-coded resolution. Started in `onResume`, stopped in `onPause`/`onDestroy`. Display removal dismisses it.
2. **Surface:** The Presentation hosts a full-screen `SurfaceView` with `FLAG_NOT_FOCUSABLE`, so controller focus stays
   with the game. `surfaceChanged`/`surfaceDestroyed` and touch events go to native code through JNI
   (`nativeSecondaryDisplaySurfaceChanged/Destroyed/Touch`).
3. **Off-screen render (game thread):** after the normal HUD draw, the hook binds a 320×240 LUS framebuffer
   (`gfx_create_framebuffer(..., forceFixedAspect)`) with `gsSPSetFB`, temporarily sets the interpreter's aspect ratio
   to 4:3, draws the bottom-screen pages with ordinary N64 display-list commands, then calls `gsSPResetFB`.
4. **Present (render thread):** `DualScreenHUD_PresentFrame()` runs right after `DrawAndRunGraphicsCommands` each frame.
   On first use it creates an **EGL context shared with the game's main context** plus an EGL window surface on the
   Presentation's `ANativeWindow`. It saves the current EGL bindings, letterboxes the framebuffer texture to 4:3, swaps
   buffers, and restores the main context. Surface create/destroy is queued with a mutex and applied on the render thread.
5. **Assets:** bottom-screen art is drawn with `gDPLoadTextureBlock` on resource **paths** (e.g. `gItemIcons[...]`),
   so it comes from the player's own O2R through LUS's resource manager. The game font is read via `Ship_GetCharFontTexture`.
6. **Settings menu on the bottom screen:** `DuoBottomMenu.cpp` runs a second ImGui context into its own GL FBO and
   presents that texture instead of the pages while the menu is open.
7. **Isolation:** 27 files changed on top of the Android base. Almost everything is new files in
   `Enhancements/DualScreenHUD/` plus two Java classes. Upstream hooks: `OTRGlobals.cpp` (+4: present call),
   `z_play.c` (+18: draw hook), `z_parameter.c` (+6: skip minimap on top), `soh/CMakeLists.txt` (link EGL/GLESv2/android),
   menu/settings files (toggles), and `MainActivity.java`.

Not reusable as-is: SoH's `GameInteractor` hooks and the Kaleido/pause-panel and checklist pages, which are OoT content.

## 4. SoH Android build layer (for comparison with izzy's)

- Java app `com.dishii.soh`. Gradle `Android/app/build.gradle` points CMake at the repo root. NDK 26, compileSdk 31,
  `-DUSE_OPENGLES=ON`, arm64 only.
- Game built as `add_library(SHARED)` on Android. Audio codec libraries are fetched with `CMake/AndroidAudio.cmake`.
- Storage: Java picks a data root under `/storage/emulated/0/<folder>`. `AndroidBootstrap.cpp` blocks `SDL_main` until
  setup is done, then `Ship::Context::SetAndroidDataRootPath` (added by the LUS patch).
- ROM: the Java file picker is called from `Extractor::GetRomPathFromBox()`. Torch runs in-process on the yml assets
  copied from the APK, with temp files in internal storage.
- CI: `.github/workflows/duo-build.yml` applies the 3 LUS patches, builds `soh.o2r` on the host, builds a signed APK,
  and publishes a versioned release plus the rolling `latest-duo`. No Android SDK on the dev PC.

SpaghettiKart equivalents (VERIFIED): `src/port/GameExtractor.cpp` already links Torch (`Companion.h`) in-process. It
has `__ANDROID__/__IOS__` branches that look for `baserom.us.z64` in the app directory, and checks the US ROM SHA-1
`579c48e2…`. izzy's `AndroidBridge.cpp` adds the Android ROM picker and extraction around it.

---

## 5. SpaghettiKart platform code: where Android goes

- **CMake** (`CMakeLists.txt`): one target `Spaghettify` (`add_executable`). Platform branches: iOS (line 32,
  `SPAGHETTIKART_IOS`), Switch (`nx_create_nro`, line 182), Darwin bundle, and `NOT NintendoSwitch` wrapping the host
  Torch `ExternalProject` plus the `ExtractAssets`/`GenerateO2R` targets. There is **no Android branch upstream**.
  Android needs `add_library SHARED`, skipping the host Torch executable and CPack, and GLES. These are exactly the
  edits izzy made.
- **Dependencies:** `cmake/dependencies/common.cmake` (`add_subdirectory(torch)`), `FindLib.cmake`, `SetFlags.cmake`.
- **Port code:** `src/port/` (`Engine.cpp`, `Game.cpp`, `GameExtractor.cpp`, `SpaghettiGui.cpp`, `ui/`). Switch code
  is `#ifdef __SWITCH__` blocks inside `src/port/Engine.cpp` (lines 43, 88, 186, 318–366). There is no separate
  directory for it.
- **Frame loop:** `GameEngine::ProcessGfxCommands` → `GameEngine::RunCommands` (`src/port/Engine.cpp:402`) loops
  `wnd->DrawAndRunGraphicsCommands(pool, mtxStack)` once per interpolated frame. This matches SoH's `RunCommands`, so
  `DualScreenHUD_PresentFrame()` goes right after that call.
- **No hook/event system** like SoH's `GameInteractor` (VERIFIED: no matches). Hooks will be small direct edits, the
  same way SoH's `z_play.c` hook works.
- Proposed Duo home: `src/port/duo/` (C/C++), which the existing `src/port/*.c|cpp` glob picks up. Java/Kotlin goes in
  its own package next to the Android app.

---

## 6. MK64 HUD: where it is drawn and where the state lives

### Draw call chain (1-player race)
- `src/main.c` race render, around line 785: `render_screens(...)` per viewport → … → `render_hud(mode)`
  (`src/racing/skybox_and_splitscreen.c:714`). Then, at **`src/main.c:799` `func_800591B4()`**, the full-screen HUD
  pass (minimap + standings). **This is the natural place for the bottom-screen draw hook**, the equivalent of SoH's
  `Play_DrawOverlayElements`.
- `render_hud(u32 mode)` — `src/code_80057C60.c:652`. 1P path: `func_80058F78()` (`:720`), which draws:
  - **Item box:** `draw_item_window(PLAYER_ONE)` — `src/render_objects.c:2398`
  - **Race timer:** `render_hud_timer(playerId)` — `render_objects.c:2785` (`print_timer` `:2749`)
  - **Lap counter:** `draw_simplified_lap_count(playerId)` — `render_objects.c:2429` (`draw_lap_count` `:2831`)
  - **Lap split pop-ups:** `func_8004EB38(playerId)` — `render_objects.c:2480`
  - **Speedometer:** `render_speedometer` / `render_digital_speedometer`
- `func_800591B4()` — `src/code_80057C60.c`, after `render_hud`. Draws:
  - **Minimap track:** `func_8004EE54(playerId)` — `render_objects.c:2543` (texture `D_8018D240`, mirror variant)
  - **Finish line on minimap:** `set_minimap_finishline_position` — `:2574`
  - **Racer icons on minimap:** `func_8004F3E4(playerId)` — `:2661`, loops `draw_minimap_character` (`:2611`) over
    players by mode (GP / TT / VS / Battle)
  - **Position number:** `func_800590D4` → `func_8004E800` (1–2P, `:2436`) / `func_8004E998` (3–4P, `:2456`)
  - **GP standings portraits:** `func_80050320()` — `:2884` (draws 4 or 8 rows through `func_8004FDB4`)
- Global HUD switches: `gHUDDisable`, `gIsHUDVisible`, `gHUDModes`, `gDemoMode`. These could be used, or the specific
  calls skipped, for "move minimap/position/lap off the top screen".

### State to read (read-only)
| What | Symbol | Declared in |
|---|---|---|
| Players (pos, rotation, `characterId`, `type`, `currentRank`, `lapCount`, `currentItemCopy`) | `Player gPlayers[]`, `gPlayerOne` | `src/main.h:128`, struct in `include/common_structs.h` |
| Per-player HUD data: total time `someTimer` (centiseconds), `lapCompletionTimes[3]`, `lapDurations[3]`, `lapCount`/`alsoLapCount`, `raceCompleteBool` | `hud_player playerHUD[]` | `src/code_80057C60.h:418`, struct in `include/common_structs.h` |
| Lap per player | `gLapCountByPlayerId[]` | `src/code_80005FD0.h:392` |
| Rank per player / player per rank | `gGPCurrentRaceRankByPlayerId[]`, `gGPCurrentRacePlayerIdByRank[]` | `src/code_80005FD0.h:390–393` |
| Character per rank | `gGPCurrentRaceCharacterIdByRank[]` | used in `func_80050320` |
| Held item (window object holds the icon texture/TLUT) | `gItemWindowObjectByPlayerId[]` → `gObjectList[i].activeTexture/activeTLUT` | `include/objects.h:191` |
| Mode / player count | `gModeSelection` (GRAND_PRIX/TIME_TRIALS/VERSUS/BATTLE), `gPlayerCount`, `gPlayerCountSelection1`, `gScreenModeSelection` | `src/main.h:216`, `src/menus.h:239` |
| Race clock | `gCourseTimer` | `src/main.h:227` |
| Last finish-line time | `gTimePlayerLastTouchedFinishLine[]` | `src/code_800029B0.h:139` |
| Battle balloons | `gPlayerBalloonCount[]` | `src/racing/actors_extended.h:47` |
| Track and minimap props (texture path, size, player offset/scale, finish line, colour) | `CM_GetProps()->Minimap` (`MinimapProps`) | `src/engine/tracks/Track.h:54` |
| Current course | `gCurrentCourseId` and the C++ `World`/`Track` objects | `src/code_800029B0.h:47`, `src/engine/` |

Notes:
- SpaghettiKart's minimap is **per-track data in the C++ engine** (`MinimapProps`, JSON-serialisable for custom
  tracks). A bottom-screen big map can use the same texture and placement maths as `draw_minimap_character`
  (`pos[0]*PlayerScaleFactor`, `pos[2]*…`), scaled up. Custom tracks get it for free.
- Minimap character icons: `common_texture_minimap_kart_character[]`, `common_texture_minimap_progress[]`.
  Position numbers: `common_texture_hud_place[]`. Lap digits: `gHudLapTextures[]`. All of these are resource paths, so
  the SoH `gDPLoadTextureBlock`-on-path approach works.
- Total laps is a fixed 3 in vanilla (`lapCount` reaches 3 at the finish).

---

## 7. Recommended approach (for the user to decide)

### Base for Phase 1 (decision needed)
**Option A (recommended): build on izzy2lost/SpaghettiKart.** Add the SoH dual-screen layer on top as an isolated patch.
- Pros: Android already works (2.0.0 release), on-device extraction done, close to upstream, no LUS patch to maintain.
  Phase 1 shrinks from "port a whole Android scaffold" to "build it in our CI and test on the Duo".
- Cons: Kotlin rather than SoH's Java. Our two Java classes can sit beside Kotlin as-is, or be ported to ~150 lines of
  Kotlin. We depend on a third party's fork; upstream may later merge a different Android approach. Pointer-tagging
  status unknown. Newer toolchain than SoH (NDK 30, SDK 36), but it's all built in CI anyway.

**Option B: follow the plan literally.** Port SoH's Java/Gradle Android scaffold and 3 LUS patches onto upstream SK.
- Pros: one architecture across both projects. Every piece is already proven on the Duo.
- Cons: re-does work that already exists. We'd own a 781-line LUS patch (one hunk needs rebasing). SoH's scaffold is
  shaped around SoH (`OTRGlobals`, `Extractor` class, `soh.o2r`), and SK's extractor and boot differ, so it is a port,
  not a copy.

Either way, the **dual-screen layer ports directly**: same LUS APIs, the same frame-loop hook point, and a clear HUD
hook point (`main.c:799`). Nothing in SK conflicts with the SoH mechanism.

### Proposed isolation (both options)
- Native: `src/port/duo/` (DualScreen present/EGL, bottom-screen pages, state readers).
- Hooks into upstream files (expected): `Engine.cpp` (present call), `main.c` (bottom-screen draw after
  `func_800591B4`), `code_80057C60.c`/`render_objects.c` (optional skip of the top-screen minimap/position/lap),
  `CMakeLists.txt` (link EGL/GLESv2/android), and a settings entry in `SpaghettiGui.cpp`/`ui/`.
- Android: `DualScreenManager` + `Presentation`, and a few lines in `MainActivity` (start/stop, JNI declarations).

### Open questions / risks
1. **License (VERIFIED: missing):** upstream SpaghettiKart has **no LICENSE file** (`gh api … .license` is null).
   This affects Phase 5 distribution and how we credit/redistribute. Worth asking upstream or checking Discord.
2. **Pointer tagging:** rebase the SoH hunk, bump the LUS pin past #1228, or confirm izzy's build doesn't need it.
3. **Bottom-screen settings menu:** SoH draws a second ImGui context on the bottom screen. SK uses the same LUS ImGui,
   so this should port, but it's the most LUS-internal piece (UNVERIFIED until tried).
4. **Linux baseline build:** not done yet. This PC has no compiler or CMake (see `docs/duo/progress.md`).
