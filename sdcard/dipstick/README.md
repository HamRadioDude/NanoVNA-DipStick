# DipStick SD-card assets

For the H4 firmware, copy this `dipstick` directory to the SD-card root. The
firmware reads `DIPSTICK/FONTS/HUGE.FNT`, `TITLE.FNT`, `BIG.FNT`, and
`BODYB.FNT` at startup and loads glyphs as needed. Files are checked for their
format, font metrics, length, and CRC; a missing or invalid file uses a
built-in LCD font scaled to preserve the original layout proportions.

H4 builds enable SD font loading by default; use `SD_ASSETS=0` to disable it.
Regenerate these files together with the companion web UI font atlases and LCD
theme bundles from the repository root with:

```sh
python3 tools/generate_companion_assets.py
```

The `data/STARTERS.DAT` asset contains the three approximate H4 startup
calibrations. For an H4 build made with `DT_STARTERS=0`, copy it to
`DIPSTICK/DATA/STARTERS.DAT` on the card. Firmware validates its format and CRC,
then restores only starter ranges that are not already covered by a saved
calibration. If the card or file is unavailable, the user must calibrate those
ranges manually.

Regenerate the starter bundle from the checked-in calibration table with:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror tools/dt_starter_pack.c -o /tmp/dt_starter_pack
/tmp/dt_starter_pack sdcard/dipstick/data/STARTERS.DAT
```

The companion export is written to `sdcard/companion/`. Its generator reads the
checked-in LCD bitmap tables and does not require source TTF files.