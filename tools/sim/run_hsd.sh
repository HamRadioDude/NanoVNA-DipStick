#!/bin/sh
# Optional argument: new or existing output directory for the screenshots.
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
out=${1:-"$work/screens"}
mkdir -p "$out/out"
cc=${CC:-cc}
"$cc" -O1 -g -std=gnu11 -DDT_H_SD -Itools/sim/stub -I. -Ivna_modules \
  tools/sim/hsd_card.c FatFs/ff.c -o "$work/card"
mkfs.fat -C "$work/card.img" 4096 >/dev/null
"$work/card" "$work/card.img"
screen_sim() {
  "$cc" -O1 -g -std=gnu11 -DDT_H_SD "$@" -I. -Ivna_modules tools/sim/dt_sim.c \
    vna_modules/dt_screens.c vna_modules/dt_fonts_hsd.c vna_modules/dt_gfx.c -lm -o "$work/screensim"
}
mkdir -p "$work/reference/out"
screen_sim -DDT_H_SD_REFERENCE
(cd "$work/reference" && "$work/screensim" --update "$work/reference.txt" > "$work/reference.log") || {
  cat "$work/reference.log" >&2
  exit 1
}
screen_sim
(cd "$out" && "$work/screensim" --check "$work/reference.txt")
