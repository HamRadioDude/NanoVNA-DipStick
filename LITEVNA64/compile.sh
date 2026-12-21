#!/bin/sh
# DipStick for the LiteVNA 64. Needs only arm-none-eabi-gcc (set CROSS to its prefix if it is not on the PATH).
#   sh compile.sh          ->  build/LiteVNA64_DipStick-$VERSION.bin
#   sh compile.sh info     ->  build/LiteVNA64_Info.bin: writes nothing; shows option bytes and bootloader facts (stack at 224 KB)
#   sh compile.sh eraser   ->  build/LiteVNA64_Eraser.bin: only clears DipStick's saved data (before going back to stock)
# Works in any POSIX shell, Git Bash on Windows included; `make` runs the same script.
set -e
cd "$(dirname "$0")"
VERSION=V2.1-test2
CROSS=${CROSS:-arm-none-eabi-}
OUT=build/LiteVNA64_DipStick-$VERSION
CPU="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard"
COMMON="$CPU -O2 -ffunction-sections -fdata-sections -fsingle-precision-constant -Wall -Wextra"
# AetherVNA's files: as its own Makefile builds them
AETHER="$COMMON -ffreestanding -fno-builtin -Werror -DGIT_VERSION=\"dipstick\""
# DipStick 2.0's features: Custom range, the PORT 2 screens with the THRU step and the choke jig, the
# resonance marks, Tune Mode outside a calibration, and no advice from a dip that is no match (#324).
# Given to every DipStick file, because they change structures dt_screens.c shares with dipstick.c.
FEATURES="-DDT_CUSTOM_RANGE -DDT_S21 -DDT_CHOKE_JIG -DDT_RES_MARK -DDT_TUNE_UNCAL -DDT_ADVICE_GATE"
# DipStick's files: as the NanoVNA-F V2 port builds them
DT="$COMMON -fno-strict-aliasing -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -std=gnu11 \
    -DDT_V2 -DDT_LITEVNA -DDT_FREQ64 -DDT_HOST_PORT_ARROW $FEATURES -DDT_BUILD=\"$VERSION\" -I. -I.. -I../vna_modules"
if [ "$1" = eraser ]; then OUT=build/LiteVNA64_Eraser; DT="$DT -DLV_ERASE_ONLY"; fi
LD=link.ld
if [ "$1" = info ]; then OUT=build/LiteVNA64_Info; DT="$DT -DLV_INFO_ONLY"; mkdir -p build; sed "s/LENGTH = 96K/LENGTH = 224K/" link.ld > build/link_info.ld; LD=build/link_info.ld; fi
mkdir -p build
OBJS=
for f in main gpio usb vna lcd font5x7; do
  ${CROSS}gcc $AETHER -c aether/$f.c -o build/$f.o; OBJS="$OBJS build/$f.o"
done
for f in board console dipstick sd; do
  ${CROSS}gcc $DT -c $f.c -o build/$f.o; OBJS="$OBJS build/$f.o"
done
for f in ff ffunicode; do                 # FatFs, for the microSD slot (sd.c)
  ${CROSS}gcc $DT -Wno-sign-compare -Wno-implicit-fallthrough -Wno-cast-function-type -c ../FatFs/$f.c -o build/$f.o; OBJS="$OBJS build/$f.o"
done
for f in dt_screens dt_gfx dt_fonts; do
  ${CROSS}gcc $DT -c ../vna_modules/$f.c -o build/$f.o; OBJS="$OBJS build/$f.o"
done
${CROSS}gcc $CPU -T $LD -nostartfiles -Wl,--gc-sections -Wl,-Map=$OUT.map -specs=nano.specs -specs=nosys.specs -o $OUT.elf $OBJS -lm
${CROSS}objcopy -O binary $OUT.elf $OUT.bin
${CROSS}size $OUT.elf
