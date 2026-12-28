#!/bin/sh
# DipStick (GPL v3 or later): compares the hal Si5351 driver with mculib's (see README.md).
# Needs g++, python3 and a copy of mculib to compare with, cloned to NANOVNA_V2/mculib or named
# in MCULIB. Usage: sh tests/si5351/run.sh [empty output folder]
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
V2=$(cd "$HERE/../.." && pwd)
OUT=${1:-$(mktemp -d)}
MCULIB=${MCULIB:-$V2/mculib}
[ -f "$MCULIB/si5351.cpp" ] || { echo "Needs a copy of mculib: clone it to NANOVNA_V2/mculib, or set MCULIB to where it is"; exit 1; }
for w in old new; do
	mkdir -p "$OUT/$w"
	cp "$V2/synthesizers.cpp" "$V2/synthesizers.hpp" "$HERE/board.hpp" "$HERE/common.hpp" "$OUT/$w/"
done
g++ -std=gnu++17 -O2 -w -I"$OUT/old" -I"$MCULIB/include" \
	"$OUT/old/synthesizers.cpp" "$HERE/harness.cpp" "$MCULIB/si5351.cpp" -o "$OUT/t_old"
g++ -std=gnu++17 -O2 -Wall -Wextra -Wno-unused-function -I"$OUT/new" -I"$V2/hal" \
	"$OUT/new/synthesizers.cpp" "$HERE/harness.cpp" "$V2/hal/si5351.cpp" -o "$OUT/t_new"
for t in "v2 1" "randinit 1" "randinit 2" "fuzz 1" "fuzz 2" "quirk 1"; do
	set -- $t
	"$OUT/t_old" "$1" "$2" "$OUT/$1_$2.old" > "$OUT/$1_$2.old.txt"
	"$OUT/t_new" "$1" "$2" "$OUT/$1_$2.new" > "$OUT/$1_$2.new.txt"
	if cmp -s "$OUT/$1_$2.old" "$OUT/$1_$2.new"; then w="all writes the same"; else w="writes differ"; fi
	if cmp -s "$OUT/$1_$2.old.regs" "$OUT/$1_$2.new.regs"; then r="final registers the same"; else r="final registers differ"; fi
	echo "$1 $2: $w, $r"
	cmp -s "$OUT/$1_$2.old" "$OUT/$1_$2.new" || python3 -I "$HERE/difflog.py" "$OUT/$1_$2.old" "$OUT/$1_$2.new"
done
grep -h "^quirk:" "$OUT/quirk_1.old.txt" | sed 's/^/mculib /'
grep -h "^quirk:" "$OUT/quirk_1.new.txt" | sed 's/^/hal    /'
