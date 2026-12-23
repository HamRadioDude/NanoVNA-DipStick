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
# Generator band tables: the H4's (F303) and the H/Lite's
run si5351 -DNANOVNA_F303 -Itools/sim/stub -I. -Ivna_modules
run si5351 -Itools/sim/stub -I. -Ivna_modules
run fv2_revc_sampling -DDT_FV2_REVC -INANOVNA_F_V2 -Ivna_modules
# The original NanoVNA-F's keys-or-knob check, taken straight out of its source file (#339)
python3 -c "import sys; s = open('NANOVNA_F_V2/hw.c').read(); open(sys.argv[1], 'w').write(s[s.index('static volatile uint8_t enc_on;'):s.index('void SysTick_Handler(void)')])" "$T/enc_extract.h"
run f1_keys_or_knob -I"$T" -Wno-unused-variable
python3 tools/check_argf.py
python3 tools/check_argf.py SMITH=1
