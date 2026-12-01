# SpaghettiKart Duo — Dual-Screen Android Port Plan

**Goal:** Build an Android port of SpaghettiKart (Harbour Masters' Mario Kart 64 decomp port) that uses the Retroid Pocket Duo's second screen, the same way we did for Ship of Harkinian (SoH).

**Starting point (DECIDED 2026-12-01):** Phase 0 found an existing Android port, izzy2lost/SpaghettiKart (release 2.0.0, on unpatched libultraship, 12 commits behind upstream). The user chose to build on it and add the SoH dual-screen layer as an isolated patch, instead of porting the SoH Android scaffold. Repo: `solarwolf07/DualghettiKart` (fork of izzy2lost/SpaghettiKart), work branch `android-duo`. See `docs/duo/recon.md`.

---

## ⚠️ Instructions for Claude Code. Read this first.

**Reference our SoH dual-screen port all the way through. Don't reinvent anything we already solved there.**

- Before writing code, read the SoH Duo project at /home/solarwolf07/Documents/projects/ootrandods/ . Pay most attention to:
  - The Android build setup: Gradle project, CMake integration, SDL Android glue, how the O2R/ROM extraction runs on Android, and file/storage permissions.
  - **How the second screen is created and rendered.** That covers which Android/SDL mechanism we used, how the second surface gets its GL context or render target, the frame loop, and how we handled the lid closing or the second display going away.
  - How the bottom-screen UI pulls textures and fonts from the game's own assets (the O2R) through libultraship's resource manager.
  - How game state was read for the tracker. Keep the same pattern: read-only hooks, no gameplay changes.
  - How we kept our changes isolated so newer upstream Shipwright code could be merged in.
- SpaghettiKart and SoH both run on **libultraship (LUS)**. Compare the two LUS versions first. If they differ, write down the differences that affect Android or multi-window support before porting anything over.
- When something from SoH doesn't map cleanly onto SpaghettiKart, stop and explain the mismatch instead of improvising a different architecture.
- Every phase below ends with a checkpoint. Stop there and report before you go on.

---

## Hardware target

- **Retroid Pocket Duo:** 5.5" 1920×1080 16:9 top OLED (120Hz) and a 4.5" 4:3 bottom OLED (120Hz). Both are touchscreens. Android 16, Adreno 722 GPU.
- Use the same display-detection logic as the SoH port. Don't hardcode the resolution.
- Testing without the device: the Android emulator's developer option **"Simulate secondary displays"** can stand in for the bottom screen during early work.

---

## Phase 0: Recon (no code changes)

1. Clone upstream SpaghettiKart and build it for Linux (Fedora) to get a working baseline.
2. Read through the SoH Duo repo as described above.
3. Write `docs/recon.md` covering:
   - LUS version in SpaghettiKart vs. our SoH fork, and the differences that matter.
   - Where SpaghettiKart's platform-specific code lives (CMake platform branches, Switch port code) and where Android code would need to go.
   - Where the MK64 HUD is drawn: minimap, lap counter, race timer, position, item box. Also where the state it reads from lives (player structs, lap/time globals, item state). Give the actual symbol and file names from the decomp.
   - Any upstream SpaghettiKart Android work already in progress (open PRs or branches) that we could build on.

**Checkpoint:** report findings and a recommended approach before writing code.

## Phase 1: Single-screen Android port

Get the game running on Android on **one screen** before touching dual-screen.

1. Port the Android build scaffold from the SoH fork: Gradle, CMake, SDL activity, asset/O2R handling. Adapt names and paths for SpaghettiKart.
2. Do ROM → O2R generation on-device, the same way the SoH port does it. Only the US ROM is supported (`.z64`).
3. Controller input on the Duo's built-in controls, plus a sensible default mapping.
4. Confirm audio, saves/config, and that the game is stable through a full Grand Prix cup.

**Checkpoint:** APK that installs and plays a full cup on the Duo (or the emulator). Note any performance issues.

## Phase 2: Second-screen plumbing

1. Bring up the second display using **the same mechanism as the SoH port**.
2. Draw a simple test pattern plus a live value (e.g., current lap) to prove that rendering and game-state access both work.
3. Handle the edge cases SoH already handles: second display missing, app paused/resumed, orientation, 120Hz vs. the game's frame pacing.
4. Add a settings toggle so dual-screen can be turned off, which gives normal single-screen play.

**Checkpoint:** test pattern and a live value on the bottom screen, with no slowdown on the top screen.

## Phase 3: Bottom-screen race UI (v1)

Proposed default layout (to be confirmed with me before building):

- **Large course map** using the game's own minimap texture for the track, with an icon for every racer at their live position.
- **Standings list:** 1st–8th with character portraits from the ROM, updated live.
- **Lap and time panel:** current lap / total laps, the total race time, and per-lap splits.
- **Item slot:** current held item (icon from the ROM).

Optionally move these elements off the top screen (minimap, position, lap/time), with a toggle, so the top screen shows a clean full view of the race.

Rules for this phase, same as SoH:
- Use the game's own assets (portraits, item icons, minimap textures, fonts) loaded from the O2R. Respect the user's texture packs if loaded, but keep things readable at the 4.5" size.
- Read-only access to game state. Don't change gameplay or timing.

**Checkpoint:** screenshots and a short recording on device. I'll review the layout before polish.

## Phase 4: Modes and polish

- **Time Trials:** best-lap / course records and the ghost's split delta.
- **Battle mode:** arena map with balloon counts per player.
- **Multiplayer (2–4P split-screen):** decide later. Possible approaches are P1 info only, a shared standings view, or putting the split-screen views themselves across both screens. Start by disabling or simplifying the bottom screen in multiplayer.
- Menus: show something sensible (character/course info, or the logo) on the bottom screen outside races.
- Optional later: touch input on the bottom screen (e.g., tap to use an item). Off by default.

## Phase 5: Upstream compatibility and distribution

- Keep all Duo-specific code in its own directory/module with a small number of hooks into upstream files, as in the SoH port, so newer SpaghettiKart updates can be merged in.
- Write `docs/merging-upstream.md`: the hook list, the files touched, and how to rebase onto a new upstream release.
- Don't distribute anything copyrighted. Users supply their own ROM, as with upstream.
- Credit Harbour Masters / SpaghettiKart contributors and anything else used.

---

## Open decisions (for me, not Claude Code)

1. Final bottom-screen layout (Phase 3 default above, or something different?).
2. Should the minimap/HUD be removed from the top screen by default, or left there?
3. How to handle the bottom screen in multiplayer.
4. Is touch input on the bottom screen worth doing at all?

## Working agreements for Claude Code

- Work one phase at a time and stop at each checkpoint.
- Commit small, labeled changes so I can roll back easily.
- If a build or tool step fails twice, stop and explain what failed instead of trying random fixes.
- Keep a running `docs/progress.md` so a new session can pick up where the last one left off. Usage limits mean this will take several sessions.
