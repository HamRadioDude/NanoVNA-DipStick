#!/bin/bash
# Linux host, from the repository root. Set LMR_OUT to keep simulator images elsewhere.
set -eu
out=${LMR_OUT:-build-lmr/sim}
mkdir -p "$out"
gcc -O1 -g -no-pie -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=object-size \
  -DDT_HOST_TEST -DDT_LMR -DDT_V2 -DDT_FV2 -DDT_SCALE2=3 \
  -I. -Ivna_modules -INANOVNA_F_V2 -o "$out/test" tools/sim/fv2_lmr_test.c \
  vna_modules/dt_screens.c vna_modules/dt_gfx.c NANOVNA_F_V2/dt_fonts_x15.c -lm
(cd "$out" && ./test)
