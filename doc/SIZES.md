# Build sizes

Flash and RAM use of main, in bytes. This file is the baseline that
`tools/size_report.sh --compare` and CI compare a branch against; it is
written by `tools/size_report.sh --baseline`. Limits come from the linker
map, so they are the same ones the build checks.

Toolchain: `(15:13.2.rel1-2) 13.2.1 20231009`

| Target | Measure | Used | Limit | Free |
|---|---|--:|--:|--:|
| H4 | Flash (image, up to stock calibration slot 0) | 145388 | 145408 | 20 |
| H4 | Fixed RAM (data, bss, stacks) | 32672 | 32768 | 96 |
| Lite | Flash | 91632 | 98304 | 6672 |
| Lite | Fixed RAM (data, bss, stacks) | 14792 | 16384 | 1592 |

DipStick Lite flash by area (symbol sizes from `tools/check_lite.sh`):

| Target | Area | Used |
|---|---|--:|
| Lite | Lite screens (l_*) | 15215 |
| Lite | Analyzer (dt_*) | 7144 |
| Lite | Smooth fonts | 15182 |
| Lite | Stock fonts | 1050 |
| Lite | USB shell commands | 5590 |
| Lite | SD card (FatFs, disk) | 5794 |
| Lite | USB stack | 3358 |
| Lite | printf | 1080 |
| Lite | Soft float (libgcc) | 3974 |
