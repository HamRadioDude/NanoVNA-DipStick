# DipStick Companion 1.3: user manual

DipStick Companion is a Windows app for the NanoVNA-H4 running the DipStick
firmware. It connects over USB and shows the readings the way the unit does:
a big SWR number, a verdict, a trim hint and a graph of the band. It also lets
you calibrate the unit, save and compare results, export data and take
screenshots of the unit's screen.

Developed by Francois Stols, 2026, as a community contribution to the DipStick
project. It is separate from the firmware and installs nothing on the unit.

---

## Contents

1. What you need
2. Installing and starting the app
3. USB drivers and finding the COM port
4. Connecting the NanoVNA
5. Finding your way around
6. Antenna Check
7. Multi-band Scan
8. Tune Mode
9. Charts
10. Cable Check
11. Saved Results
12. Calibrate
13. Unit
14. Settings
15. Keyboard shortcuts
16. Troubleshooting
17. Running from the source code

---

## 1. What you need

| | |
|---|---|
| **Computer** | Windows 10 or Windows 11, 64-bit. About 300 MB of free disk space. A screen of 1280 x 800 or larger works best; the app also fits 980 x 640. |
| **NanoVNA** | A NanoVNA-H4 with DipStick firmware. The app was written for DT-1.17. Other NanoVNA-D firmware mostly works, but the band and calibration features match DipStick. |
| **Cable** | A USB cable that carries data, not only charge. |
| **Calibration kit** | The open, short and 50 Ω load standards that came with the NanoVNA (needed only to calibrate). |
| **Driver** | None on Windows 10 and 11 (see section 3). |

macOS and Linux can run the app from the source code (section 17).

---

## 2. Installing and starting the app

The app comes as a folder. There is no installer: it runs straight from the
folder you put it in.

1. Unzip `DipStick-Companion-1.3.0-windows.zip` into a folder of your choice,
   for example `Documents\DipStick Companion`.
2. Open the `Program` folder and double-click `DipStick Companion.exe`. Keep the
   other files in `Program` next to it: the app needs them.
3. The first time, Windows SmartScreen may say *Windows protected your PC*,
   because the app isn't signed. Click **More info**, then **Run anyway**.
   Windows remembers this for the file.
4. The splash screen shows at once and stays while the app loads. Its progress is
   drawn as a sweep running across a band, with the dip marked when the sweep
   passes it. The app opens when it's ready. The version is in the title bar.

![Splash screen](images/splash.png)

To make a shortcut, right-click `DipStick Companion.exe`, choose **Show more
options** (Windows 11), then **Send to → Desktop (create shortcut)**.

Your settings and saved results are kept in your Windows user profile, not in
the app's folder, so moving the folder or putting a new version in its place
loses nothing.

To remove the app, delete its folder. To remove its settings and saved results
too, delete the folder `%APPDATA%\DipStick Companion`.

---

## 3. USB drivers and finding the COM port

### Windows 10 and 11: no driver needed

The NanoVNA-H4 shows up as a standard USB serial port (USB ID `0483:5740`,
*STMicroelectronics Virtual COM Port*). Windows 10 and 11 have the driver for
this built in (`usbser.sys`) and set it up the first time you plug the unit in.

To see which COM port it got:

1. Switch the NanoVNA on and plug it into the computer.
2. Right-click the Start button and choose **Device Manager**.
3. Open **Ports (COM & LPT)**. The NanoVNA is listed as *USB Serial Device (COMn)*
   or *STMicroelectronics Virtual COM Port (COMn)*.

Unplug and plug the unit back in to see which entry it is: that line disappears
and comes back.

### Windows 7 and 8

These need ST's *Virtual COM Port driver* (STSW-STM32102) from st.com. ST
recommends the built-in driver from Windows 10 on, so don't install it on
Windows 10 or 11.

### The firmware update driver is a different one

Installing DipStick firmware puts the H4 in *update mode* (DFU, dark screen),
where it shows as **STM32 BOOTLOADER**. The DipStick install kit may ask you to
give that device the **WinUSB** driver with a tool called Zadig. That is fine
and only affects update mode.

The app talks to the unit in **normal mode** (screen on), which uses the COM
port above. If you ever used Zadig on the normal-mode device by mistake
(*USB Serial Device* or *NanoVNA*), its COM port disappears and the app can't
find it. To undo that:

1. Plug the unit in, switched on, in normal mode.
2. In Device Manager, find it under **Universal Serial Bus devices** (where WinUSB
   devices are listed).
3. Right-click it, choose **Uninstall device**, tick *Attempt to remove the driver
   for this device* if it's offered, and click **Uninstall**.
4. Unplug the unit and plug it back in. Windows installs its own serial driver again.

### On the unit

The full DipStick build for the H4 always talks over USB, so there is nothing to
set. Some NanoVNA builds have a connection setting that can move the console to
the serial header (*PC link* or *Connection*). If yours has one, it must be set to
**USB**, or the unit won't answer over the cable.

---

## 4. Connecting the NanoVNA

![Start screen](images/start.png)

1. Switch the NanoVNA on and plug it in.
2. Close any other program that uses its COM port: NanoVNA-Saver, NanoVNA App,
   a terminal program, or another copy of this app. Only one program can use a
   COM port at a time.
3. Click **Connect the NanoVNA**.
   - If only one NanoVNA is plugged in, the app picks it by itself.
   - Otherwise a list of ports appears. Pick the NanoVNA's COM port; it's marked
     *NanoVNA* when the app recognises it.
4. The app reads the unit's details and its calibration slots. This takes a few
   seconds. Antenna Check then opens on the last band you used.

While the app is connected it drives the sweeps, so the unit's own screen stops
updating. When you disconnect (Unit → **Disconnect**) or close the app, the unit
goes back to sweeping on its own.

**Try it without the NanoVNA:** click *Try it with a simulated unit*. Every screen
works against a simulated H4 with a 20 m dipole on its port. The status bar says
*Demo unit* while you do.

---

## 5. Finding your way around

![Antenna Check](images/antenna-check.png)

The window has the same parts as the unit's screen:

- **Status bar** (top): the screen you're on; LIVE while sweeping or HELD when
  paused; the band; **CAL OK** or **NO CAL**; the battery; and what is connected.
- **Menu** (left): the screens, in the same order as the unit's main menu. The
  grey text on the right of each is a hint, such as the current band.
- **The screen** (middle): readings on the left, the graph on the right.
- **Four keys** (bottom): the main actions for the screen you're on. The yellow
  one is the main action. **F1 to F4** on the keyboard press them.
- **Footer**: the credit line.

**CAL OK and NO CAL.** For each band the app loads the calibration the unit
itself would use: one saved for a range that covers the whole view, or else one
that covers the band. If none does, it turns calibration off and shows NO CAL,
as the unit does. Readings without calibration are rough; see section 12.

---

## 6. Antenna Check

The main screen. It sweeps the band you chose over and over and tells you how
the antenna does where you'll operate.

| What you see | Meaning |
|---|---|
| **SWR at target** | The big number: SWR at your target frequency. |
| **Good / OK / High** | Good is 1.5 or lower, OK is up to 2.0, High is above 2.0. *Flat* means there is no dip in the sweep. |
| **Rating squares** | 5 at SWR 1.2 or lower, 4 up to 1.5, 3 up to 2.0, 2 up to 2.5, 1 up to 3.0. |
| **Best SWR** | The lowest SWR in the sweep and its frequency. *At low edge* or *at high edge* means the real dip is outside the sweep. |
| **Z at target** | Impedance at the target, resistance + j reactance, in ohms. |
| **2:1 width** | How wide the part of the band under 2:1 is. A leading `>` means it runs past the edge of the sweep. |
| **Band edges** | SWR at the bottom and top of the band. |
| **Target** | Click it and type a frequency, such as `14.2`, `14200 kHz` or `7.074M`. Plain numbers are MHz. |
| **Mode** | Snaps the target to the middle of that part of the band plan (CW, Digital, SSB, AM, FM) for your ITU region. *Band* is the middle of the band. |
| **Shorten / Lengthen** | Which way to trim, and by about how much in percent. Shorten means the dip is below your target, so the antenna is too long. *On target* means the dip is within 0.3 %. |
| **Graph** | SWR across the band. The band is shaded with yellow edges, the dashed green line is 2:1, the dotted line is the target and the white line is the dip. Point at the graph to read any frequency underneath it. |

Keys: **Choose band** (pick a group, then a band), **◀ Lower band**,
**Higher band ▶**, **Save result**. The left and right arrow keys also change
band, and **Space** holds the sweep (HELD), so you can read it while you trim.
Press Space or **Run** to sweep again.

![Choose a band](images/band-picker.png)

Bands: 160 m to 10 m, 6 m, 2 m, 1.25 m, 70 cm, 33 cm, 23 cm, LoRa 433, 868 and
915, Airband, MURS, Marine, GMRS/FRS, CB, and ADS-B 978 and 1090, with the same
edges as the firmware.

---

## 7. Multi-band Scan

![Multi-band Scan](images/multi-band.png)

Answers "where does this antenna work?" Pick a group (HF, VHF/UHF, LoRa/ISM,
Other services) and press **Scan**. Each band is swept once and listed with its
best SWR, where the dip is, and its rating. *No match* means the SWR stays at 3
or above in that band. Click a band to open it in Antenna Check. **Stop** ends
the scan early.

---

## 8. Tune Mode

![Tune Mode](images/tune.png)

Reads one frequency over and over, quickly, for trimming an antenna or adjusting
a tuner while you watch. Type the frequency, or use **− step** and **+ step**
(or the arrow keys). **Step** cycles the step size from 100 Hz to 1 MHz. The
meter runs from SWR 1 on the left to 3 and up on the right, with marks at 1.5
and 2. *Reactance as* tells you the value of the coil (µH, nH) or capacitor
(nF, pF) the reactance is equal to at that frequency.

---

## 9. Charts

![SWR chart](images/chart-swr.png)

SWR, Smith chart and R + jX for the current band or any range you type.

- **SWR / Smith / R + jX** switch the chart. On the Smith chart the dashed green
  circle is SWR 2.
- **Range**: *This band*, or type a start and stop in MHz and press **Sweep this range**.
- **Marker**: point at the chart, or use **◀ Marker / Marker ▶** or the arrow keys.
  The left side shows the marker's frequency, SWR, return loss, resistance,
  reactance, the equivalent coil or capacitor, |Z| and the reflection coefficient.
- **Export** saves the sweep as a Touchstone file (`.s1p`) for other RF programs,
  or as a spreadsheet (`.csv`) with frequency, SWR, return loss, R and X.
- **Hold / Run** pause and restart the sweep.

![Smith chart](images/chart-smith.png)

---

## 10. Cable Check

![Cable Check](images/cable.png)

Measures a length of coax from one end.

1. Connect the cable to the **CH0** port (port 1, the one that sends) and leave
   the far end **open**, with nothing connected.
2. Choose the coax type so the length comes out right. The velocity factor of
   each is shown at the top.
3. Press **Measure**.

You get the length, whether the far end is open or shorted, the electrical delay
and the loss at each band (half the return loss of the open cable). Loss rows
marked *no cal* were measured without a calibration for that range and are rough.
**Show feet / Show metres** switches units.

---

## 11. Saved Results

![Saved Results](images/saved.png)

**Save result** on Antenna Check keeps the sweep on this computer, with the band,
the time and the SWR at target. Here you can:

- **Compare**: open Antenna Check on that band with the saved curve drawn in grey
  under the live one, to see what your last trim changed.
- **.s1p / .csv**: export it.
- **Delete** it.

Up to 60 results are kept, newest first.

---

## 12. Calibrate

![Calibrate](images/calibrate.png)

Calibration takes out the errors of the unit and its connector so the readings
are accurate. It's saved on the NanoVNA itself, so the unit's own screens use it
too. You can also calibrate on the unit from its own Calibrate screen; both work
the same way.

1. Choose a range. They match the unit's: **HF all** (1.5 to 31 MHz, slot 0),
   **VHF / UHF** (45 to 475 MHz, slot 1), **LoRa / 33cm** (800 MHz to 1 GHz,
   slot 2), or **This band only** (the band you're on, slots 3 to 6). Each row
   says which slot it saves to and whether that replaces an existing one.
2. Confirm. The app sets the sweep to the range at 201 points.
3. For each of **Open**, **Short** and **Load**: screw the standard onto the
   **CH0** port finger tight, then press **Measure**. Each takes a few seconds.
4. After the load, the app works out the calibration and saves it to the slot.
   **Calibration saved** confirms it, and the status bar shows CAL OK.

![Calibration step](images/calibrate-step.png)

**Cancel** stops part way. The saved slots are untouched, and the app loads the
right one again.

If a step fails (the unit refuses a command), the app says so and doesn't
report the calibration as saved.

Note: the unit marks each saved calibration with where it came from (made on
the unit, or imported from the stock firmware). Its USB commands give no way to
set that mark, so a calibration made from the app keeps the mark of the slot
that was loaded before. Where two calibrations cover the same band the unit
prefers ones made on it, so if it seems to pick an older one after you calibrate
from the app, calibrate that range on the unit instead.

---

## 13. Unit

![Unit](images/unit.png)

- The board, the DipStick and NanoVNA-D versions, the app version, and the battery voltage.
- **Calibration slots**: the range and points of each slot, and which one is in use.
- **Screenshot** copies what the unit's screen shows. **Turn** rotates it by a
  quarter turn, as DipStick draws in portrait, and **Save PNG** saves it.
- **Console**: every command the app sends and the unit's replies, without the
  sweep data. You can type the firmware's own commands here. Commands that change
  saved data or settings (`save`, `clearconfig`, `reset`, `cal ...` and similar)
  ask before they're sent.
- **Disconnect** hands the unit back to its own screens.

---

## 14. Settings

![Settings](images/settings.png)

| Setting | What it does |
|---|---|
| **Theme** | The firmware's five themes: DT (black and yellow), Night (red, keeps night vision), Day (white, for sunlight), Phosphor (green), CB safe (colour-blind safe). |
| **ITU region** | Sets band edges and mode targets: Region 1 (Europe, Africa), 2 (Americas), 3 (Asia-Pacific, including New Zealand and Australia). |
| **Sweep points** | 51 (fastest), 101 or 201 (finest). |
| **Port impedance** | 50 Ω, or 75 Ω to work out SWR against 75 Ω for TV coax and similar. The calibration is always against the 50 Ω load. |
| **Lengths in** | Metres or feet, for Cable Check. |

Settings are kept on this computer.

---

## 15. Keyboard shortcuts

| Keys | Does |
|---|---|
| F1, F2, F3, F4 | Press the four keys at the bottom |
| Ctrl+1 to Ctrl+9 | Open the screens in menu order |
| ← → | Change band (Antenna Check), move the marker (Charts), step the frequency (Tune Mode) |
| Space | Hold or restart the sweep (Antenna Check) |
| Enter | Accept a typed frequency |
| Esc | Close a dialog, or cancel typing |
| Tab | Move between controls |

---

## 16. Troubleshooting

| Problem | What to do |
|---|---|
| **No port is listed** | Check the unit is on and the cable carries data (try another cable and USB port). Check Device Manager → Ports (section 3). If the unit has a PC link or Connection setting, it must be USB. |
| **"Could not open the port"** | Another program has it open. Close NanoVNA-Saver, terminals and other copies of this app, then try again. Unplugging and plugging in the unit also frees it. |
| **"No ch> prompt"** | The port isn't a NanoVNA, or the unit is busy or in update mode (dark screen). Restart the unit and connect again. |
| **The COM port vanished after a firmware update** | Zadig's WinUSB driver was put on the normal-mode device. Uninstall it in Device Manager (section 3). |
| **NO CAL on a band** | No saved calibration covers it. Calibrate that range (section 12), or use This band only. |
| **Readings look wrong** | Check the status bar says CAL OK. Recalibrate if the cable or adaptors between the unit and the antenna changed. |
| **"The NanoVNA was disconnected"** | The USB link dropped, often from a loose cable or the battery running out. Plug it back in and connect again. |
| **Slow to start** | Use `DipStick Companion.exe` in the `Program` folder. The single-file portable .exe, if you built one, unpacks itself on every start. |
| **SmartScreen blocks the app** | Click More info, then Run anyway. The app isn't code-signed. |
| **The screenshot is sideways** | Press Turn until it's upright. |
| **The window is small or cramped** | Maximise it. Below 1180 pixels wide the menu hints are hidden to make room. |

---

## 17. Running from the source code

For macOS, Linux, or to change the app.

1. Install [Node.js](https://nodejs.org) 20 or newer.
2. Unzip `nanovna-companion-source.zip` and open a terminal in that folder.
3. Run `npm install` once, then `npm start`.

Other commands:

| Command | Does |
|---|---|
| `npm test` | The unit tests (shell protocol, scans, calibration, analysis) |
| `npm run build`, then `npx vite preview --port 4173` and `npm run e2e` | The end-to-end checks of every screen, in demo mode |
| `npm run dist:win` | Builds the Windows app into `release/`: the folder `win-unpacked/` and a single-file portable .exe |
| `npm run dist:mac`, `npm run dist:linux` | Builds for macOS (on a Mac) or Linux |

On Linux, add yourself to the `dialout` group to use serial ports
(`sudo usermod -aG dialout $USER`, then log out and in).
