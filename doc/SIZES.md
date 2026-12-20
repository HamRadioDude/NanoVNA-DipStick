# Build sizes

Flash and RAM use of main, in bytes. This file is the baseline that
`tools/size_report.sh --compare` and CI compare a branch against; it is
written by `tools/size_report.sh --baseline`. Limits come from the linker
map, so they are the same ones the build checks. F V2 fixed RAM is data
and bss; its limit is the RAM size less the stack reserve the linker script
asserts, if it asserts one.

Toolchain: `(Arch Repository) 16.1.0 + (Arch Repository) 16.2.0`

| Target | Measure | Used | Limit | Free |
|---|---|--:|--:|--:|
| H4 | Flash part A (up to stock calibration slot 0) | 138316 | 145408 | 7092 |
| H4 | Flash part B (above stock calibration slot 0) | 22196 | 22528 | 332 |
| H4 | Fixed RAM (data, bss, stacks) | 25280 | 32768 | 7488 |
| Lite | Flash | 89486 | 98304 | 8818 |
| Lite | Fixed RAM (data, bss, stacks) | 14792 | 16384 | 1592 |
| F V2 Rev.D | Flash (image) | 156044 | 229376 | 73332 |
| F V2 Rev.D | Fixed RAM (data, bss; limit keeps the stack reserve) | 68140 | 98304 | 30164 |
| F V2 Rev.C | Flash (image) | 148184 | 180224 | 32040 |
| F V2 Rev.C | Fixed RAM (data, bss; limit keeps the stack reserve) | 53616 | 59392 | 5776 |

DipStick Lite flash by area (symbol sizes from `tools/check_lite.sh`):

| Target | Area | Used |
|---|---|--:|
| Lite | Lite screens (l_*) | 15057 |
| Lite | Analyzer (dt_*) | 7302 |
| Lite | Smooth fonts | 15182 |
| Lite | Stock fonts | 1050 |
| Lite | USB shell commands | 5562 |
| Lite | SD card (FatFs, disk) | 5772 |
| Lite | USB stack | 3350 |
| Lite | printf | 1068 |
| Lite | Soft float (libgcc) | 3396 |
