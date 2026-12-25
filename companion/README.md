# DipStick Companion

A desktop app for the NanoVNA-H4 running the
[DipStick firmware](https://github.com/HamRadioDude/NanoVNA-DipStick) (DT-1.17).
It talks to the unit over its USB serial port with the firmware's own console
commands, and lays its screens out the way the unit does: a big SWR, a verdict,
a trim hint and the band graph.

A community contribution to the DipStick project. It is separate from the
firmware: it runs on your computer and changes nothing on the unit except the
calibrations you choose to save from it.

Version 1.3. Developed by Francois Stols, 2026.

**Full instructions are in the [user manual](docs/USER-MANUAL.md)** (also
`USER-MANUAL.pdf`): requirements, USB drivers and the COM port, every screen,
calibration, troubleshooting.

## Quick start on Windows

1. You need Windows 10 or 11 (64-bit), the NanoVNA-H4 with DipStick firmware, and
   a USB cable that carries data. **No driver install is needed** on Windows 10
   and 11; the unit appears as a COM port under Device Manager > Ports.
   Windows 7 and 8 need ST's
   [Virtual COM Port driver](https://www.st.com/stsw-stm32102).
2. Unzip `DipStick-Companion-1.3.0-windows.zip`, open the `Program` folder and
   double-click `DipStick Companion.exe`. Nothing is installed. If SmartScreen
   warns (the file isn't signed), choose More info, then Run anyway.
3. A splash screen shows the app loading, drawn as a sweep across a band, until
   the app is ready.
4. Close NanoVNA-Saver or any terminal using the port, then click **Connect the
   NanoVNA**. With one NanoVNA plugged in it connects straight away; otherwise
   pick its COM port.

**Try it without the NanoVNA:** click *Try it with a simulated unit* on the start
screen.

**From the source** (needs [Node.js](https://nodejs.org) 20 or newer):
`npm install`, then `npm start`. Build the Windows app with `npm run dist:win`
(or `dist:mac`, `dist:linux`).

## Screens

| Screen | What it does |
|---|---|
| Antenna Check | Live SWR at your target frequency, Good / OK / High with the five-square rating, best SWR and where, Z at target, 2:1 width, band edges, and the SHORTEN / LENGTHEN hint with the percentage. Target and mode (CW, Digital, SSB, AM, FM) follow the firmware's band plans for your ITU region. Save keeps a result. |
| Multi-band Scan | Sweeps every band in a group (HF, VHF/UHF, LoRa, other services) and rates each. Click a band to open it. |
| Tune Mode | One frequency read over and over with a big SWR and a meter, for trimming or tuning. |
| Charts | SWR, Smith and R + jX charts with a marker; any range. Export as Touchstone (.s1p) or CSV. |
| Cable Check | Cable length from an open-ended cable (choose the coax), far end open or shorted, and loss per band. |
| Saved Results | Results you saved, kept on this computer. Compare lays one under the live sweep, as the unit does. |
| Calibrate | Open, short, load over the same ranges as the unit (HF all, VHF/UHF, LoRa/33cm, or this band only), saved into the same slots, so the unit's own screens use it. |
| Unit | Firmware, battery, the calibration slots, a screenshot of the unit's screen, and a console showing every command. |
| Settings | The firmware's five themes, ITU region, sweep points, 50 or 75 Ω, metres or feet. |

Keys: **F1 to F4** press the four keys at the bottom, **Ctrl+1 to Ctrl+9** open
the screens, the **arrow keys** change band or move the marker, **Space** holds
the sweep on Antenna Check.

## How it matches the firmware

Read from the firmware source, `main.c` and `vna_modules/dt_*.c`:

- Shell: commands end in `\r`, the unit echoes them, then answers and prints `ch> `.
- Sweeps use `scan_bin start stop points 3` (frequency + S11 as binary), falling
  back to text `scan` on firmware without it. Up to 201 points on the H4.
- Calibration slots are read with `recall 0..6`, `cal` and `sweep`; for each band
  the app recalls the slot the unit would pick (`dt_select_band`): one covering
  the whole view, else one covering the band, else none, shown as NO CAL.
- Calibrating sends `sweep lo hi 201`, `cal reset`, `cal open`, `cal short`,
  `cal load`, `cal done`, `save N`, and checks the unit's reply at each step.
- The analysis (dip with sub-point fit, 2:1 width, flat and open cases, stars,
  the trim hint) is a port of `dt_analyzer.c` and `dt_screens.c`, with the same
  thresholds. Band edges, mode targets per region and cal ranges are copied from
  `dt_analyzer.c` and `dt_ui.c`.
- `capture` gives raw RGB565 at 480x320; DipStick reads it in landscape, so the
  Unit screen turns it upright (the Turn button turns it again if needed).
- When the app disconnects it sends `resume`, so the unit goes back to sweeping
  on its own screens.

## What has been tested

- 15 unit tests (`npm test`): the shell protocol, binary and text scans, queueing,
  errors, recovery after a timeout, calibration and slots, screenshots, the
  analysis, band data, and the USB serial transport with an unplug.
- 16 end-to-end checks (`npm run build`, `npx vite preview --port 4173`, then
  `npm run e2e`) that drive every screen in the browser.
- The real Electron window: the splash shows and fills, then the main window
  opens; the serial bridge, the port picker and demo mode work.

**All of that was against the simulated unit.** It follows the firmware source
closely, but it has not yet been run against a real NanoVNA. Things to watch the
first time: that the COM port connects, that the calibration slot list matches
what the unit shows, and which way the screenshot comes out.

One known difference: the unit marks each saved calibration with where it came
from (made on the unit, or imported from the stock firmware), and its console
gives no way to set that mark. A calibration made from the app keeps the mark of
the slot that was loaded before, so it can be marked "imported". The unit prefers
calibrations made on it when two cover the same band, so if it seems to pick an
older one after you calibrate from the app, calibrate that range on the unit.

## Contributing

The DipStick rules in [CONTRIBUTING.md](../CONTRIBUTING.md) apply here too: one
change per pull request, no personal information or local paths, and say whether
a change was tried on a unit or only against the simulated one. The app's checks
run in CI (`.github/workflows/companion.yml`) on every pull request that touches
`companion/`.

The app drives the unit over the USB shell, which the firmware's PC simulator
doesn't cover, so a change to how it talks to the unit (sweeps, calibration,
`capture`) needs a run on a real H4 before it is merged. Read the unit's screen
before connecting the app: after USB commands, Tune and Antenna Check can stay
frozen until `resume` is sent (issue #174). The app sends `resume` when it
disconnects.

Changes are listed in [CHANGELOG.md](CHANGELOG.md).

## Layout

```
electron/        window, splash, Web Serial permission, port picker
src/public/splash/  the splash screen
docs/            user manual and its screenshots
src/lib/         shell protocol, NanoVNA commands, RF maths, bands, export, simulated unit
src/ui/          screens, charts, DOM helper
test/            unit tests (node --test)
e2e/             browser and Electron checks (Playwright)
```

Licence: GPL-3.0-or-later, as the firmware. Fonts: Atkinson Hyperlegible (SIL OFL 1.1), the same family the firmware's screens are drawn from.
