#!/bin/sh
# DipStick (GPL v3 or later): compares hal's DMA and ADC classes with mculib's (see README.md).
# Needs arm-none-eabi-g++, python3 with unicorn and pyelftools (tools/emu/requirements.txt), libopencm3
# built (make -C NANOVNA_V2 does it), and a copy of mculib to compare with, cloned to NANOVNA_V2/mculib
# or named in MCULIB. Usage: sh tests/dma/run.sh [empty output folder] [-v]
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
V2=$(cd "$HERE/../.." && pwd)
MCULIB=${MCULIB:-$V2/mculib}
[ -f "$MCULIB/dma_adc.cpp" ] || { echo "Needs a copy of mculib: clone it to NANOVNA_V2/mculib, or set MCULIB to where it is"; exit 1; }
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
PY=${PYTHON:-python3}
F="-mcpu=cortex-m4 -mthumb -msoft-float -Os -g -std=c++17 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections \
   -DMCULIB_DEVICE_STM32F103 -DSTM32F103 -DSTM32F1 -DGD32F3_NOFPU -DGD32F303CC_NOFPU -I$V2/libopencm3/include"
L="-nostartfiles -Wl,-Ttext=0x08001000 -Wl,-Tdata=0x20000000 -Wl,-Tbss=0x20002000 -Wl,-e,t_adc -Wl,--undefined=t_adc \
   -L$V2/libopencm3/lib -lopencm3_gd32f3_nofpu --specs=nosys.specs -Wl,--no-warn-rwx-segments"
arm-none-eabi-g++ $F -w -I"$MCULIB/include" "$HERE/harness.cpp" "$MCULIB/dma_adc.cpp" "$MCULIB/dma_driver.cpp" $L -o "$OUT/old.elf" 2>/dev/null
arm-none-eabi-g++ $F -Wall -Wextra -I"$V2/hal" "$HERE/harness.cpp" $L -o "$OUT/new.elf" 2>"$OUT/new.log" || { cat "$OUT/new.log"; exit 1; }; grep -v "is not implemented|in function|newlib" "$OUT/new.log" || true
"$PY" "$HERE/run.py" "$OUT/old.elf" "$OUT/new.elf" $2
