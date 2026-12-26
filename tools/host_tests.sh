#!/usr/bin/env bash
# Host (PC) unit tests for DipStick Lite code that can't run in the simulators:
# the DSP table and ISR math, printf formats, analyzer math, calibration repair.
# Run from anywhere:  tools/host_tests.sh
# Also checks that every %f in the Lite build goes through ARG_F() (check_argf.py).
set -euo pipefail
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CFLAGS="-O2 -Wall -Wextra -Wno-unused-function -Werror"
run() {   # name, extra gcc args...
  local name=$1; shift
  gcc $CFLAGS "$@" -o "$T/$name" "tools/test_$name.c" -lm
  echo "== test_$name"; "$T/$name" | tail -n 2
}
run chprintf
run dtapi_protocol
# Generator band tables: the H4's (F303) and the H/Lite's
run si5351 -DNANOVNA_F303 -Itools/sim/stub -I. -Ivna_modules
run si5351 -Itools/sim/stub -I. -Ivna_modules
run fv2_revc_sampling -DDT_FV2_REVC -INANOVNA_F_V2 -Ivna_modules
gcc $CFLAGS -DNANOVNA_F303 -DSD_ASSETS -I. -o "$T/sd_manager" tools/test_sd_manager.c vna_modules/sd_manager.c FatFs/ff.c FatFs/ffunicode.c -lm
echo "== test_sd_manager"; "$T/sd_manager"
gcc $CFLAGS -DNANOVNA_F303 -DSD_ASSETS -DSD_FORMAT=0 -I. -o "$T/sd_manager_no_format" tools/test_sd_manager.c vna_modules/sd_manager.c FatFs/ff.c FatFs/ffunicode.c -lm
echo "== test_sd_manager_no_format"; "$T/sd_manager_no_format"
gcc $CFLAGS -DSD_ASSETS -DDTAPI -I. -Ivna_modules -o "$T/dt_gfx_cache" tools/test_dt_gfx_cache.c vna_modules/dt_gfx.c vna_modules/dt_font_cache.c vna_modules/dt_fonts.c
echo "== test_dt_gfx_cache"; "$T/dt_gfx_cache"
python3 tools/check_argf.py
python3 tools/check_argf.py SMITH=1
python3 tools/test_generate_companion_assets.py
python3 tools/test_dt_starter_asset.py
python3 tools/sim/test_sd_starter_recovery.py
