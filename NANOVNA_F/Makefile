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

all: $(OUT).bin
$(OUT).elf: $(SRCS) ../NANOVNA_F_V2/hw.h link.ld
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS)
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
clean:
	rm -rf build
