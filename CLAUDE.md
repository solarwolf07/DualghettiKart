# Project: DualghettiKart (SpaghettiKart for dual-screen Android handhelds)

Goal: an Android build of SpaghettiKart (the Mario Kart 64 PC port) that uses the second screen of the
Retroid Pocket Duo for a race UI (big course map, standings, lap/time, item), the same way Dualkinian
(our Ship of Harkinian Duo port) does.

The plan is in `PROJECT_PLAN.md`; recon findings in `docs/duo/recon.md`; the running log in
`docs/duo/progress.md`. Read all three before doing any work. Keep this file short.

## Hard rules

- NEVER commit or bundle Nintendo assets or ROMs. Game art (minimap, portraits, item icons, fonts) is
  loaded at runtime from the player's own `mk64.o2r`.
- Read-only access to game state from the bottom screen. No gameplay or timing changes.
- Reference the SoH Duo project (`/home/solarwolf07/Documents/projects/ootrandods`, "Dualkinian") and reuse
  what it already solved (second-screen Presentation + shared EGL context, bottom-screen framebuffer,
  CI/release flow). If something doesn't map cleanly, stop and explain instead of improvising.

## How to make changes

- Keep our changes an isolated patch: new files (native code in `src/port/duo/`) plus small hooks into
  existing files. Do not reformat or refactor upstream/izzy code.
- Work one phase at a time and stop at each checkpoint in `PROJECT_PLAN.md`.
- Commit small, labeled changes. Update `docs/duo/progress.md` as you go.
- If a build step fails twice, stop and explain instead of trying random fixes.
- Ask before: upgrading the toolchain, changing submodule pins, or large refactors.
- Do not invent APIs or file paths. Verify against the code; say clearly when something is an assumption.

## Build-chunk workflow (same as Dualkinian)

1. Plan the chunk briefly and get the user's OK.
2. Implement, commit, and push to `android-duo`. GitHub Actions (`.github/workflows/duo-build.yml`)
   builds and signs the APK.
3. Every build is its own release: bump `duo-release/VERSION` (`duo-X.Y.Z`) and rewrite
   `duo-release/NOTES.md` (changes since the previous build, known limits). The workflow creates the
   release and refreshes the rolling `latest-duo` pre-release. Patch bump for fixes/polish, minor bump for
   a new plan feature.
4. If CI fails, read the log, fix, push again. Only a green build gets a release.
5. Report the release link, a summary, decisions made, and a test checklist for the Duo. Wait for the
   user's device feedback.

## Environment

- The user is new to coding agents and terminals. Explain commands briefly before running them.
- Claude Code cannot test on the device. Ask the user to install builds on the Duo and to run `adb`
  commands, and to paste the output back.
- Base: `izzy2lost/SpaghettiKart` `main` (Android 2.0.0). Remotes: `origin` (solarwolf07/DualghettiKart),
  `izzy`, `upstream` (HarbourMasters/SpaghettiKart). Work branch `android-duo`.
- Toolchain (from the base's build files): JDK 17, Gradle 8.13, compileSdk/targetSdk 36,
  NDK 30.0.15729638, CMake 3.30.3, Kotlin app (`com.izzy.kart` namespace). No Android SDK on the dev PC:
  APKs are built by GitHub Actions.
- Release signing reuses the Dualkinian key (repo secrets `ANDROID_KEYSTORE_BASE64`,
  `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`, `ANDROID_KEY_PASSWORD`).
