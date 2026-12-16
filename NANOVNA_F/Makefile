# DipStick for the original NanoVNA-F (STM32F103VE): hardware check build. It starts, draws one screen
# and reports what it finds. It does not measure and it never writes to the unit's flash.
# NEVER RUN ON A REAL UNIT YET. Bare metal: needs only arm-none-eabi-gcc.
#   make -> build/NanoVNA-F_DipStick-check-$(VERSION).bin
# To try it: rename the file to update.bin, power on holding the middle key, copy it to the drive that
# appears, power off and on. To go back: the same with the stock update.bin and update.all.
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
VERSION = 1
DEFS    = -DDT_FV2_REVC -DDT_F1 -DF_CHECK_VERSION=\"$(VERSION)\"
CFLAGS  = -mcpu=cortex-m3 -mthumb -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -std=gnu11 $(DEFS) \
          -I. -I../NANOVNA_F_V2 -I.. -I../vna_modules
LDFLAGS = -T link.ld -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs
SRCS    = check.c ../NANOVNA_F_V2/hw.c ../NANOVNA_F_V2/startup.c ../NANOVNA_F_V2/dt_fonts_x15.c
OUT     = build/NanoVNA-F_DipStick-check-$(VERSION)

# The DipStick build itself (experimental, never run on a unit): make dipstick
DS_VERSION = V0.1
DS_DEFS  = -DDT_V2 -DDT_FV2 -DDT_SCALE2=3 -DDT_FV2_REVC -DDT_F1
DS_SRCS  = ../NANOVNA_F_V2/dipstick.c ../NANOVNA_F_V2/hw.c rf_f1.c si5351_f.c aic3204_f.c ../NANOVNA_F_V2/startup.c \
           ../NANOVNA_F_V2/dt_fonts_x15.c ../vna_modules/dt_screens.c ../vna_modules/dt_gfx.c
DS_OUT   = build/NanoVNA-F_DipStick-$(DS_VERSION)
DS_CFLAGS = $(filter-out $(DEFS),$(CFLAGS)) $(DS_DEFS)

# DeepVNA 101 HW3.2 only. Keep the default NanoVNA-F build unchanged.
.PHONY: jm32 test-jm32
jm32:
	$(MAKE) dipstick DS_VERSION=JM32-R10 DS_DEFS="$(DS_DEFS) -DJM_HW32"

test-jm32:
	bash test_jm32.sh

all: $(OUT).bin
dipstick: $(DS_OUT).bin
DS_HEADERS = f_shim.h si5351_f.h $(wildcard ../vna_modules/dt_*.h) \
             $(wildcard ../NANOVNA_F_V2/*.h) ../NANOVNA_F_V2/callsign.c \
             ../vna_modules/dt_ui.c ../vna_modules/dt_analyzer.c
ifneq ($(findstring -DJM_HW32,$(DS_DEFS)),)
DS_HEADERS += encoder32.h jm32.h
endif
$(DS_OUT).elf: $(DS_SRCS) Makefile $(DS_HEADERS) ../NANOVNA_F_V2/link_revc.ld
	@mkdir -p build
	$(CC) $(DS_CFLAGS) -T ../NANOVNA_F_V2/link_revc.ld -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs -o $@ $(DS_SRCS) -lm
$(DS_OUT).bin: $(DS_OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
$(OUT).elf: $(SRCS) ../NANOVNA_F_V2/hw.h link.ld
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS)
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
clean:
	rm -rf build
