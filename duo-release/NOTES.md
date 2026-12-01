First test build of SpaghettiKart (Android, based on izzy2lost's port 2.0.0) for the Retroid Pocket Duo,
called **DualghettiKart**. Not an official SpaghettiKart release.

**What's in this build**

This is the single-screen starting point (Phase 1). It is izzy2lost's Android port of SpaghettiKart,
rebuilt and signed by our own build setup and renamed so it installs next to any other copy:
- App name **DualghettiKart**, its own app ID, so it never shares data with Spaghetti Kart.
- On first launch, pick your **US Mario Kart 64 ROM (`.z64`)**. The game files are extracted from it on
  the device; this happens once and can take a few minutes. No game files are included in the APK.
- Nothing is shown on the bottom screen yet. The dual-screen race UI comes in later builds.

**Please test**
- Extraction from your ROM, then a full Grand Prix cup (4 races).
- Built-in controls (sticks, buttons, triggers), audio, and that saves and settings persist after
  restarting the app.
- Any slowdown, stutter or crashes (if it crashes, note what you were doing).

### Known limits
- Bottom screen unused for now.
- Based on izzy2lost's fork, which is a few upstream SpaghettiKart commits behind.

Saves, settings and the extracted game files live in `Android/data/com.mk64ds.kart/files`.
