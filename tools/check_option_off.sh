#!/usr/bin/env bash
# With the build options off, the released files must come out byte for byte the same
# (CONTRIBUTING.md): builds DipStick Lite, its Smith file and the H4 from two commits and
# compares the SHA-256 of every .bin, .hex and .dfu. For a change that only touches an option,
# such as CHOKE=1; a change to the released firmware itself differs, as it should.
#   tools/check_option_off.sh BASE [HEAD]        # commits; HEAD is the one checked out
# Exits non-zero if a file differs, or stops building. One that builds at neither commit is
# reported and skipped.
set -euo pipefail
cd "$(dirname "$0")/.."
base=$(git rev-parse --verify "${1:?usage: tools/check_option_off.sh BASE [HEAD]}^{commit}")
head=$(git rev-parse --verify "${2:-HEAD}^{commit}")
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export SOURCE_DATE_EPOCH=1700000000        # the About screen's build date
jobs=$(( ($(nproc) + 1) / 2 ))

build() {   # base or head, commit: each in a tree of its own, so neither sees the other's files
  mkdir "$T/$1"; git archive "$2" | tar -x -C "$T/$1"
  local b
  for b in "lite TARGET=F072" "smith TARGET=F072 SMITH=1" "h4 TARGET=F303"; do
    # shellcheck disable=SC2086
    set -- "$1" $b
    make -C "$T/$1" -j"$jobs" "${@:3}" VERSION=check BUILDDIR="build_$2" > "$T/$1.$2.log" 2>&1 || touch "$T/$1.$2.failed"
  done
}
build base "$base" & b=$!
build head "$head" & h=$!
wait $b; wait $h

fails=0
for n in lite smith h4; do
  if [ -e "$T/base.$n.failed" ] && [ -e "$T/head.$n.failed" ]; then
    echo "SKIP $n: does not build at either commit: $(grep -m1 -iE 'error|DipStick:' "$T/head.$n.log" || true)"; continue
  elif [ -e "$T/base.$n.failed" ] || [ -e "$T/head.$n.failed" ]; then
    echo "FAIL $n: builds at only one of the two commits"; tail -n 5 "$T"/*."$n.log"; fails=$((fails + 1)); continue
  fi
  files=$(cd "$T/base/build_$n" && shopt -s nullglob && printf '%s\n' H*.bin H*.hex H*.dfu | sort)
  hfiles=$(cd "$T/head/build_$n" && shopt -s nullglob && printf '%s\n' H*.bin H*.hex H*.dfu | sort)
  if [ "$files" != "$hfiles" ] || [ -z "$files" ]; then
    echo "FAIL $n: output file list differs"; fails=$((fails + 1)); continue
  fi
  for f in $files; do
    a=$(sha256sum < "$T/base/build_$n/$f"); c=$(sha256sum < "$T/head/build_$n/$f")
    if [ "$a" = "$c" ]; then echo "same $n $f ${a%% *}"
    else echo "FAIL $n $f ${a%% *} -> ${c%% *}"; fails=$((fails + 1)); fi
  done
done
echo "Options off: $fails file(s) differ from $(git rev-parse --short "$base")"
exit $((fails > 0))
