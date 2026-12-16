#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
flags=(-std=gnu11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined
       -fno-sanitize=object-size -I. -INANOVNA_F -INANOVNA_F_V2 -Ivna_modules
       -DDT_V2 -DDT_FV2 -DDT_SCALE2=3 -DDT_FV2_REVC)
graphics=(vna_modules/dt_screens.c vna_modules/dt_gfx.c NANOVNA_F_V2/dt_fonts_x15.c)
gcc -Wall -Wextra NANOVNA_F/test_encoder32.c -o "$work/decoder"
"$work/decoder"
gcc "${flags[@]}" -O2 -DJM_HW32 -DDT_F1 -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
  -ffunction-sections -fdata-sections -Wl,--gc-sections NANOVNA_F/test_runtime32.c \
  NANOVNA_F_V2/dt_fonts_x15.c -lm -o "$work/runtime"
timeout 20 "$work/runtime"
gcc "${flags[@]}" -DJM_HW32 NANOVNA_F/test_menu32.c "${graphics[@]}" -lm -o "$work/menu"
"$work/menu"
gcc "${flags[@]}" tools/sim/dt_sim.c "${graphics[@]}" -lm -o "$work/regression"
mkdir "$work/out"
cd "$work"
./regression >regression.log || { tail -40 regression.log; exit 1; }
grep 'ALL PASSED' regression.log
