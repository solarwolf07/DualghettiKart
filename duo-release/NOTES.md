Test build of SpaghettiKart (Android, based on izzy2lost's port 2.0.0) for the Retroid Pocket Duo, called
**DualghettiKart**. Not an official SpaghettiKart release.

**Changes since duo-0.1.1**

### Settings menu on the bottom screen
- Opening the menu now shows it on the **bottom screen**, so the race stays visible on top. It works the
  same way as in Dualkinian:
  - **Touch:** tap to press, drag to scroll, hold still and then drag to move a slider.
  - **Controller:** D-pad or left stick to move, **A** to select, **B** to go back (and B again to close
    the menu), **L/R** to switch the top tab, **L2/R2** to switch the section on the left.
  - No scroll bars; menu text is **1.25x** bigger by default (Settings → Menu Scale; this also sets Menu
    Extent to Stretched, which SpaghettiKart needs for scaling).
  - The game ignores the controller while the menu is open on the bottom screen.
- New in **Settings → Dual Screen**: **Settings Menu on Bottom Screen** (on by default; turn off to get
  the menu over the game again) and **Swap A/B in Menu**.

### Time Trials
- Times that beat a record **flash in rainbow colours** on the bottom screen, like the vanilla timer: a
  new best lap in the lap splits, and the total time when you set a new course record.
- **Record comparison:** under your name in the standings column, each lap line shows how far **ahead
  (green −)** or **behind (red +)** your record you are, and **TOTAL** shows your final time against the
  record.
- The game only saves your record's total and best lap, not its lap splits. So when you set a new course
  record, DualghettiKart saves that run's splits itself (in its own settings, not the game's save). Until
  you set a record on a course with this build, each lap is compared with your **best-lap record**
  instead, and TOTAL with your record total. Courses with no record show no comparison.

### Known limits
- The top screen still shows the game's own minimap and HUD.
- 2–4 player split-screen: the bottom screen shows player 1's lap and times only.
- Touching the bottom screen does nothing outside the menu.
- The bottom screen keeps a 4:3 layout, so there may be thin dark bars.

Install over the previous build; saves and settings are kept (data folder
`Android/data/com.mk64ds.kart/files`).
