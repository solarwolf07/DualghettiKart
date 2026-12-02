# Progress log

Read this first in a new session, together with `CLAUDE.md`, `PROJECT_PLAN.md` and `docs/duo/recon.md`.

## Current status
**First build `duo-0.1.0`: Phase 1 (single-screen port) + Phase 2 (second-screen plumbing) + a first
Phase 3 race UI**, at the user's request ("get something on the bottom screen before pushing"). Built only by
GitHub Actions (user: never build on the PC; Android APK only, no Linux build). Waiting for device testing.

## Layout
- Repo: `/home/solarwolf07/Documents/projects/mk64ds/DualghettiKart` = `solarwolf07/DualghettiKart`
  (fork of izzy2lost/SpaghettiKart), work branch `android-duo`. `main` mirrors izzy's `main`.
- Our docs: `CLAUDE.md`, `PROJECT_PLAN.md`, `docs/duo/`. Release files: `duo-release/VERSION`, `NOTES.md`.
- CI: `.github/workflows/duo-build.yml` (push to `android-duo` → signed APK → release `duo-X.Y.Z` +
  rolling `latest-duo`).
- Reference project: `/home/solarwolf07/Documents/projects/ootrandods` (Dualkinian).

## Done
- 2026-12-01: Phase 0 recon (`docs/duo/recon.md`).
- 2026-12-01: User chose base = izzy2lost fork, name **DualghettiKart**, same GitHub format as Dualkinian.
  Created the fork, branch `android-duo`, CI workflow. Disabled the inherited upstream workflows in the
  repo settings (only "Duo APK" is active, as in Dualkinian). Signing secrets: the user sets them
  (Dualkinian's key in `~/ootrandods-signing/`); Claude was not permitted to upload credentials.
  Rebrand: app label "DualghettiKart", applicationId `com.mk64ds.kart` (installs beside izzy's
  `com.izzy.kart`; data in `Android/data/com.mk64ds.kart/files`). Namespace stays `com.izzy.kart`
  because JNI symbol names depend on it.

- 2026-12-01: Bottom screen (ported from Dualkinian). Native code in `src/port/duo/`:
  `DualScreen.cpp` (EGL present on the Presentation surface, JNI, Settings > Dual Screen toggle
  `gDuo.BottomScreen` via `RegisterMenuInitFunc`), `DuoBottomScreen.c` (race UI: big minimap with racer
  faces, standings with portraits + per-racer lap, LAP/time, lap splits; portraits idle screen in menus).
  Java: `DualScreenManager.java`, `DualScreenPresentation.java` (package `com.izzy.kart`).
  Hooks: `src/main.c` (draw at end of race display list; menus before `end_master_display_list`),
  `src/port/Engine.cpp` (`DualScreen_PresentFrame` after each `DrawAndRunGraphicsCommands`),
  `cmake/dependencies/FindLib.cmake` (link EGL + GLESv3), `MainActivity.kt` (start/stop).
  Difference from SoH: `eglSwapInterval(0)` on the bottom surface so it never waits on its vsync.

- 2026-12-01: **duo-0.1.0 released** (CI run 46753956516, green). CI fixes on the way: replaced
  `android-actions/setup-android` with explicit `sdkmanager` installs (NDK 30.0.15729638, CMake 3.30.3,
  platform 36, build-tools 35.0.0); replaced the non-official `gradle-wrapper.jar` (from the SDL template,
  rejected by gradle/actions wrapper validation) with the official Gradle 8.13 jar. Note: Dualkinian has the
  same non-official jar; its CI doesn't validate wrappers.

## Not done / skipped
- Linux desktop baseline build: skipped (the Android base already works; PC has no compiler).
- Not yet merged: the 12 upstream SpaghettiKart commits izzy's fork lacks.
- Pointer-tagging fix (LUS #1228): only needed if the Duo build crashes on resource loads.

## Decisions waiting on the user
- Phase 1 test results on the Duo (stability through a full cup, controls, audio, saves, performance).

- duo-0.1.1: duo-0.1.0 failed on device with "Could not unpack the bundled game files: config.yml".
  izzy's `stageTorchAssets` Sync task never ran on CI (no task in the log), so config.yml/yamls/meta were
  absent from the APK. Fixed with `preBuild.dependsOn(stageTorchAssets)`; CI now fails if those assets
  are missing from the APK.
