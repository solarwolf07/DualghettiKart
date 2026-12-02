**duo-0.1.1 fix:** duo-0.1.0 stopped at first launch with "Could not unpack the bundled game files:
config.yml" — the ROM extraction recipes were missing from the APK. They're included now, and the build
checks for them so this can't ship again. Everything below is unchanged from duo-0.1.0.

First test build of SpaghettiKart (Android, based on izzy2lost's port 2.0.0) for the Retroid Pocket Duo,
called **DualghettiKart**. Not an official SpaghettiKart release.

### New: the bottom screen
During a race the bottom screen shows, using art from your own game files:
- **Course map** — the track's own minimap, drawn large, with a face icon for every racer at their live
  position and the finish line. Your racer has a yellow frame (other human players a white one); Time
  Trial ghosts are faded. Mirror mode flips the map like the game does.
- **Standings** — 1st to 8th with each racer's rank number, portrait and current lap (e.g. 2/3). Human
  players are highlighted. (Time Trials: just you. Battle: the players, no ranks.)
- **Lap and time** — your lap (LAP 2/3) and total race time under the map.
- **Lap splits** — your time for each finished lap, and the current lap counting up in yellow.

Outside races (menus) the bottom screen shows the eight racers' portraits. It goes black during the
podium ceremony and credits.

Turn it off in the menu under **Settings → Dual Screen → Bottom Screen** for normal single-screen play.
Single-screen phones are unaffected.

### Getting started
- On first launch, pick your **US Mario Kart 64 ROM (`.z64`)**. The game files are extracted from it on
  the device; this happens once and can take a few minutes. No game files are included in the APK.
- App name **DualghettiKart**, with its own app ID, so it installs next to Spaghetti Kart and never
  shares its data.

### Please test
- That the bottom screen appears, and the map icons move with the racers.
- A full Grand Prix cup: standings order, lap counts, splits.
- Any slowdown on the top screen, stutter, or crashes (note what you were doing).
- Pressing Home and coming back; turning the bottom screen off and on in the menu.

### Known limits
- The top screen still shows the game's own minimap and HUD (moving them off the top screen is planned).
- 2–4 player split-screen: the bottom screen shows player 1's lap and times only.
- The bottom screen is display-only; touching it does nothing.
- It keeps a 4:3 layout, so there may be thin dark bars on a differently shaped screen.

Saves, settings and the extracted game files live in `Android/data/com.mk64ds.kart/files`.
