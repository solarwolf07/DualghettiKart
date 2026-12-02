## DualghettiKart - a SpaghettiKart port for dual-screen Android handhelds!

<!-- Write your intro here (Dualkinian's: who made it, what it is built on, what it was made for). -->

## Features:
<!-- Write your feature list here. Dualkinian lists each bottom-screen page with a short description. -->
- Race screen:
- Menu screen:

## Additional Features:
<!-- Dualkinian: "SoH config on the bottom screen with touch support..." and "Dedicated config tab". -->
- 
- Dedicated config tab (Settings > Dual Screen)

### Time Trial record splits
<!-- Paste-ready text about how splits are saved; edit as you like. -->
Mario Kart 64 only saves your record's total time and your best lap, not the time at each lap line of
the record run. So whenever you set a new course record, DualghettiKart saves that run's splits itself, in
its own settings file (the game's save data is never changed). From then on, the bottom screen shows how far
ahead (green) or behind (red) of your record you are each time you cross the finish line. Until you set a
record on a course with DualghettiKart, each lap is compared with your best-lap record instead, and the
final time with your record total. If the record changes some other way (for example, the save is erased),
the old splits are ignored.

## Installation:
<!-- Dualkinian: install the APK, pick the ROM when asked, ROM version tested. -->
Install the APK and run it. 
This project was tested with the US ROM (`.z64`).



Claude's credits:

## Credits

This project is a fan-made modification and is not affiliated with or endorsed by Nintendo.
It does not include any Nintendo assets or ROMs; you must supply your own legally obtained ROM,
and all game assets are generated from it on your device.

### Built on
- **[SpaghettiKart](https://github.com/HarbourMasters/SpaghettiKart)** by HarbourMasters and contributors,
  the PC port of Mario Kart 64 this project is based on.
- **[SpaghettiKart Android](https://github.com/izzy2lost/SpaghettiKart)** by izzy2lost, the Android port
  (2.0.0) used as this project's base.
- **[Dualkinian](https://github.com/solarwolf07/Dualkinian)**, our Ship of Harkinian Duo port, where the
  second-screen display and the bottom-screen settings menu come from.

### Libraries and tools
- **[libultraship](https://github.com/Kenix3/libultraship)** by Kenix3 and contributors
- **[Torch](https://github.com/HarbourMasters/Torch)** by HarbourMasters, the asset extractor
- **[n64decomp/mk64](https://github.com/n64decomp/mk64)**, the Mario Kart 64 decompilation project that
  SpaghettiKart builds upon

### This project
- Dual-screen race display for the Retroid Pocket Duo, by solarwolf07
- Developed with the assistance of Claude Code (Anthropic)
