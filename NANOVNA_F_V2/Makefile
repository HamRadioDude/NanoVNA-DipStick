# DipStick for the NanoVNA-F V2 (Artery AT32F403A). Bare metal: needs only arm-none-eabi-gcc.
#   make            -> build/NanoVNA-FV2_DipStick-$(VERSION).bin         (Rev.D)
#   make REVC=1     -> build/NanoVNA-FV2-RevC_DipStick-$(VERSION).bin    (Rev.C)
#   make V3=1       -> build/NanoVNA-FV3_DipStick-$(V3VERSION).bin        (NanoVNA-F V3: V0.2 has run on six real units)
#   make DEEPVNA=1  -> build/DeepVNA-101_DipStick-$(DVVERSION).bin       (Deepelec DeepVNA 101 HW3.2: run on real units; USB console as the F V2's)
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
# The USB console (usb.c, shell.c) on Rev.C and Rev.D, not on the V3. Rev.C keeps S11 only and a smaller queue: its RAM is 64 KB.
USB     = usb.c
DEFS   += -DDT_FV2_USB
ifeq ($(REVC),1)
DEFS   += -DSH_KEEP_S11_ONLY -DTXQ=1024u
endif
RF      = rf.c
CFLAGS  = -mcpu=cortex-m3 -mthumb -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -std=gnu11 $(DEFS) -I. -I.. -I../vna_modules
LDFLAGS = -T $(LD) -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs
SRCS    = dipstick.c hw.c $(RF) $(USB) startup.c dt_fonts_x15.c ../vna_modules/dt_screens.c ../vna_modules/dt_gfx.c
ifeq ($(LMR),1)
ifneq ($(filter 1,$(REVC) $(V3) $(DEEPVNA)),)
$(error LMR=1 is for NanoVNA-F V2 Rev.D only)
endif
DEFS   += -DDT_LMR
BOARD   = FV2-RevD-LMR
LMR_DEPS = $(wildcard lmr_*.h) ../vna_modules/dt_screens.h
endif

# Rev.C is built for size, like the H4, Lite and V2_2 (#59, #138, #297): -Os, with the receiver (rf.c),
# the screen and SPI transfers (hw.c) and pixel drawing (dt_gfx.c) kept at -O2. That leaves 16.5 KB
# more of Rev.C's 176 KB free (V0.19). Rev.D and the V3 are built as before, in one step.
ifneq ($(filter 1,$(REVC) $(LMR)),)
FAST    = hw.c $(RF) ../vna_modules/dt_gfx.c
OBJS    = $(addprefix build/,$(addsuffix .o,$(basename $(notdir $(SRCS)))))
endif
VERSION = V2.0-test8
ifeq ($(LMR),1)
VERSION = 1.0-test1
endif
ifeq ($(REVC),1)
VERSION = V2.0-test3
endif
OUT     = build/NanoVNA-$(BOARD)_DipStick-$(VERSION)
V3VERSION = V2.0-test2
ifeq ($(V3),1)
DEFS   := $(filter-out -DDT_FV2_USB,$(DEFS)) -DDT_FV3
USB     =
LD      = link_v3.ld
RF      = rf_v3.c
OUT     = build/NanoVNA-FV3_DipStick-$(V3VERSION)
endif

DVVERSION = V0.5-test6
ifeq ($(DEEPVNA),1)
DEFS   += -DDT_DEEPVNA -DDT_SWR_COLORS -DTXQ=1024u   # the USB console stays (usb.c, -DDT_FV2_USB): Rev.C's smaller queue, 64 KB RAM
LD      = link_deepvna.ld
RF      = rf_deepvna.c
OUT     = build/DeepVNA-101_DipStick-$(DVVERSION)
endif

all: $(OUT).bin
$(OUT).elf: $(SRCS) $(LMR_DEPS) callsign.c shell.c usb.h hw.h rf.h otm8009a_init.h lcd_panels.h deepvna_lcd.h $(LD) ../vna_modules/dt_ui.c ../vna_modules/dt_analyzer.c
	@mkdir -p build
ifneq ($(filter 1,$(REVC) $(LMR)),)
	$(foreach f,$(SRCS),$(CC) $(if $(filter $(f),$(FAST)),$(CFLAGS),$(subst -O2,-Os,$(CFLAGS))) -c $(f) -o build/$(basename $(notdir $(f))).o &&) true
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) -lm
else
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) -lm
endif
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
# The V3 tuning code on a PC: build/v3check <1 = LMX type, 0 = MAX type> <Hz or "init"> prints what it would send
v3check: rf_v3.c rf.h
	@mkdir -p build
	cc -O1 -Wall -DV3_TEST -I. -o build/v3check rf_v3.c -lm
clean:
	rm -rf build
