# DipStick: Dude Tested and Friends firmware for the NanoVNA

DipStick makes a NanoVNA easy to use: hold it with the connectors on top, pick
a band, and read one big number. It is free.

**This page is DipStick's only official home.** There is no official DipStick page,
group or account on Facebook, X (Twitter), Discord, Reddit or anywhere else. Dude
Tested's own places are this GitHub account, the
[Dude Tested channel on YouTube](https://www.youtube.com/@DudeTested),
[hamradiodude.com](https://hamradiodude.com) and
[Buy Me a Coffee](https://buymeacoffee.com/hamradiodude). Anyone elsewhere who says
they are Dude Tested, or that they speak for the project, is not. The firmware comes
from this page's [Releases](../../releases), and support happens in its
[Issues](../../issues). Community tools named on this page, such as the browser
installer at nanovna-dipstick.com, are run by their own authors.

## Start here

### 1. Find your unit

| Your unit | Does DipStick run on it? | Newest build | What to do |
|---|---|---|---|
| **NanoVNA-H4** (4" screen) | **Yes** | [DT-2.01](../../releases/tag/DT-2.01). In testing: [DT-2.03 test 1](../../releases/tag/DT-2.03-test1), everything in the DT-2.02 tests plus steadier Antenna Check advice and five more fixes | [Install it on an H4](#install) |
| **NanoVNA-H** (2.8" screen) | **Yes.** It is called DipStick Lite | [Lite 0.18](../../releases/tag/lite-0.18). In testing: [0.19 test 2](../../releases/tag/lite-0.19-test2), fixes for two freezes and for Cable Check lengths, and a safer installer | [Install DipStick Lite](#dipstick-lite-for-the-28-nanovna-h) |
| **NanoVNA-F V2** | Yes | Rev.D: [2.0](../../releases/tag/fv2-2.0). In testing: [2.1 test 1](../../releases/tag/fv2-2.1-test1). Rev.C: [2.0](../../releases/tag/fv2-revc-2.0). In testing: [2.1 test 1](../../releases/tag/fv2-revc-2.1-test1) | [Read this first](#other-hardware-nanovna-f-v2-experimental) |
| **NanoVNA-F V3** | Yes. Two V3s have passed it; nobody on the project owns one | [2.0](../../releases/tag/fv3-2.0). In testing: [2.1 test 1](../../releases/tag/fv3-2.1-test1) | [Read this first](NANOVNA_F_V2/README.md#nanovna-f-v3-experimental-build) |
| **NanoVNA-F** (the original) or **DeepVNA 101** | Yes, but still experimental | [V0.2](../../releases/tag/f-0.2). In testing for the DeepVNA 101: [V0.5 test 6](../../releases/tag/deepvna-0.5-test6). Three keys and left and right do nothing? [V0.3 test 1](../../releases/tag/f-0.3-test1). Calibration warns with the right part on? [V0.2.1 test 1](../../releases/tag/f-0.2.1-test1) | [Read this first](#other-hardware-the-original-nanovna-f-experimental) |
| **SAA-2N** (NanoVNA V2_2) | Yes, ukbodypilot's port, released here | [2.0](../../releases/tag/saa2n-2.0) | [Read this first](#other-hardware-nanovna-v2_2-saa-2n) |
| **LiteVNA 64** | Yes. Three units have passed it; nobody on the project owns one | [2.0](../../releases/tag/litevna64-2.0). In testing: [2.1 test 5](../../releases/tag/litevna64-2.1-test5), to 6.3 GHz | [Read this first](../../releases/tag/litevna64-2.0) |
| **NanoVNA-H4 PLUS** | In testing. Two units report the dial and the colors working | [DT-2.01 test 2](../../releases/tag/h4plus-2.01-test2), with the dial working and a fix for the dial press. Not the regular H4 file | [Follow it here](../../issues/223) |
| Anything else | No | | |

DipStick 2.0 (the PORT 2 screens and Custom range) is released on the H4, the NanoVNA-F V2 (Rev.D and Rev.C), the NanoVNA-F V3, the LiteVNA 64 and the SAA-2N.
On the other units it is in testing or not built yet.

Not sure which one you have? The name is printed on the back of the unit, and
it shows on the screen when you switch on. The
[FAQ](FAQ.md#which-nanovna-do-i-need) has more.

### 2. Install it

On a Windows PC it is three steps, and it makes a backup first, so you can go
back to what you had:

1. Download the kit for your unit:
   [the H4 kit](../../releases/download/DT-2.01/DipStick-H4-DT-2.01-Windows-kit.zip) or
   [the 2.8" H kit](../../releases/download/lite-0.18/DipStick-Lite-0.18-Windows-kit.zip).
2. Unzip the folder.
3. Double-click `install.bat` and follow the screen.

On a Mac or on Linux, follow [Install](#install). You do not need a GitHub
account for any of this.

**Or install from your browser** at
[nanovna-dipstick.com](https://nanovna-dipstick.com). On an H4 or a 2.8" H it
saves a backup of the unit first, then installs the same release files, from
Chrome or Edge on a computer. On Windows the browser needs the WinUSB driver:
run [Zadig](https://zadig.akeo.ie/), pick "STM32 BOOTLOADER", choose WinUSB,
then Install Driver. A USB 2 hub helps if the computer has trouble finding the
unit. For the NanoVNA-F V2 it gives you the `update.bin` file and walks you
through copying it. The site is by RaveOfTheWaves, is not part of this project,
and is still in beta.

### 3. Learn it

- The manuals have a picture of every screen:
  [H4](doc/DipStick-User-Manual.pdf),
  [2.8" H](doc/DipStick-Lite-User-Manual.pdf),
  [NanoVNA-F V2](doc/DipStick-FV2-User-Manual.pdf).
- The book, **DipStick for Dipsticks**, is a free PDF written for DipStick on the H4:
  [download it here](https://hamradiodude.com/documents/dipstick-for-dipsticks.pdf).
- The videos are on [Dude Tested on YouTube](https://www.youtube.com/@DudeTested).
- Quick answers are in the [FAQ](FAQ.md).
- Try it without a NanoVNA: the [interactive demo](https://nanovna-dipstick.com/demo/)
  runs DipStick's own code in your browser, on a simulated H4, 2.8" H or F V2.
- Works well alongside: [DipDesk](https://github.com/myqrplife/DipDesk) by myqrplife, an
  independent desktop app for Windows and Linux in DipStick's style. It is not made by this
  project, so questions about it go to its repository.

### Stuck, or found a problem?

Open [Issues](../../issues) and press the green "New issue" button. A form asks
the questions for you. That part needs a free GitHub account. Please use it
instead of YouTube comments or email: everything stays in one place, nothing
gets forgotten, and others can see what is already reported or planned.

DipStick is free software with no warranty. You install it at your own risk.

## Want to help? You do not need to write code

The project owns an H4, a 2.8" H and a NanoVNA-F V2 with a Rev.D board. Every
other unit is tested only by its owners, which is why those move slower. Ten
minutes with your unit helps more than anything else, and a report that
everything works counts as much as a bug report.

| If you own | This would help | Report it on |
|---|---|---|
| An H4 | Try [DT-2.03 test 1](../../releases/tag/DT-2.03-test1) and say how it goes, good or bad. Whether the Antenna Check advice stays steady, and whether ON TARGET is a better fit than a small SHORTEN or LENGTHEN, is the new part to look at, with ten presses of the lever in a row | [#147](../../issues/147), or a new issue |
| A 2.8" H | Try [Lite 0.19 test 2](../../releases/tag/lite-0.19-test2) and say what works: the install itself on Windows, power-on, a PC program over USB, and Cable Check on a short cable. One unit has passed it so far (hardware 3.6_MS) | [#268](../../issues/268), [#198](../../issues/198), [#212](../../issues/212) |
| A NanoVNA-F V2 with a Rev.D board | Try [2.1 test 1](../../releases/tag/fv2-2.1-test1), eight fixes plus the new readout at the chart marker, and say how it goes. It has not run on a unit yet. A report from a board with a screen number other than 00 40 00 is the most useful | A [new issue](../../issues/new/choose) |
| A NanoVNA-F V2 with a Rev.C or C3 board | [Rev.C 2.0](../../releases/tag/fv2-revc-2.0) is released. To help test, [2.1 test 1](../../releases/tag/fv2-revc-2.1-test1) runs the receiver at 12 kHz, as the stock firmware does: say what Loss / Gain reads through a known attenuator, and what 2.0 read through the same part. Several Rev.C units have run it. Reports are still welcome, with your screen ID | [#187](../../issues/187) |
| A NanoVNA-F V3 | Try [2.1 test 1](../../releases/tag/fv3-2.1-test1), eight fixes plus the new readout at the chart marker, and say how it goes. It has not run on a unit yet. Only LMX-type V3s have reported so far: a MAX-type report is welcome | A [new issue](../../issues/new/choose) |
| An original NanoVNA-F or a DeepVNA 101 | Run [V0.2](../../releases/tag/f-0.2) and say what works. On a DeepVNA 101, try [V0.5 test 6](../../releases/tag/deepvna-0.5-test6), inksmudge16's port with the PORT 2 screens. Left and right keys dead on a three-key unit? Try [V0.3 test 1](../../releases/tag/f-0.3-test1) and report on [#339](../../issues/339). Calibration warns with the right part on? Try [V0.2.1 test 1](../../releases/tag/f-0.2.1-test1). Colors inverted? Run the [check file](../../releases/tag/f-check-1) | [#52](../../issues/52) |
| A LiteVNA 64 | [2.0](../../releases/tag/litevna64-2.0) is released, with the PORT 2 screens. Read its warning about going back to the stock firmware first. Reports on Filter Check and Choke Check are welcome. [2.1 test 5](../../releases/tag/litevna64-2.1-test5) adds tuning to 6.3 GHz, a USB fix for Windows 11, PC programs such as NanoVNA-Saver over USB and a run of other fixes, and needs units to run it | [#25](../../issues/25) |
| An H4 PLUS | Run [DT-2.01 test 2](../../releases/tag/h4plus-2.01-test2), ceotjoe's work for the dial with a fix for the dial press, and say what works: ten presses of the dial in a row, colors, touch, the battery reading against a meter, a calibration | [#322](../../pull/322) |

How to report a test, in plain steps: [RELEASING.md](RELEASING.md).

Built on [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by DiSlord, which is
based on the original [NanoVNA](https://github.com/ttrftech/NanoVNA) by edy555.

## DipStick for the 4" NanoVNA-H4

Turn a NanoVNA-H4 into an easy, handheld antenna analyzer: hold it with the
ports on top, pick a band, read the SWR. Calibration walks you through it with
an arrow pointing at the right connector.

From DT-1.0 every screen is DipStick's own; for the full stock NanoVNA-D
screens, flash stock NanoVNA-D.

**Current version: [DT-2.01](../../releases/tag/DT-2.01)** (DT-2.0, tested on real H4s, with a simpler Choke Check). In testing:
[DT-2.03 test 1](../../releases/tag/DT-2.03-test1). Test
builds are on the Releases page as pre-releases; each one's notes say
how far it has been tested, and [RELEASING.md](RELEASING.md) says how to
report that one works. What's new in each version is in
[CHANGELOG-DT.md](CHANGELOG-DT.md).

**New in DT-2.01:** Choke Check has no JIG key any more. On 6m and 2m, MEASURE
walks you through the two lead readings itself, and each theme has its own
colors for good, okay and not effective.

**New in DT-2.0:** a Custom range for any frequency the band lists do not
have, the PORT 2 screens (Loss / Gain, Filter Check and Choke Check),
Everything, one rough calibration from 1.5 to 1000 MHz for the gaps between
the ranges, and a mark on the Smith and R + jX charts where the antenna is
resonant. The firmware is now in two parts, which made the room for them,
so **the H4 file is a `.dfu` or a `.hex`, never a `.bin`**. An update from
DT-1.x keeps your calibrations, saved results and settings.

**User manual:** [DipStick User Manual (PDF)](doc/DipStick-User-Manual.pdf),
with annotated pictures of every screen.

**The book:** [DipStick for Dipsticks (free PDF)](https://hamradiodude.com/documents/dipstick-for-dipsticks.pdf).

**Quick answers:** the [FAQ](FAQ.md) covers which unit takes which file, going
back to stock, calibrations, and the questions asked most often.

| Main menu | Calibrate | Antenna Check | Multi-band scan |
|---|---|---|---|
| ![Main menu](doc/dt/main-menu.png) | ![Calibrate](doc/dt/calibrate-open.png) | ![Antenna Check](doc/dt/antenna-check.png) | ![Multi-band scan](doc/dt/multi-band-scan.png) |

| SWR chart | Smith chart | Cable Check | Coax Test |
|---|---|---|---|
| ![SWR chart](doc/dt/chart-swr.png) | ![Smith chart](doc/dt/chart-smith.png) | ![Cable Check](doc/dt/cable-check.png) | ![Coax Test](doc/dt/coax-test.png) |

## DipStick Lite for the 2.8" NanoVNA-H

Got the smaller **2.8" NanoVNA-H** instead of the H4? **DipStick Lite** puts
DipStick's antenna tools on it: Antenna Check, Tune Mode, SWR Chart, Cable
Check, Coax Test and the calibration wizard, in portrait with the ports on top,
in DipStick's smooth fonts.

**Current version: [Lite 0.18](../../releases/tag/lite-0.18).** It adds a Custom range and a run of fixes. Two real 2.8" units passed its last test build on the Smith file, and the release files are those same files, byte for byte. The release notes say what was not run on a unit.
New in 0.16: MENU and BACK are the last key at the bottom right, ADS-B 978 and 1090, long lists say when there is more, the power-on hang is fixed, and Cable Check reads short cables better.

**Two files. Install one or the other:**

| File | Smith chart | SD card support |
|---|---|---|
| `NanoVNA-H_DipStick-Lite-0.18.bin` | No | Yes |
| `NanoVNA-H_DipStick-Lite-0.18-smith.bin` | Yes | No |

The chip has no room for both. SD card support on Lite means the `sd_list`, `sd_read` and `sd_delete` console commands and running a `config.ini` from a card at power-on. Lite's screens never use the card, so unless you use those, the Smith file loses you nothing. If your H has a card slot, take the card out for the Smith file. You can swap between the two files without losing calibrations.

<img src="doc/dt-lite/smith-chart.png" width="240" alt="Smith Chart on DipStick Lite">

**User manual:** [DipStick Lite User Manual (PDF)](doc/DipStick-Lite-User-Manual.pdf).

| Menu | Antenna Check | Tune Mode | SWR Chart | Cable Check | Coax Test | Calibrate |
|---|---|---|---|---|---|---|
| ![Menu](doc/dt-lite/menu.png) | ![Antenna Check](doc/dt-lite/antenna-check.png) | ![Tune Mode](doc/dt-lite/tune.png) | ![SWR Chart](doc/dt-lite/swr-chart.png) | ![Cable Check](doc/dt-lite/cable-check.png) | ![Coax Test](doc/dt-lite/coax-test.png) | ![Calibrate](doc/dt-lite/calibrate.png) |

**Coax Test** (Lite 0.6+ and DT-1.06+): measure a cable with its far
end open, then shorted, and it works out the cable's impedance (Z0), with no
length or VF needed. Enter the real length first and it also works out the
velocity factor. Handy for odd or home-made transmission lines.

- **Install:** new to this? Follow the [step-by-step guide](INSTALL-Lite.md). In short, the same steps as on the H4 (below), with `NanoVNA-H_DipStick-Lite-x.y.bin` and the two dfu-util lines given here: the Lite file is a `.bin`, so its flash line is not the H4's.
  From the stock firmware, update (DFU) mode is under CONFIG → EXPERT SETTINGS → DFU.
  **On Windows the easiest way is the Windows kit** on the [Lite 0.18 release](../../releases/tag/lite-0.18): unzip it and double-click `install.bat`. **If an install stops partway, do not switch the H off**, whatever that kit's message says: leave it on, replug through a USB 2 hub and run it again ([why](FAQ.md#can-flashing-brick-my-nanovna)).
  **Use dfu-util on the H.** Many H units show *NVM size 64 KB* in
  STM32CubeProgrammer even though they have the full 128 KB, and
  STM32CubeProgrammer won't write a file bigger than the size it shows. dfu-util
  doesn't check, and Lite installs and keeps its calibrations on these units
  ([issue #89](../../issues/89)). If STM32CubeProgrammer shows 128 KB you can use
  it instead: back up 128 KB (size `0x20000`). The two dfu-util commands for the H
  are:
  ```
  dfu-util -d 0483:df11 -a 0 -s 0x08000000:131072 -U h-backup.bin
  dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D NanoVNA-H_DipStick-Lite-x.y.bin
  ```
  Never flash the H4 file onto an H, or the Lite file onto an H4.
- **Update mode**: Menu → Settings → Firmware (press twice), or hold the jog
  button in while switching on.
- **Calibrations** already saved on your H aren't erased. DipStick Lite uses
  calibration slots 0 (HF ALL, 1.5 to 31 MHz), 1 (VHF/UHF) and 2 (LoRa/33cm);
  calibrate each range you use before trusting a reading.
- **Screen** and **Jog** under Settings turn the picture the other way up or
  reverse the jog, if your H is built differently.
- **Sweep points:** 101 per sweep (Antenna Check, SWR Chart, Cable Check, Coax
  Test, calibration), the same as stock firmware on the H; the H4 version uses
  201. Tune Mode measures one frequency over and over.
- **Features:** DipStick Lite is essentially feature-complete. The H's chip is
  nearly full (about 6 KB of its 96 KB left), so from here Lite gets bug fixes
  and small tweaks. New features go to the H4 version first and come to Lite
  only if they fit. The H4 still has room to grow.

Editions of Lite made by others, such as the Italian one, are under
[Community projects](#community-projects).

## Other hardware: NanoVNA-F V2 (experimental)

Have a SYSJOINT **NanoVNA-F V2** (4.3" screen, up to 3 GHz)? A port is under way
in [`NANOVNA_F_V2/`](NANOVNA_F_V2/): DipStick as its own firmware for that board,
installed through the unit's own update drive. **DipStick 2.0 is released for
both boards**, as two files: Rev.D boards take
[2.0 for the Rev.D](../../releases/tag/fv2-2.0), Rev.C boards take
[2.0 for the Rev.C](../../releases/tag/fv2-revc-2.0) (the stock firmware's About screen shows
which you have on its Hardware line). Rename the file to `update.bin` and copy it to the
update drive. F V2 units are built with several different LCD panels: check the
screen ID note in its README before you install. Its README has the full install steps, how to go back to the stock
firmware, and what is known about the hardware. It talks to PC programs such as
NanoVNA-Saver over USB (see the port's README).

**What 2.0 brings.** Both releases came out after owners tested them on their
own units. They bring what DipStick 2.0
has on the H4 to the F V2: the PORT 2 screens (Loss / Gain, Filter Check, Choke Check), a
Custom range and the resonance marks. Take the file for your board: the start screen's
Hardware line says Rev.C or Rev.D. The Rev.C build also corrects that board's readings,
so it is worth taking over any earlier Rev.C build. The rough "1 MHz to 1 GHz"
calibration is on the Rev.D only. Few units are behind either file, and
the PORT 2 measuring is new code, so read a release's notes before you install it.

**User manual:** [DipStick for NanoVNA-F V2 User Manual (PDF)](doc/DipStick-FV2-User-Manual.pdf).

**NanoVNA-F V3:** [DipStick 2.0 for the V3](../../releases/tag/fv3-2.0) is released,
with the PORT 2 screens and Custom range, after two real V3s passed its test
build (Supergoldfish101 and Brunas, issue #296). Nobody on the project has a
V3: it was written from what the V3's stock firmware sends to its chips and
checked against that firmware in an emulator. The first build, V0.1, has run on
one real V3 (a Rev.B board with MAX-type synthesizers, screen ID 008000, tested
by anribeson): the screen and touch work, it calibrates, it read known antennas
and a 50 ohm load correctly, and going back to the stock firmware worked.
V0.2 has also run on a Rev.D board with LMX-type synthesizers (tested by DirtyOptics): calibration, Antenna Check, Multi-band Scan and Cable Check worked. If you own a V3 and
are willing to test, read [the V3 section of the port's README](NANOVNA_F_V2/README.md#nanovna-f-v3-experimental-build) first.

The F V2 ships with closed firmware. It most likely should have been open source
from the start: the NanoVNA-F before it ran a FreeRTOS version of edy555's GPL
NanoVNA firmware, and that source [was published](https://github.com/flyoob/NanoVNA-F).
Anyway, now it has open firmware: this port, along with everything we learned
about the board.

## Other hardware: the original NanoVNA-F (experimental)

Have the **original NanoVNA-F** (the 4.3" unit by BH5HNU / Deepelec, also sold as the
**DeepVNA 101**)? It has its own DipStick build, **[V0.2](../../releases/tag/f-0.2)**:
`NanoVNA-F_DipStick-V0.2.bin`. It has the same screens as the F V2 build and covers 50 kHz
to 1.3 GHz. It is **not** for the NanoVNA-F V2 or V3.

Nobody on the project owns one, so it was built from the maker's published source
([flyoob/NanoVNA-F](https://github.com/flyoob/NanoVNA-F), GPL v3) and tested by its owners.
On the first day it ran on six units, hardware 2.3, 3.1 and 3.2: calibration, a 50 ohm
load, and antennas compared against a RigExpert, another NanoVNA and the stock firmware
(tested by bazatheman0, rioent, R1ch1e-Lee, N7SIX, Flying-Pit and dylanmc, issue #52).
Since then one owner has reported hardware 2.2 working as well (viamarit). V0.2 adds the
knob and the battery gauge on hardware 3.2 (the DeepVNA 101 with the knob), and two 3.2
units passed every check of its last test (Mikahertz and N7SIX).
**Left and right keys do nothing on a three-key unit?** Some hardware 3.1 boards have the
newer processor, and V0.2 takes them for knob boards (found by Woodman1410, issue #339).
[V0.3 test 1](../../releases/tag/f-0.3-test1) is a test build for those boards. It has not
run on a real unit yet.
**Not working yet:** hardware 3.1 units whose bootloader says v2.0.1 and asks for `update2.bin`.
They have a different processor and need a port of their own, so check the bootloader version
before installing. **Colors inverted** (a black background with green keys)? Run the
[hardware check file](../../releases/tag/f-check-1) and post a photo of its screen in issue #52.
There is no USB link to PC programs yet.

Install it like the F V2 build: rename the file to `update.bin`, hold the middle key while
switching on, copy it to the drive that appears. Details and how to go back to stock:
[NANOVNA_F/README.md](NANOVNA_F/README.md).

## Other hardware: NanoVNA V2_2 (SAA-2N)

Have a **NanoVNA V2_2** (for example the Zeenko SAA-2N, 4" screen, up to 3 GHz)?
**ukbodypilot** ported DipStick to it, on the open NanoVNA V2 firmware, and his
port now lives in this repository as well, in [`NANOVNA_V2/`](NANOVNA_V2/)
(PR #225).

**DipStick 2.0 for the SAA-2N is released here:**
[the release page](https://github.com/HamRadioDude/NanoVNA-DipStick/releases/tag/saa2n-2.0).
The V2 firmware was written against a small library, mculib, that has no
license, so nothing built with it could be released from this repository.
DipStick has rewritten those parts as its own GPL code, each checked against
the original, and the released file is built without mculib
([details](NANOVNA_V2/hal/README.md)).
ukbodypilot, the port's author, ran it on his SAA-2N before it was released.
One unit has run it so far, so a report from a second is welcome. His own
builds stay on
[his page](https://github.com/ukbodypilot/NanoVNA-V2-DipStick/releases).

## DipStick VNA: open hardware, in development

A hardware concept for one open VNA that DipStick can grow on: type N connectors, twice the H4's memory, real keys and a
3D-printed case. **It is a concept. It has not been reviewed or built, so please do not order boards from it, and do not
buy one from anyone yet.** Its radio section comes from the NanoVNA-H4 by hugen79, on the original NanoVNA by
edy555. The files, the open questions and how to help are in [`hardware/DipStick-VNA`](hardware/DipStick-VNA/), and the
discussion is in [#487](../../discussions/487).

## Community projects

These are made by other people. They are not built, tested or supported here,
and questions about them go to their makers. A place on this list is a pointer,
not a recommendation. To add a project, open an issue with a link to it.

**Install and try**

- **[nanovna-dipstick.com](https://nanovna-dipstick.com)**, by RaveOfTheWaves of
  the DipStick team. Installs DipStick from Chrome or Edge on an H4 or a 2.8" H,
  hands you the file for the NanoVNA-F V2, and has a demo that runs DipStick in
  your browser. Still in beta.
- **[ds.vu22dx.com](https://ds.vu22dx.com/)**, by VU22DX. Another browser
  installer for the same release files.

**On your phone or computer**

- **[DipDesk](https://github.com/myqrplife/DipDesk)**, by myqrplife. A desktop
  app for Windows and Linux in DipStick's style.
- **[VNA Air](https://vnaair.com)**. A small Bluetooth bridge that plugs into
  the NanoVNA's USB port and sends its readings to a phone or computer, with a
  DipStick-style app.
- **[VNA Mirror](https://vnamirror.com)**. Shows the NanoVNA's screen on your
  computer over USB.

**DipStick on other hardware**

- **SAA-2 and SAA-2N, by juanvelo:**
  [Juanvelo/SAA2-DipStick](https://github.com/Juanvelo/SAA2-DipStick), his own
  port, with an English and Spanish screen ([issue #194](../../issues/194)).
- **SAA-2N, by ukbodypilot:**
  [his own builds](https://github.com/ukbodypilot/NanoVNA-V2-DipStick/releases)
  of the port that is also released here.
- **Original NanoVNA-F, by alvarezschanz-wq:**
  [DipStick-F RF Toolbox](https://github.com/alvarezschanz-wq/NanoVNA-DipStick),
  his own extended edition for the first-generation NanoVNA-F.
- **DeepVNA 101, by SP6VWN:**
  [VNAxis](https://sp6vwn.pages.dev/projects/sp6vwn-vna/), his own firmware
  for the DeepVNA 101 with hardware 3.2, built on DipStick and NanoVNA-D, with
  S21 measurements and a Polish and English screen. A public beta, with
  [its source on GitHub](https://github.com/SP6VWN/VNAxis)
  ([issue #52](../../issues/52)).

**Other editions**

- **Lite in landscape, by Slushy90:**
  [Slushy90/NanoVNA-DipStick](https://github.com/Slushy90/NanoVNA-DipStick),
  DipStick Lite turned on its side for the 2.8" NanoVNA-H, with a few extras
  and its own browser installer ([issue #233](../../issues/233)).
- **Lite in Rust, by halbritt:**
  [halbritt/NanoVNA-DipStick-Rust](https://github.com/halbritt/NanoVNA-DipStick-Rust),
  DipStick Lite's screens on firmware written in Rust for the 2.8" NanoVNA-H.
  Source only: you build it yourself.

**DipStick in other languages**

Each is its maker's own build, with its own version numbers.

- **German, H4, by manucb31:**
  [manucb31/NanoVNA-DipStick-deutsch](https://github.com/manucb31/NanoVNA-DipStick-deutsch),
  DipStick in German for the NanoVNA-H4, with extras of its own
  ([issue #481](../../issues/481)).
- **French, H4, by Steff84300:**
  [Steff84300/NanoVNA-DipStick_FR](https://github.com/Steff84300/NanoVNA-DipStick_FR),
  DipStick in French for the NanoVNA-H4, based on DT-2.01
  ([issue #490](../../issues/490)).
- **Italian, Lite, by iv3ote:**
  [iv3ote/NanoVNA-DipStick-IT](https://github.com/iv3ote/NanoVNA-DipStick-IT),
  DipStick Lite in Italian with an RLC mode of his own
  ([issue #333](../../issues/333)).
- **Polish, H4, by ekspaj:**
  [ekspaj/NanoVNA-DipStick-PL](https://github.com/ekspaj/NanoVNA-DipStick-PL),
  DipStick in Polish for the NanoVNA-H4. Only the on-screen text is changed
  ([issue #476](../../issues/476)).
- **Russian, Lite, by curlysasha:**
  [curlysasha/NanoVNA-DipStick](https://github.com/curlysasha/NanoVNA-DipStick),
  DipStick Lite in Russian for the 2.8" NanoVNA-H, with chart zoom and
  settings for LoRa 868.
- **Spanish, H4, by mrnoize01:**
  [mrnoize01/NanoVNA-DipStick](https://github.com/mrnoize01/NanoVNA-DipStick),
  DipStick in Spanish for the NanoVNA-H4, with extras of its own.
- **Spanish, Lite, by EA2OY:**
  [EA2OY/NanoVNA-DipStick](https://github.com/EA2OY/NanoVNA-DipStick),
  DipStick Lite in Spanish for the 2.8" NanoVNA-H, with filter, multiband and
  LC screens of its own.
- **Spanish, Lite, by ea7bw1809:**
  [ea7bw1809/DipStick-EA](https://github.com/ea7bw1809/DipStick-EA),
  DipStick Lite in Spanish for the 2.8" NanoVNA-H, with a duplexer mode of its
  own. It has an English branch too.
- **Turkish, H4, by karacalibt:**
  [karacalibt/NanoVNA-DipStick](https://github.com/karacalibt/NanoVNA-DipStick),
  DipStick in Turkish for the NanoVNA-H4, with extras of its own.

## Features

- **Portrait, ports on top**, like a handheld analyzer. Big, smooth text
  (Atkinson Hyperlegible) that's easy to read at arm's length.
- **Calibration wizard**: an arrow points at PORT 1, then OPEN, SHORT, LOAD.
  If you attach the wrong part it tells you ("That reads like an OPEN").
  Calibrations are saved by range: HF all bands, VHF/UHF, LoRa/33cm, or one band.
- **Antenna Check**: large SWR at your target frequency with a five-square rating,
  the best SWR and where it is (flagged when the dip is past the sweep edge),
  impedance at the target, 2:1 bandwidth, SWR at both band edges, and a
  **lengthen / shorten** hint. **MODE** (tap it or push the jog) moves the
  target to the CW, digital, SSB, AM or FM part of the band plan for your
  ITU region (Settings → ITU region).
- **Band presets**: 160m to 23cm, LoRa 433/868/915, Airband, MURS, Marine,
  GMRS/FRS and CB. Each shows which saved calibration covers it.
- **Custom range** (from DT-2.0): the last row of BANDS. Type a
  start and an end frequency and it works like a band of your own, for
  anything the lists do not have. The sweep is exactly what you typed.
  **Calibrate → Everything** is one rough calibration over 1.5 to 1000 MHz, used
  only where no other calibration reaches, so a custom range opens without
  calibrating first. Or tap TARGET in Antenna Check and type any frequency:
  it goes to that band, or to a range around the frequency.
- **Band ▲ / ▼**: the arrow keys either side of BAND in Antenna Check step to
  the next band (30m → 20m, 10m → 6m), no menus.
- **Charts**: SWR, Smith (with the 2:1 circle) and R + jX across the band, with
  a marker you move with the jog or a tap: frequency, SWR, impedance and
  return loss at the marker.
- **Cable Check**: coax length (feet or metres, from the coax type's velocity
  factor: pick a cable from the list, or type your own), loss on the band you're using, a loss table for every band from
  160m to 70cm plus LoRa 868 and 915 (with a LoRa calibration), also per
  100 ft / 100 m, and whether the far end is open or
  shorted, with the distance to a short.
- **Coax Test**: a cable's impedance (Z0), measured with the far end open and
  then shorted (Z0 = square root of Z open x Z short, so no length or VF
  needed). Enter the real length and it also works out the velocity factor;
  USE VF saves it as Cable Check's custom VF. Handy for unmarked coax and
  home-made transmission lines.
- **PORT 2 screens** (H4, from DT-2.0), under Advanced. They measure
  what gets from PORT 1 to PORT 2:
  - **Loss / Gain**: the curve in dB with a marker, across the band or wide (a
    third of the band's frequency to three times it). For filters, attenuators,
    amplifiers, cable loss and chokes.
  - **Filter Check**: connect a filter between the ports and it says what kind
    it is (band-pass, low-pass, high-pass, notch), how much your band loses in
    it, where it passes at 3 dB, and what it does at half, twice and three
    times your frequency.
  - **Choke Check**: how many dB a common-mode choke blocks on every HF band,
    160m to 10m, with a rating and its impedance.

  They need the **THRU step** of the calibration: one more reading with a cable
  joining the two ports. The calibration steps offer it after LOAD (it can be
  skipped), and a PORT 2 screen that finds it missing asks for it.
- **Multi-band scan**: best SWR and frequency in every band of a group, for
  multiband antennas, each with a rating of up to five squares.
- **Tune Mode**: one frequency, live. Big SWR with a five-square rating, impedance, series L or C, return
  loss, |Z|, phase and Q, and an SWR meter with a best-seen mark, for adjusting a tuner, a whip or
  a matching network. Jog or the - / + keys move the frequency, or press FREQ
  to type one in (e.g. 14.074 MHz).
- **SD card backup** (H4 hardware 4.3 and later): Settings > Back up to SD saves
  every calibration to the card's `DIPSTICK` folder; Restore from SD brings them
  back. With nothing calibrated, DipStick loads them from the card on first start.
- **Saved Results**: SAVE a reading in Antenna Check (the newest 10 are kept),
  then COMPARE draws it under a live sweep of the same band: before and after
  a trim, a storm or a new feedline.
- **Starter calibrations built in** (HF, VHF/UHF, LoRa/33cm), so a freshly
  flashed H4 measures straight away. They are approximate and say STARTER;
  calibrating a range with your own kit replaces its starter. (Before DT-1.03
  they had OPEN and SHORT swapped; see the changelog. Always do your own.)
- **Help pages**: tap a screen title with a **?** for what the screen does.
- **75 Ω reference** (Settings) for TV coax and 75 Ω antennas.
- Powers up on the **last band you used**.
- **Five themes**: DT (black and yellow), Night red, Daylight, Phosphor green,
  Colorblind-safe. Plus brightness, screen orientation, jog direction, touch
  calibration, generator chip and firmware update mode in Settings.
- Warns when nothing is connected, when the response is flat (dummy load or
  lossy coax), and when there is no calibration.
- A small easter egg, hidden on the About screen.

## Install

Hardware: **NanoVNA-H4** (STM32F303, 4" screen). For the 2.8" NanoVNA-H, see
*DipStick Lite* above.

> **From DT-2.0 the H4 file is a `.dfu` or a `.hex`, not a `.bin`,** because
> the firmware is in two parts with the stock firmware's factory calibration
> between them. The steps below are for DT-2.0 and later. Do not use the
> DT-1.x flash line with `-s 0x08000000` on these files, and do not flash a
> `.bin` made from this source: it holds only the first part.

Flashing can't damage an H4: the update (DFU) mode is built into the chip and
can't be erased, so a flash that goes wrong is always recoverable (see
*If it won't start* below). DipStick is a test release and, like any
third-party firmware, you install it **at your own risk**.

**Before you start**

1. Download `NanoVNA-H4_DipStick-DT-x.y.dfu` from [Releases](../../releases)
   (if you use STM32CubeProgrammer, the `.hex` instead). Check the file's
   SHA-256 against the one on the release page, and make sure it is the **H4**
   file (the NanoVNA-H file gives an H4 a blank screen).
2. Charge the H4 and use a good USB data cable. Don't unplug it while flashing.
   Not sure the cable carries data? Plug the unit in while it is running
   normally and look for a new serial port. Nothing new means a charge-only cable.
   - Windows: a new COM port in Device Manager → Ports.
   - Mac: `ls /dev/cu.usbmodem*`
   - Linux: `ls /dev/ttyACM*`
3. Put the H4 in update (DFU) mode. The screen stays dark.
   - From DipStick: Settings → Firmware update (press twice).
   - From the stock firmware, for a first install: CONFIG → EXPERT SETTINGS →
     DFU → RESET AND ENTER DFU.
   - Or hold the jog button in while switching on. Some older stock versions
     have no DFU entry in the menu (reported on 1.2.14): use this way there.
   - Or, with it plugged in and running, open its serial port in a terminal
     program (for example `screen /dev/cu.usbmodem*` on a Mac) and type
     `reset dfu`, then Enter. This works from stock NanoVNA-D and from DipStick.

**Choose a flashing tool**

| | dfu-util | STM32CubeProgrammer |
|---|---|---|
| Runs on | Linux, Mac, Windows | Windows, Mac, Linux |
| Works on | every H4 | only H4s that show **256 KB** (see step 2) |
| File | the `.dfu` | the `.hex` |
| How | three commands | point and click |

Not sure? Use dfu-util: it works on every H4, and you don't need to know
whether yours is a 128 KB or a 256 KB unit.

**dfu-util**

1. Install it:
   - **Linux**: `sudo apt install dfu-util` (Debian, Ubuntu, Raspberry Pi OS),
     `sudo dnf install dfu-util` (Fedora) or `sudo pacman -S dfu-util` (Arch).
   - **Mac**: `brew install dfu-util`.
   - **Windows**: unpack the
     [dfu-util binaries](https://dfu-util.sourceforge.net/releases/dfu-util-0.11-binaries.tar.xz)
     (7-Zip opens `.tar.xz`) and run the commands below in its `win64` folder.
2. With the H4 in update mode, check that dfu-util sees it:
   ```
   dfu-util -l
   ```
   It should list a device `[0483:df11]`. If it doesn't:
   - **Linux**: if it lists the device but can't open it (`LIBUSB_ERROR_ACCESS`
     or a permission error), put `sudo` in front of this command and the two
     below.
   - **Windows**: install the WinUSB driver for "STM32 BOOTLOADER" with
     [Zadig](https://zadig.akeo.ie/), then try again.
   - **Any system**: check the cable carries data and the screen is dark
     (update mode).
3. Back up (firmware, settings and calibrations):
   ```
   dfu-util -d 0483:df11 -a 0 -s 0x08000000:262144 -U h4-backup.bin
   ```
4. Flash:
   ```
   dfu-util -d 0483:df11 -a 0 -D NanoVNA-H4_DipStick-DT-x.y.dfu
   ```
   dfu-util ends with `Done parsing DfuSe file`. This line has no
   `-s 0x08000000`, because the `.dfu` carries its own addresses. If you leave
   `-s 0x08000000` in, dfu-util stops at
   `This is a DfuSe file, not meant for raw download`.

**STM32CubeProgrammer** (free from ST)

1. Choose **USB**, then **Connect**.
2. Look at **Target information → NVM size**:
   - **256 KB**: carry on below.
   - **128 KB**: stop here and use dfu-util instead. CubeProgrammer won't write
     DipStick on these (*"Operation exceeds memory limits"*), and may not back
     up your calibrations either. See *128 KB units* below.
3. **Back up**: on the Device memory tab, address `0x08000000`, size `0x40000`
   (256 KB), **Read**, then **Save as** `h4-backup.bin`.
4. **Erasing & Programming**: the `.hex`, which carries its own addresses,
   **Start Programming**. Leave "Full chip erase" unticked (it wipes your
   calibrations), and never change the **Option bytes** (that can lock the chip).

**After flashing**: switch it off and on. Check Settings → Generator chip
matches your H4's oscillator chip; updates can reset it. Most new units are
MS5351; hardware version **4.4_ZK** (on the back label) is **SWC5351**.

**Updating to a newer DipStick** is the same thing again: download the newer
file from [Releases](../../releases), put the H4 in update mode (Settings →
Firmware update) and flash it the same way. Your calibrations, saved results
and settings are kept. There is nothing to compile: the files on the Releases
page are ready to flash. (If you do build from source, clone this repository.
The stock NanoVNA-D source builds the stock firmware, and a unit flashed with
it looks as if nothing had happened.)

### 128 KB units

The H4's chip comes in a 128 KB and a 256 KB version made from the same silicon;
ST only guarantees the first 128 KB on the cheaper one. Every H4 build, stock
NanoVNA-D included, uses the full 256 KB (settings and calibrations live at the
top of it), so these units already rely on that memory, and they normally work.
STM32CubeProgrammer shows which one you have, and it is the only tool that
cares: dfu-util flashes both the same way, so with dfu-util you don't need to know.
DipStick has been tested on 256 KB units; on a unit that reports 128 KB it is
**at your own risk**. One 128 KB unit has been reported to lose its
calibrations when switched off (issue #34): DipStick checks every save, and
tells you on the Calibrated screen when the flash did not keep it. If yours
does this, please add your hardware version to that issue.

### If it won't start

Hold the jog button in while switching it on: the screen stays dark and the H4
is in update mode. Install DipStick again, or flash your backup, or the H4
file from [NanoVNA-D releases](https://github.com/DiSlord/NanoVNA-D/releases).
The backup is a plain `.bin`, so flash it with the address:
```
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D h4-backup.bin
```
On a Mac, dfu-util can stop at `Transitioning to dfuMANIFEST state` and not
return. If it shows `File downloaded successfully` and the screen has come
back on, the flash is done: press Ctrl-C.

### Do I need to load calibrations?

No: you can measure straight away. What you start with depends on what was
already there:

| Your H4 before installing | What DipStick does on first start | Shown as |
|---|---|---|
| Already running DipStick 0.8 or later | Keeps your calibrations | your ranges |
| Stock firmware that keeps calibrations where NanoVNA-D does (1.2.50 does), or DipStick 0.6, with a calibration saved (most new H4s ship with one) | Imports it once | **IMPORTED** |
| Older stock firmware that keeps them elsewhere (1.1.01 does) | Imports nothing: calibrate each range you use | **STARTER** until you do |
| An SD card with a `DIPSTICK` folder of `.CAL` files in it | Loads them, if nothing else was found | **FROM SD** |
| Any range still without one (HF, VHF/UHF, LoRa/33cm) | Uses the built-in starter for it | **STARTER** |

Bands outside those ranges (23cm) show **NO CAL** until you calibrate them:
that is normal, not a fault. Press **CAL** on the band (or Main menu →
Calibrate) and follow the arrow: OPEN, SHORT, LOAD with the kit that came with
the H4. About a minute per range, and every band in the range is then ready.

STARTER, IMPORTED and FROM SD calibrations come from another unit (or the
factory's full-range one): they work, but are rough. For the best readings, calibrate each range
you use with your own kit and cables. Then **Settings → Back up to SD** keeps a
copy on the card.

Keep your calibrations when flashing: use the `dfu-util` command above as it
is, or don't tick "Full chip erase" in STM32CubeProgrammer.

To go back to stock, flash your backup or the H4 file from
[NanoVNA-D releases](https://github.com/DiSlord/NanoVNA-D/releases).

**What's different from stock in the H4 build:** from DT-1.0 there is no
Classic Mode: the NanoVNA-D graph screens, menus and keypads are not built, and
DipStick draws everything (that freed about 30 KB for the features above).
Sweeps go up to 201 points instead of 401 (plenty for antennas; Multi-band Scan
uses 51 per band, Tune Mode one frequency), and the serial
console on the internal header pins is off. USB is unchanged, so PC programs
like NanoVNA-Saver and NanoVNA-App connect as usual and can still drive full
sweeps. For the stock screens or 401-point lab work, flash stock NanoVNA-D.

## Quick start

1. **Main menu → Calibrate → HF all bands.** Follow the arrow: OPEN, SHORT,
   LOAD on PORT 1 (top right with the ports facing up). About a minute, once.
   (You can skip this at first: the STARTER calibration gives rough readings.)
2. **Antenna Check → BAND → HF → 20m.** Read the big number. The ▲ / ▼ keys
   either side of BAND step to the next band.
3. Turn the jog to move the target frequency, follow the SHORTEN / LENGTHEN
   hint, sweep again.

Calibrate at the point where your antenna connects (the end of your cable or
adapter). Redo it when you change cables or adapters.

## Controls

| | Jog up / down | Jog press | Jog long press |
|---|---|---|---|
| Lists | move selection | open | back |
| Antenna Check | move target frequency | main menu | main menu |
| Tune Mode | move frequency | next step size | main menu |
| Frequency pad | | enter as MHz | back to Tune Mode |
| Charts | move marker | next chart | main menu |
| Cable Check | coax type | measure | main menu |
| Help pages | | back | back |

Hold the jog up or down to keep moving; the longer you hold, the faster it
goes. The soft keys along the bottom and the list rows also work by touch. In
Antenna Check, tap the TARGET row to put the target back at the band center;
on a chart, tap to put the marker there. Tap a title with a **?** for help.
(Holding the jog *in* at power-on enters DFU update mode on the H4.)

## Building

```
git clone https://github.com/HamRadioDude/NanoVNA-DipStick.git
cd NanoVNA-DipStick
make TARGET=F303          # build/H4.bin  (DipStick, NanoVNA-H4)
make TARGET=F072          # build/H.bin   (DipStick Lite, 2.8" NanoVNA-H)
```
Needs `arm-none-eabi-gcc` (tested with 13.2). Run `make clean` between the two
targets.
With the unit in update mode, `make TARGET=F303 flash` (or `TARGET=F072`) writes
the build with dfu-util.

#### A single-part H4 image (`DT_SINGLE_PART=1`)

```
make TARGET=F303 DT_SINGLE_PART=1     # build/H4.bin, one run of flash, install as a .bin
```

The released H4 firmware is in two parts around the stock calibration slot at
`0x08023800`, which it never writes, so a user can go back to stock firmware
with the factory calibration still there. This option builds it as one run of
flash instead, from `0x08000000` up to DipStick's own slots, with part B's
fonts in `.rodata` with everything else. There is no `.dfu` and no part B: the
`.bin` is the whole image and installs like any other model's.

> **This gives up the stock calibration slot.** An image built this way covers
> `0x08023800`, so installing it erases the factory calibration, and a factory
> calibration that has not been exported is gone for good. **Do not build this
> for an ordinary H4** -- install the released `.dfu` or `.hex`.

It is for an H4 where that slot has already gone and cannot be kept: a unit
running an SD-card boot selector or another loader that owns low flash and
erases everything above it every time it writes a firmware. There the 18 KB
hole protects nothing, and two parts only make the image harder to handle.

The released file is the two-part one; this option is off by default and the
two-part build is byte for byte the same with it off.

### Source map

| File | What it does |
|---|---|
| `vna_modules/dt_ui.c` | Portrait interface: navigation, jog/touch input, calibration wizard, multi-band scan, Cable Check, help |
| `vna_modules/dt_screens.c` | Draws each screen from a plain data model; themes |
| `vna_modules/dt_gfx.c` | Display list rendered in strips, anti-aliased text |
| `vna_modules/dt_analyzer.c` | SWR dip analysis, cable length / loss, 75 Ω reference, band presets, saved-calibration lookup |
| `vna_modules/dt_plot.c` | What the H4 build keeps of `plot.c` (DipStick draws every screen) |
| `vna_modules/dt_starter.c` | Built-in starter calibrations (generated data) |
| `vna_modules/dt_fonts.c` | Generated font bitmaps (see `tools/dtfont.py`, `vna_modules/FONTS-LICENSE.md`) |
| `vna_modules/dtl_ui.c` | DipStick Lite (NanoVNA-H): every screen, drawn with the stock LCD text and fill functions |
| `tools/sim/dt_sim.c` | PC simulator: runs the real UI and analyzer code against a simulated antenna, cal parts, jog, touch and LCD |

### Testing on a PC

```
cd tools/sim
gcc -O1 -w -I../.. -I../../vna_modules -o dt_sim dt_sim.c ../../vna_modules/dt_screens.c \
    ../../vna_modules/dt_gfx.c ../../vna_modules/dt_fonts.c -lm
mkdir -p out && ./dt_sim
```
It walks every screen and path (calibration with wrong parts, bands, multi-band
scan, charts, a simulated coax for Cable Check, settings, help) and saves
screenshots to `out/`.

DipStick Lite has its own simulator, which also checks that a sweep redraws the
screen in place without blanking it:
```
cd tools/sim
gcc -O1 -w -o dtl_sim dtl_sim.c -lm
mkdir -p out_lite && ./dtl_sim
```

## Thanks, RigExpert

RigExpert wrote a careful review of DipStick:
[A close look at the DipStick firmware](https://rigexpert.com/news/a-poor-mans-rigexpert-a-close-look-at-the-dipstick-firmware-for-nanovna-h4-december-11-2026-%C2%B7-rigexpert-ukraine-dipstick-makes-the-nanovna-h4-much-easier-to-use-but-it-does-not-turn-it-i/).
Thank you. Their main point is right: DipStick changes the screen, not the
instrument. This project is not affiliated with RigExpert.

## Credits and licenses

- Firmware: GPL v3 or later, same as NanoVNA-D. See the source headers.
- NanoVNA-D by DiSlord; original NanoVNA by edy555 (ttrftech).
- Power-on band and CB / 23cm presets: ideas from
  [NanoAnalyzer](https://github.com/pcpackrat/NanoAnalyzer) by pcpackrat.

### Contributors

Thank you to everyone who has tested, reported and built DipStick.

**Code and documents**

- **whelgeson**: the coax list and custom velocity factor in Cable Check
  (PR #8), the dfu-util fix for "Operation exceeds memory limits" (issue #7), and
  Antenna Check MODE targets with ITU region band plans (PR #12).
- **ukbodypilot**: the NanoVNA V2_2 port, the `DT_V2` build option (PR #14) and
  a port's own port picture (PR #21); and the same port brought into its own
  folder here, run on his unit (PR #225).
- **ruchirguitar**: on Lite, HF Overview (PR #43), hold the jog to keep moving
  (PR #41), the Power on setting (PR #42) and the hidden-row tap fix (PR #39);
  and USB screenshots that came out scrambled in portrait (PR #40).
- **raveofthewaves**: the calibration-screen overflow, found by running the
  simulators under sanitizers (PR #38); Lite's test and size tools (PR #58),
  smaller build (PR #59) and faster text drawing (PR #61); `touchcal` and
  `touchtest` over USB (PR #60); the `capture` hang reports (issue #80); and
  the project's housekeeping: current build actions pinned to exact versions,
  the storage tests run under sanitizers, pinned Python tools and the testing
  guide in CONTRIBUTING (PRs #171, #172, #222, #234 to #237).
- **slagathor34**: the USB serial port and console for the NanoVNA-F V2
  (PR #160).
- **olibob**: the NanoVNA-F V2 build for Rev.C units (PR #47) and the call sign
  on its main menu (PR #55), both run on a Rev.C unit.
- **tanganyika**: the UK 60m allocation for ITU Region 1 (PR #78), the main
  menu's missing Coax Test note (PR #75), and one dfu-util section for every
  system, with Linux steps (PR #81). In DT-2.0: 8 KB of memory freed on the
  H4 (PR #224), the resonance marks on the Smith and R + jX charts, and Choke
  Check on 6m and 2m with the lead readings that take the test leads out of
  the result (from PR #76; a JIG key in DT-2.0, part of MEASURE from DT-2.01).
- **Specter242**: the fix for PC programs freezing the H4 (pull request #35),
  the board name that lets NanoVNA-Saver sweep Lite to 1.5 GHz (PR #36), and the
  time limit on waiting for a touch to lift (from pull request #37).
- **pid1**: on Lite, the Settings submenu (PR #98) and list keys that move a
  page at a time (PR #96); finding, tracing and testing the `touch` and
  `release` hang (issue #93); hardware runs of Lite 0.13 and 0.14; and install
  and build fixes in this README (PRs #91, #92).
- **bazatheman0, rioent, R1ch1e-Lee, N7SIX, Flying-Pit, dylanmc**: ran the original
  NanoVNA-F hardware check and the first DipStick build for it on their own units,
  within hours, with photos and comparisons (issue #52).
- **chevybowtie**: ADS-B 978 and 1090 in Antenna Check, in the F V2 build from
  V0.17 (from pull request #104).
- **qetuo**: testing and issue reports (band arrows into uncalibrated bands,
  button outlines on the dark themes, SWR at target as the main reading,
  23cm calibration check) and generator chip research (PR #6).

- **KJ5HST**: a review of the H4 build by reading, simulating and testing on a
  4.4_ZK (issues #120 to #130), and the fixes that came from it, now in the
  DT-1.17 test builds: "This band only" picks a slot that does not overwrite
  another band's calibration and asks before replacing one (PR #140), band
  names in the calibration list, and the factory calibration kept through an
  install. In DT-2.0: the two-part layout that made room for it (issue #147),
  first tried on his own H4, the fixes for "No load" flickering, for band
  calibrations taking turns in one slot, for BACK before a band is chosen and
  for "Measuring..." after a PC program, and the THRU step's note (PR #306).
  Found, fixed and bench-tested in the last day before the release: Choke
  Check rows in orange for no reason (PR #330), Filter Check showing another
  band's result (PR #331), "No load" on every band straight after an update
  (PR #329) and Firmware update hanging about one time in ten (PR #332).
- **romeo-echo-mike**: the automatic build for the NanoVNA-F V2, V3 and
  NanoVNA-F (PR #169); on the F V2, the Si5351 divider fixes (PRs #162, #203),
  the spike near 136 MHz (PR #201), and backlight brightness, the 180-degree
  flip and the silent buzzer (PR #166); DipStick 2.0's PORT 2 screens turned on
  for the Rev.C (PR #350); and the Rev.C test runs and battery measurements
  that its release stands on (issue #187). More of his fixes are in test builds
  or under review (PRs #161, #165, #202, #205). The Tune Mode fix in DT-2.0, for
  a frequency that no calibration covers, comes from his PR #165.
- **slagathor34**: NanoVNA-F V2 Rev.D start-up hardening, a crash screen and a
  safe start, and the synthesizer start fixes (PRs #153, #154); the Saved
  Results label overrun (PR #152); the USB console work that PR #211 was built
  from; and the Rev.D brightness, landscape and call sign work (PR #160, under
  review).
- **eriksalo**: the experimental port to the Zeenko LiteVNA 64, and its
  maintainer (PR #150, issue #25).
- **chrismyers2000**: the USB serial port and console for the NanoVNA-F V2,
  built on slagathor34's work and tested on a Rev.C unit (PR #211); the
  mirrored phase turned back in USB scans on the Rev.C (PR #314); and
  attenuator readings on a second Rev.C (PR #347).
- **robiaman**: knob and battery reports on a DeepVNA 101 with hardware 3.2,
  and his own improvements for that board (issue #52, PR #241).
- **Sidpatchy**: an experimental build of full DipStick for the 2.8" NanoVNA-H
  (PR #101). **Waffleslop**: an installer script for the H4 (PR #90).
  **thombowles**: a Signal Generator screen for the H4 (PR #114).
  **uzzambutt**: extended charts and themes for Lite (PR #112). All under
  review.
- **inksmudge16**: the DeepVNA 101 port: the build for hardware 3.2 (PR #299),
  then V0.5 with the USB console, PORT 2 to 600 MHz, checked saves and antenna
  trim, and the fixes that followed (PRs #370, #384, #413).
- **miertink**: the second NanoVNA V2_2 build, for the 2.8" screen (PR #301),
  the fixes from its first run on a real unit (PR #311), the emulator check for
  it (PR #312), and the firmware loader running on Windows.
- **m6c7l**: on the NanoVNA-F V2 Rev.C, the receiver run the way the stock
  firmware runs it, which made its readings more accurate (PRs #347, #367), and
  the build for size that made room for DipStick 2.0 (PR #349); comparison
  readings against other equipment from 14 MHz to 2.4 GHz; the `edelay` console
  fault (issue #465); and the reminder that this list had fallen behind
  (discussion #492).
- **Lukemaster94**: more than thirty fixes and features for the LiteVNA 64, in
  DipStick 2.0 and the 2.1 test builds: the Brightness setting (PR #336), the
  jog push and hold (PRs #338, #359), tuning to 6.3 GHz with the microwave
  bands (PR #361), clearer answers in Antenna Check and Filter Check (PRs #354,
  #375, #382, #407, #408), a THRU step that says when a point clipped (PRs
  #462, #480), and many screen fixes, several of them shared with the H4 and
  the other ports (PRs #362, #381, #425 to #430).
- **zentrog**: the LiteVNA 64 USB fix for "Cannot configure port" on Windows
  (PR #357). **haplm**: on the LiteVNA 64, the V2 USB protocol that lets
  NanoVNA-Saver use it (PR #458) and the USB fix for Windows 11 (PR #483), in
  the 2.1 test builds.
- **wendells01**: on Lite, the Antenna Check target moved with the jog, as on
  the H4 (PR #313, in Lite 0.18).
- **ceotjoe**: the NanoVNA-H4 PLUS build with its rotary encoder (PR #322), and
  the first runs of its test builds.
- **DevRanger**: the rough calibration's label kept clear of the frequency range
  (PR #468), in the 2.1 and DT-2.03 test builds. **thyamarkos**: a safer USB
  console, with the system lock held around its reset, speed change and handoff
  (PR #441), in DT-2.03 test 1.
- **chemicalsno**: the H4 install steps for DT-2.0 and later in this README
  (PR #423).

**Testing and reports**

- **NickLD**: found and measured the LoRa/33cm calibration fault on a 2.8" H,
  and confirmed the fix (issue #72).
- **Damien0505**: found and traced the OPEN-step warning on units with a small
  raw signal (issue #45).
- **cbyrdmo**: ran DT-1.14 and DT-1.15 on a real H4 (issue #73).
- **anribeson**: asked for the NanoVNA-F V3 port and was the first to run it on
  a real V3 (issues #50, #53). **DirtyOptics**: the first V0.2 report, on a
  Rev.D unit (issue #53).
- **sorensandvold-spec**, **SergiuEpure** and **M0MBN**: NanoVNA-F V2 screen and
  update reports, and tests on units with other screens and Rev.C boards
  (issues #30, #33, #49).
- **pelakuti**, **timborn** and **Steven80808**: working reports from other
  units (issues #85, #82, #46).
- **K7BUX**: NanoVNA-Saver failing on the H4 (issue #29).
- **dtpoirot-git**: the touch calibration tap fault (issue #19) and macOS
  install reports (issues #16 to #18, #57).
- **Diaz-762**: the battery percentage on Lite (issue #15).
- **Mesh Dealer Dave** (MeshedUpMeshHead): reporting the 128 KB flashing
  problem with a clear log (issue #7).
- **k2ece** and **ensjens**: reporting the upside-down touchscreen (issue #5).
- **Kalib-KN4V**: reporting the upside-down screen on ST7789 NanoVNA-Hs (issue #9).
- **coreymckay4433** (YouTube): the idea for Coax Test (impedance and velocity
  factor of a cable).
- **superLost2**: a DipStick Lite right-edge text-clipping regression check (PR #87).
- **TrashHauler**: round after round of DT-1.17 test builds on an H4 4.4_ZK,
  starting from a stock backup each time, and the band list that named the
  wrong slot (issue #176). In DT-2.0: the test builds from test 6 on, with
  the SD card checks on exFAT and FAT32, Choke Check compared with the stock
  firmware on a real choke, and the reports behind "no calibration, no
  verdict" and the Tune Mode calibration fix (issue #147).
- **smolz**, **genmce**, **2metertuesday-Albert** and **kb8fjo**: ran the
  DT-2.0 test builds on their own H4s. The read-backs from genmce and smolz
  showed both parts written and the factory calibration untouched
  (issue #147).
- **Slushy90**: found that Antenna Check could say ON TARGET at a very high
  SWR and fixed it on Lite (issue #324, PR #326). The same fix is in DT-2.0
  and in the F V2 test builds.
- **alekm**: a full run of the DT-1.17 test 4 checklist on hardware 4.2, and
  the finding that calibrations from older stock firmware are not imported
  (issue #176).
- **Flying-Pit**, **N7SIX**, **Mikahertz**, **fredzo** and **SP6VWN**: the
  battery reading and the knob on the original NanoVNA-F and DeepVNA 101,
  with probe runs, videos and measurements on hardware 3.1 and 3.2
  (issue #52).
- **G4KCM**: ran the two NanoVNA-F V2 Rev.D test files that narrowed down a
  start-up fault (issue #189).
- **AlainTH**: Lite reports on a 2.8" H, including the Smith chart freeze
  (issues #118, #180). **eto07eto-rgb**: the Lite freeze reports (issue #186).
- **BUSHA** and **apirkle**: ran the LiteVNA 64 port on a second and a third
  unit, and apirkle found a way back to the stock firmware that worked
  (PR #150).
- **WhiteElf**: hardware notes on the NanoVNA-F V2 Rev.C3 (issue #214).
- **NanoVNA-F V2 and V3 testers**: **tech255** found the Rev.C battery reading
  fault, and **cholan2100** and tech255 passed the Rev.C 2.0 tests (issue #187).
  **41south** installed 2.0 on a Rev.D with a screen that had not reported
  before. **longtreeroad2-byte** helped find the reactance sign on Rev.D boards
  with screen 008000 (issue #192). **SiliconKnight42**, **Iz1ywd**, **DL1ABR**
  and **ukeharley** sent V0.18 reports, and ukeharley found the Tune Mode tap
  that typed a digit (issue #292). **albertM-hub**'s Rev.C reports showed what
  the reactance fix had to be. **Supergoldfish101** and **Brunas** ran the V3's
  2.0 tests (issue #296), and **cjk9cjs-cyber** sent the report behind CHECK
  MATCH.
- **Original NanoVNA-F and DeepVNA 101 testers**: **Woodman1410** found that a
  board with a newer processor threw its key presses away, and ran the probe
  file that proved it. **tritius64** ran the DeepVNA 101 build on a unit with
  another screen.
- **Lite testers**: **egoradze** and **marcploranger-art** ran the Lite 0.18
  test rounds. **jnicola** found, tracked down and tested the fault with
  calibrations that came from the stock firmware with Transform turned on
  (PR #309). **K4TFJ** reported that 23cm could not be calibrated
  (issue #281). **Jetfixxxer** and **mprilepok** reported the length and units
  faults fixed in Lite 0.19 test 2, and **Robobiker**'s report improved the
  install kit's wording.
- **LiteVNA 64 testers**: **pakar** ran early builds and helped map the
  hardware. **bburkett52** and **Target0815** run the 2.1 test builds on a
  64-0.3 and a 64-0.3.1. **ronald1711** found that a point that could not be
  read was sent as a perfect match.
- **H4 and H4 PLUS testers**: **highground88** and **RUFFI01** found the dial
  press that sometimes did nothing. **michaelnoardo** ran the H4 PLUS's first
  test build. **fachinformatiker** asked for an electrical delay setting
  (issue #465) and sent the same `edelay` fix (PR #473).
  **DrMark** ran DT-2.03 test 1 on a 4.3_MS and asked for the generator chip
  reminder (issue #491).

Want to help? See [CONTRIBUTING.md](CONTRIBUTING.md).

### Supporters

DipStick is free. Thanks to everyone who supports the channel on
[Buy Me a Coffee](https://buymeacoffee.com/hamradiodude): you keep projects
like this going.

### Licenses and sources

DipStick is free software under the GNU General Public License, version 3 or
later ([LICENSE](LICENSE)), like NanoVNA-D. Every firmware file on the
[releases page](https://github.com/HamRadioDude/NanoVNA-DipStick/releases)
is built from the tagged commit of its release, so the exact source of any
file is always here.

What DipStick builds on, and under which licence:

| Part | Licence | Where |
|---|---|---|
| NanoVNA-D by DiSlord, from the original NanoVNA by edy555 | GPL v3 or later | this repository (copyright headers kept in each file) |
| ChibiOS (H4 and Lite) | GPL v3 (RT) and Apache 2.0 (HAL) | `ChibiOS/` |
| FatFs (SD card) | FatFs licence (BSD style) | `FatFs/` |
| The original NanoVNA-F's radio code, from the maker's public source | GPL v3 or later | `NANOVNA_F/` |
| NanoVNA V2 port (ukbodypilot) | see [NANOVNA_V2/README.md](NANOVNA_V2/README.md#licences-and-credits) | `NANOVNA_V2/` |
| AetherVNA by the AetherSDR project: the hardware layer of the LiteVNA 64 test build | GPL v3 or later | `LITEVNA64/aether/` on the `litevna64-20-test1` branch |
| Text: Atkinson Hyperlegible by the Braille Institute, Ohm sign from DejaVu Sans | SIL Open Font License 1.1 | `vna_modules/FONTS-LICENSE.md` |

**The Windows kits** also contain two programs that are not part of DipStick,
included unchanged from the official dfu-util 0.11 Windows binaries:
**dfu-util** (GPL v2 or later) and **libusb** 1.0.24 (LGPL v2.1 or later). Each
kit carries both licences. Their source code, in the exact versions included,
is on the [third-party sources](https://github.com/HamRadioDude/NanoVNA-DipStick/releases/tag/third-party-sources)
release.

**The DipStick VNA hardware concept** in [`hardware/DipStick-VNA`](hardware/DipStick-VNA/) is not firmware and has its
own license: CERN-OHL-S v2, in the `LICENSE` file of that folder.

**The NanoVNA V2 port** was written against mculib, a library with no licence.
DipStick's builds no longer use it: every part was rewritten as DipStick's own
GPL code in [`NANOVNA_V2/hal/`](NANOVNA_V2/hal/README.md), and mculib is no
longer fetched or linked.

- Original NanoVNA-D README: [doc/README-NanoVNA-D.md](doc/README-NanoVNA-D.md).

Not affiliated with RigExpert or any analyzer maker. Use at your own risk;
the NanoVNA puts out a very low-power signal and is not for transmitter power.

**Dude Tested** · 73
