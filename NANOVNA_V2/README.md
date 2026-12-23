# DipStick for the NanoVNA V2_2 / SAA-2N (experimental)

DipStick for the **NanoVNA V2_2 with the 4" screen**, such as the Zeenko **SAA-2N** (50 kHz to
3 GHz), and in a second build for the **NanoVNA V2_2 with the 2.8" screen** (S-A-A-2). The screens and the analyzer are the same source files the NanoVNA-H4 build uses
(`vna_modules/dt_*.c`), compiled with `DT_V2`. Underneath, they run on the open
[NanoVNA V2 firmware](https://github.com/nanovna-v2/NanoVNA2-firmware) in place of NanoVNA-D.

**A test build of the 4" file is out from this folder:** DipStick 2.0 test 2 for the SAA-2N, on the
[releases page](https://github.com/HamRadioDude/NanoVNA-DipStick/releases). It is the first built
without mculib. The port's own releases are at
[ukbodypilot/NanoVNA-V2-DipStick](https://github.com/ukbodypilot/NanoVNA-V2-DipStick/releases),
the project this folder comes from. Its
[install guide](https://github.com/ukbodypilot/NanoVNA-V2-DipStick/blob/main/doc/INSTALL.md) also
covers Windows and how to go back to the factory firmware. For the 2.8" unit, it is the latest
test release of [miertink/NanoVNA-V2-DipStick](https://github.com/miertink/NanoVNA-V2-DipStick/releases),
which also has a [web flasher](https://miertink.github.io/NanoVNA-V2-DipStick/) for Chrome and Edge.

**Not for other V2 units.** Each file is for its own screen: the 4" one does not work on the 2.8",
nor the other way round. The 3" SAA-2 has a different screen again, and the V2 Plus and Plus4 are
different boards. Neither file works on them.

## Building

Needs `arm-none-eabi-gcc` with newlib, and Python 3. One library, libopencm3, is a git submodule, so fetch
it once (GitHub's "Download ZIP" leaves them out):

    git submodule update --init
    make -C NANOVNA_V2                # 4"
    make -C NANOVNA_V2 SCREEN=28      # 2.8"

The results are `NANOVNA_V2/build/NanoVNA-V2_2-4inch_DipStick-<version>.bin` and
`NANOVNA_V2/build28/NanoVNA-V2_2-2.8inch_DipStick-<version>.bin`. The build stops if it does not
fit, or is not linked for the unit's bootloader.

### DipStick 2.0 on the 4" build

The 4" build turns on DipStick 2.0's features with `DT_FEATURES` in the Makefile: Custom range,
the PORT 2 screens (Loss / Gain, Filter Check, Choke Check) with the THRU step, the resonance marks,
Tune Mode outside a calibration, and the advice gate (#324). They were tried on a real SAA-2N. The
V2 firmware already corrects PORT 2 with a THRU, so `dt/dt_host.h` points DipStick's THRU test at
the V2's own calibration status. `DT_CAL_EVERYTHING` stays off: on the V2 its slot holds the
1 to 3 GHz range. The 2.8" build keeps the 1.17 feature set until it has been tried on its own
hardware.

### The 4" build's first start

After the touch crosses, the 4" build asks two things on a new unit (touch the text that is the
right way up, push the jog up). That sets the screen, the jog's direction and the side where the
calibration pictures show the ports, since displays are fitted either way round in these units.
Pressing the jog in skips it, and a skip is remembered; Settings > Touch calibration runs it again.

### The 2.8" build

The 2.8" panel (ILI9341, 240 x 320 in portrait) has about the same pixel pitch as the 4" ones
(143 against 144 pixels per inch), so the type stays the same size and the screens lose content
instead: half the area, not a smaller copy. `SCREEN=28` defines `DT_V2_28`, which sets the layout
grid to 240 x 320 in `vna_modules/dt_gfx.h`; every layout difference then sits behind `DT_SMALL`
in the shared screen files, at compile time. None of it changes the 4", H4 or F V2 builds: they
come out byte for byte the same.

What differs on the 2.8":

- Fewer rows on some screens (Tune Mode, Antenna Check, Calibrate, About), shorter notes, and help
  pages that turn with MORE or the jog when the text needs more than one screen
- The panel is not turned, so the default rotation is the upright one
- Touch calibration comes up at the first start, while the touch is still on the firmware's default
- A touch needs some pressure (`TOUCH_Z_MIN` in `dt/dt_host.cpp`): without it, noise from a hand on
  the S11 and S21 connectors read as taps

The PC simulator covers it too: build `tools/sim/dt_sim.c` with `-DDT_V2 -DDT_V2_28`.

| File | What it is |
|---|---|
| `dt/dt_host.h`, `dt/dt_host.cpp` | The layer between the two: the NanoVNA-D names that `dt_ui.c` and `dt_analyzer.c` are written against, supplied by the V2 firmware |
| `dt/dt_core.c` | Compiles `dt_ui.c` and `dt_analyzer.c` against that layer |
| `dt/dt_port_arrow.h` | The calibration wizard's picture of where PORT 1 is on this unit |
| `dt/dt_v2stubs.cpp` | Stand-ins for the V2 firmware's own menus and graph, which are left out |
| `dt/dt_shared.h` | The types both sides share |
| `main2.cpp` | The V2 firmware's main loop. DipStick's changes are under `#ifdef DT_V2` |
| `board_v2_1/`, `board_v2_2/` | Pins and clocks. V2_2 is the same board as V2_1 under another name |
| The other `.cpp`, `.hpp` and `.c` files | The V2 firmware: sweep, calibration, flash, screen, touch, USB |
| `hal/` | DipStick's own hardware layer, in place of mculib ([README](hal/README.md)) |
| `libopencm3/` | Submodule: the chip library the V2 firmware uses |
| `tests/` | Checks of `hal/` against mculib, run on a PC |
| `bootload_firmware.py`, `tools/` | Flashing, starting the bootloader, reading the version, and screenshots over USB |
| `tools/emu/` | Runs the built firmware on a PC, for the V2 job's checks ([README](tools/emu/README.md)) |

[PORTING.md](https://github.com/ukbodypilot/NanoVNA-V2-DipStick/blob/main/doc/PORTING.md) explains
how each DipStick function maps to the V2 firmware.

When a declaration in the DipStick section of `nanovna.h` changes, `dt/dt_host.h` needs the same
change.

## Flash and RAM

| Address | Size | What |
|---|---|---|
| `0x08000000` | 16 KB | The unit's bootloader, never written |
| `0x08004000` | 176 KB | DipStick |
| `0x08030000` | 2 KB | Saved results |
| `0x08030800` | 2 KB | Settings and touch calibration |
| `0x08031000` | 5 x 12 KB | Calibrations |

The linker reports how much of the 176 KB and of the 48 KB of RAM is used. The stack gets what is
left of the RAM, about 4.5 KB.

## If it does not start

Hold the jog **in** or **right** while switching on: that goes to the bootloader, ready to flash
again. The check runs before anything else in the firmware, so it works even if the screens do not.
The V2's usual way, the jog held **left**, also starts the bootloader, but on some SAA-2N units it
then does not connect over USB.

## Licences and credits

- **V2 firmware**: by the NanoVNA V2 developers, GPL v3 or later in the files from edy555's NanoVNA,
  LGPL v3 or later in `main2.cpp`. Its repository has no licence file today. It had the GPL v3 in
  December 2019, and [this fork](https://github.com/rsrg/NanoVNA2-firmware/commit/7526a646) still
  has that commit.
- **libopencm3**: LGPL v3 or later. **Touch driver and FFT**: MIT.
- **mculib**: the V2 firmware was written against this library by Gabriel Tenma White, which
  [has no licence](https://github.com/gabriel-tenma-white/mculib/issues/4) apart from one Apache 2.0
  file. **It is no longer used.** `hal/` replaces all of it with code written for DipStick under the
  GPL v3 or later, none of it copied ([hal/README.md](hal/README.md)). The build does not fetch or
  link mculib.
- **The port**: ukbodypilot, GPL v3 or later, like DipStick. **The 2.8" build**:
  miertink, who maintains it and tests it on their own 2.8" V2_2.
