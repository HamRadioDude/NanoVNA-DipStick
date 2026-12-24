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
run choke
# Generator band tables: the H4's (F303) and the H/Lite's
run si5351 -DNANOVNA_F303 -Itools/sim/stub -I. -Ivna_modules
run si5351 -Itools/sim/stub -I. -Ivna_modules
run fv2_revc_sampling -DDT_FV2_REVC -INANOVNA_F_V2 -Ivna_modules
python3 tools/check_argf.py
python3 tools/check_argf.py SMITH=1
python3 tools/check_argf.py CHOKE=1
# DipStick Lite simulator with optional CHOKE=1 (off by default; Standard golden stays untouched)
# with the sanitizers CI uses, alone and with the Smith chart
mkdir -p "$T/out_lite"
for opt in "" SMITH=1; do
  gcc -O1 -g -w -fsanitize=address,undefined -fno-sanitize=object-size -fno-sanitize-recover=undefined \
      -DDT_LITE_CHOKE ${opt:+-DDT_LITE_SMITH} -o "$T/dtl_sim_choke" tools/sim/dtl_sim.c -lm
  echo "== dtl_sim (CHOKE=1 $opt)"
  (cd "$T" && ASAN_OPTIONS=detect_leaks=0 ./dtl_sim_choke) > "$T/dtl_sim_choke.log" 2>&1 ||
    { grep FAIL "$T/dtl_sim_choke.log" || tail -n 30 "$T/dtl_sim_choke.log"; exit 1; }
  tail -n 1 "$T/dtl_sim_choke.log"
done
