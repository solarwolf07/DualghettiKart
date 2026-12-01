# Progress log

Read this first in a new session, together with `CLAUDE.md`, `PROJECT_PLAN.md` and `docs/duo/recon.md`.

## Current status
**Phase 1 (single-screen Android build): first CI build `duo-0.1.0`.** Rebranded izzy2lost's Android port
with our own CI/release flow. Waiting for device testing (full Grand Prix cup on the Duo).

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

## Not done / skipped
- Linux desktop baseline build: skipped (the Android base already works; PC has no compiler).
- Not yet merged: the 12 upstream SpaghettiKart commits izzy's fork lacks.
- Pointer-tagging fix (LUS #1228): only needed if the Duo build crashes on resource loads.

## Decisions waiting on the user
- Phase 1 test results on the Duo (stability through a full cup, controls, audio, saves, performance).
