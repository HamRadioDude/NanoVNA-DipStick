# DipStick for the NanoVNA-F V2 (Artery AT32F403A). Bare metal: needs only arm-none-eabi-gcc.
#   make            -> build/NanoVNA-F_V2_DipStick.bin
# To install: power on holding the middle key, copy the file to the drive as update.bin, power off and on.
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
DEFS    = -DDT_V2 -DDT_FV2 -DDT_SCALE2=3
CFLAGS  = -mcpu=cortex-m3 -mthumb -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -std=gnu11 $(DEFS) -I. -I.. -I../vna_modules
LDFLAGS = -T link.ld -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs
SRCS    = dipstick.c hw.c rf.c startup.c dt_fonts_x15.c ../vna_modules/dt_screens.c ../vna_modules/dt_gfx.c
OUT     = build/NanoVNA-F_V2_DipStick

all: $(OUT).bin
$(OUT).elf: $(SRCS) hw.h rf.h otm8009a_init.h link.ld ../vna_modules/dt_ui.c ../vna_modules/dt_analyzer.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) -lm
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
clean:
	rm -rf build
