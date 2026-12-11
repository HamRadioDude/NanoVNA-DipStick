# DipStick for the NanoVNA-F V2 (Artery AT32F403A). Bare metal: needs only arm-none-eabi-gcc.
#   make            -> build/NanoVNA-FV2_DipStick-$(VERSION).bin         (Rev.D)
#   make REVC=1     -> build/NanoVNA-FV2-RevC_DipStick-$(VERSION).bin    (Rev.C)
# To install: rename the file to update.bin, power on holding the middle key, copy it to the drive
# that appears, power off and on. (The unit's bootloader only looks for a file called update.bin.)
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
DEFS    = -DDT_V2 -DDT_FV2 -DDT_SCALE2=3
BOARD   = FV2
LD      = link.ld
ifeq ($(REVC),1)
DEFS   += -DDT_FV2_REVC
BOARD   = FV2-RevC
LD      = link_revc.ld
endif
CFLAGS  = -mcpu=cortex-m3 -mthumb -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -std=gnu11 $(DEFS) -I. -I.. -I../vna_modules
LDFLAGS = -T $(LD) -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs
SRCS    = dipstick.c hw.c rf.c startup.c dt_fonts_x15.c ../vna_modules/dt_screens.c ../vna_modules/dt_gfx.c
VERSION = V0.13
OUT     = build/NanoVNA-$(BOARD)_DipStick-$(VERSION)

all: $(OUT).bin
$(OUT).elf: $(SRCS) hw.h rf.h otm8009a_init.h lcd_panels.h $(LD) ../vna_modules/dt_ui.c ../vna_modules/dt_analyzer.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) -lm
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
clean:
	rm -rf build
