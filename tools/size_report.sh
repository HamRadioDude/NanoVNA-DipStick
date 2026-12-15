#!/usr/bin/env bash
# Flash and RAM use of the H4 and DipStick Lite builds, and the change against
# the baseline checked in for main (doc/SIZES.md).
#
#   tools/size_report.sh                 build both, print the size table
#   tools/size_report.sh --compare       build both, print the change against doc/SIZES.md
#   tools/size_report.sh --baseline      build both, rewrite doc/SIZES.md (on main)
#
# Options:
#   --h4 ELF, --lite ELF   use these builds (each needs its .map, and the H4 its
#                          .bin, beside it) instead of building that target
#   --file FILE            baseline to write or compare against (default doc/SIZES.md)
#   --label TEXT           what --compare calls the baseline (default: FILE)
#
# Limits are not repeated here: they come from the linker map (the same figures
# the linker script checks), and the Lite figures come from tools/check_lite.sh.
# Builds go to build_size_h4/ and build_size_lite/, so build/ is left alone.
# Use the toolchain CI uses (arm-none-eabi-gcc 13.2.1, Ubuntu 24.04's
# gcc-arm-none-eabi 15:13.2.rel1-2), or the figures will not match the baseline.
# --compare only reports: it exits 0 whatever the sizes are. When
# $GITHUB_STEP_SUMMARY is set it also appends the table there.
set -euo pipefail
cd "$(dirname "$0")/.."

mode=report h4= lite= file=doc/SIZES.md label=
while [ $# -gt 0 ]; do
  case $1 in
    --baseline) mode=baseline ;;
    --compare)  mode=compare ;;
    --h4)       h4=$2; shift ;;
    --lite)     lite=$2; shift ;;
    --file)     file=$2; shift ;;
    --label)    label=$2; shift ;;
    -h|--help)  sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $1 (try --help)" >&2; exit 2 ;;
  esac
  shift
done

build() {   # TARGET BUILDDIR
  echo "Building TARGET=$1 into $2/ ..." >&2
  rm -rf "$2"   # from scratch, so no object from another compiler or branch is reused
  make -j"$(nproc)" TARGET="$1" BUILDDIR="$2" >"$2.log" 2>&1 ||
    { tail -n 30 "$2.log" >&2; echo "build failed, full log in $2.log" >&2; exit 1; }
}
if [ -z "$h4" ];   then build F303 build_size_h4;   h4=build_size_h4/H4.elf; fi
if [ -z "$lite" ]; then build F072 build_size_lite; lite=build_size_lite/H.elf; fi

need() { [ -f "$1" ] || { echo "missing $1" >&2; exit 2; }; }
need "$h4"; need "${h4%.elf}.map"; need "${h4%.elf}.bin"
need "$lite"; need "${lite%.elf}.map"

toolchain() {   # ELF -> the compiler strings GCC leaves in .comment, one per compiler
  arm-none-eabi-readelf -p .comment "$1" 2>/dev/null | sed -n 's/.*GCC: //p' | sort -u | paste -sd'+' | sed 's/+/ + /g'
}

# Rows: Target|Measure|Used|Limit   (Free = Limit - Used)
rows=()

# H4: the two limits the linker script checks (NANOVNA_STM32_F303/STM32F303xC.ld)
map=${h4%.elf}.map
flash_org=$(awk '$1 == "flash0" {print $2; exit}' "$map")
ram_org=$(awk '$1 == "ram0" {print $2; exit}' "$map")
slot0=$(sed -n 's/.*ASSERT .*LOADADDR (\.data) + SIZEOF (\.data)) <= \(0x[0-9a-fA-F]*\)).*/\1/p' "$map" | head -n 1)
ram_limit=$(awk '$2 == "DT_RAM_GUARANTEED" {print $1; exit}' "$map")
heap=$(awk '$2 == "__heap_base__" {print $1; exit}' "$map")
for v in flash_org ram_org slot0 ram_limit heap; do
  [ -n "${!v}" ] || { echo "could not read $v from $map" >&2; exit 1; }
done
rows+=("H4|Flash (image, up to stock calibration slot 0)|$(stat -c %s "${h4%.elf}.bin")|$((slot0 - flash_org))")
rows+=("H4|Fixed RAM (data, bss, stacks)|$((heap - ram_org))|$((ram_limit))")

# Lite: everything from tools/check_lite.sh (its symbol contract is its own CI
# step, so its exit status is ignored here)
lite_out=$(env -u GITHUB_STEP_SUMMARY tools/check_lite.sh "$lite" || true)
read -r l_flash l_flash_lim < <(sed -n 's/^Flash: *\([0-9]*\) of \([0-9]*\) bytes.*/\1 \2/p' <<<"$lite_out")
read -r l_ram l_ram_lim < <(sed -n 's/^RAM: *\([0-9]*\) of \([0-9]*\) bytes.*/\1 \2/p' <<<"$lite_out")
[ -n "${l_flash:-}" ] && [ -n "${l_ram:-}" ] || { echo "unexpected tools/check_lite.sh output:" >&2; echo "$lite_out" >&2; exit 1; }
rows+=("Lite|Flash|$l_flash|$l_flash_lim")
rows+=("Lite|Fixed RAM (data, bss, stacks)|$l_ram|$l_ram_lim")
# Area lines: a name, then a byte count
areas=()
while IFS= read -r line; do
  [[ $line =~ ^(.*[^[:space:]])[[:space:]]+([0-9]+)$ ]] && areas+=("${BASH_REMATCH[1]}|${BASH_REMATCH[2]}")
done < <(sed -n '/^$/,/^Symbol contract/p' <<<"$lite_out")

h4_tc=$(toolchain "$h4"); lite_tc=$(toolchain "$lite")

# The baseline file. Only build results go in: no dates or commit ids, so it
# changes only when a size does.
render() {
  echo "# Build sizes"
  echo
  echo "Flash and RAM use of main, in bytes. This file is the baseline that"
  echo "\`tools/size_report.sh --compare\` and CI compare a branch against; it is"
  echo "written by \`tools/size_report.sh --baseline\`. Limits come from the linker"
  echo "map, so they are the same ones the build checks."
  echo
  if [ "$h4_tc" = "$lite_tc" ]; then echo "Toolchain: \`$h4_tc\`"
  else echo "Toolchain: H4 \`$h4_tc\`, Lite \`$lite_tc\`"; fi
  echo
  echo "| Target | Measure | Used | Limit | Free |"
  echo "|---|---|--:|--:|--:|"
  local r t m u l
  for r in "${rows[@]}"; do
    IFS='|' read -r t m u l <<<"$r"
    echo "| $t | $m | $u | $l | $((l - u)) |"
  done
  echo
  echo "DipStick Lite flash by area (symbol sizes from \`tools/check_lite.sh\`):"
  echo
  echo "| Target | Area | Used |"
  echo "|---|---|--:|"
  for r in "${areas[@]}"; do
    IFS='|' read -r m u <<<"$r"
    echo "| Lite | $m | $u |"
  done
}

case $mode in
report)
  render ;;
baseline)
  render >"$file"
  echo "wrote $file" >&2
  [ "$h4_tc" = "$lite_tc" ] && [[ $h4_tc == *"13.2.1"* ]] ||
    echo "warning: not built with the CI toolchain (gcc 13.2.1): $h4_tc" >&2 ;;
compare)
  [ -f "$file" ] || { echo "no baseline $file: nothing to compare against" >&2; exit 0; }
  base_tc=$(sed -n 's/^Toolchain: [^`]*`\([^`]*\)`.*/\1/p' "$file")
  # Baseline: "Target|Measure" -> Used, from both tables
  declare -A base=()
  while IFS='|' read -r _ t m u _; do
    t=${t# }; t=${t% }; m=${m# }; m=${m% }; u=${u// /}
    [[ $u =~ ^[0-9]+$ ]] && base["$t|$m"]=$u
  done <"$file"
  delta() {   # Target Measure Used [Limit]
    local b=${base["$1|$2"]:-} d free=
    [ -n "${4:-}" ] && free=$(( $4 - $3 ))
    if [ -z "$b" ]; then d="new"
    else d=$(( $3 - b )); [ "$d" -gt 0 ] && d="+$d"; fi
    echo "| $1 | $2 | ${b:--} | $3 | $d | ${free:-} |"
  }
  table=$(
    echo "| Target | Measure | Baseline | This build | Change | Free |"
    echo "|---|---|--:|--:|--:|--:|"
    for r in "${rows[@]}"; do IFS='|' read -r t m u l <<<"$r"; delta "$t" "$m" "$u" "$l"; done
    for r in "${areas[@]}"; do IFS='|' read -r m u <<<"$r"; delta Lite "$m" "$u"; done
  )
  notes=()
  [ "$h4_tc" = "$base_tc" ] && [ "$lite_tc" = "$base_tc" ] ||
    notes+=("Toolchain differs from the baseline (\`$base_tc\`; this build: H4 \`$h4_tc\`, Lite \`$lite_tc\`), so the change includes compiler differences.")
  out=$(
    echo "### Size change against ${label:-$file}"
    echo
    echo "$table"
    for n in "${notes[@]}"; do echo; echo "$n"; done
  )
  echo "$out"
  [ -z "${GITHUB_STEP_SUMMARY:-}" ] || echo "$out" >>"$GITHUB_STEP_SUMMARY" ;;
esac
