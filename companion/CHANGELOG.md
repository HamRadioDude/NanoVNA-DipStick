# DipStick Companion changelog

## 1.3

- **The version is in the title bar**, for example "DipStick Companion 1.3".
- **The splash screen shows straight away and stays until the app is ready.**
  It goes up first and the app loads behind it, and it stays, still sweeping,
  until the first screen is drawn. While a step takes a while the sweep keeps
  creeping on, so it never stands still.
- **Starts much faster on Windows.** The app now comes as a folder with
  `DipStick Companion.exe` in it. The single-file portable .exe unpacked about
  110 MB to a temporary folder on every start, before anything could show; it
  can still be built (`npm run dist:win`) and now shows a picture while it unpacks.

## 1.2 (first release)

The first version of the desktop app for the 4" NanoVNA-H4 with DipStick
(written for DT-1.17).

- Screens laid out like the unit's: Antenna Check, Multi-band Scan, Tune Mode,
  Charts (SWR, Smith, R + jX), Cable Check, Saved Results, Calibrate, Unit and
  Settings, with the firmware's five themes.
- Uses the unit's own band plans, ITU regions, analysis thresholds and
  calibration ranges and slots, ported from `dt_analyzer.c`, `dt_screens.c`
  and `dt_ui.c`.
- Export as Touchstone (.s1p) or CSV, screenshots of the unit's screen, and a
  console showing every command sent.
- A simulated unit for trying the app without a NanoVNA.
- Splash screen, and a user manual with Windows setup and USB drivers.
- Known: a calibration made from the app keeps the "imported" or "made on the
  unit" mark of the slot loaded before it, because the USB shell can't set it.
- Only run against the simulated unit so far, not yet on a real H4.
