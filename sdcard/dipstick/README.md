# DipStick SD-card font assets

For the H4 firmware, copy this `dipstick` directory to the SD-card root. The
firmware reads `DIPSTICK/FONTS/HUGE.FNT`, `TITLE.FNT`, `BIG.FNT`, and
`BODYB.FNT` at startup and loads glyphs as needed. Files are checked for their
format, font metrics, length, and CRC; a missing or invalid file uses a
built-in LCD font scaled to preserve the original layout proportions.

H4 builds enable SD font loading by default; use `SD_ASSETS=0` to disable it.
Regenerate the binary files from the same tables linked into the firmware with:

```sh
gcc -std=c11 -I. tools/dtfont_pack.c vna_modules/dt_fonts.c -o /tmp/dtfont_pack
/tmp/dtfont_pack sdcard/dipstick/fonts
```

The `DIPSTICK/FONTS` folder on the card can contain only the assets that are
available; each font independently falls back if its file cannot be used.