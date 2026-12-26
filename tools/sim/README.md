# DT screen simulator

## Compare H4 screens with and without SD fonts

Run the comparison from the repository root:

```sh
python3 tools/sim/compare_sd_fonts.py
```

The script builds and runs the H4+DTAPI simulator twice: once reading
`HUGE.FNT`, `TITLE.FNT`, `BIG.FNT`, and `BODYB.FNT` from
`sdcard/dipstick/fonts`, and once using the built-in fallback fonts. It checks
that both runs pass and produce matching frames, then compares every PPM
image. No Python packages beyond the standard library are required.

Each run gets a new directory under `tools/sim/out/`. It contains the two
simulator logs and PNG frame sets, a CSV with per-frame metrics, and comparison
images (side by side and a 4× amplified absolute-difference view). The source
PPM captures are removed after the PNGs and comparisons are written.
`RGB_similarity_percent` is 100% minus mean absolute RGB channel error divided
by 255; `exact_pixel_similarity_percent` is the share of pixels whose RGB
values match exactly. These are whole-frame metrics, including unchanged
background areas.

Use `--font-dir PATH` to compare another set of assets, or
`--output-dir PATH` to choose a new output directory. The requested output
directory must not already exist. For example:

```sh
python3 tools/sim/compare_sd_fonts.py --font-dir /media/card/DIPSTICK/FONTS
```