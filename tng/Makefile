# EasyVNA-TNG for the NanoVNA-F V2 (Rev.D, Artery AT32F403A). Needs only arm-none-eabi-gcc.
#   make        -> build/EasyVNA-TNG-FV2-$(VERSION).bin
#   make fonts  -> regenerate fonts.c / dt_fonts.h from fonts/*.woff (needs python3 + pillow)
#   make sim    -> build/sim: draws every screen into PNG files on a PC (needs a host C compiler)
# Install: rename the .bin to update.bin, power on holding the middle key, copy it to the
# drive that appears, eject, power off and on. Back to stock: the same with the stock update.bin.
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
VERSION = 0.4.5
CFLAGS  = -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -std=gnu11 -I. -Iboard
LDFLAGS = -T board/link.ld -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs
SRCS    = main.c core.c gfx.c ui.c usb.c shell.c fonts.c board/hw.c board/rf.c board/startup.c
HDRS    = core.h gfx.h ui.h usb.h dt_fonts.h board/hw.h board/rf.h
OUT     = build/EasyVNA-TNG-FV2-$(VERSION)

OUTC    = build/EasyVNA-TNG-FV2-RevC-$(VERSION)
CFLAGSC = -mcpu=cortex-m3 -mthumb -mfloat-abi=soft -Os -ffunction-sections -fdata-sections -fno-strict-aliasing \
          -Wall -Wextra -Wno-unused-parameter -std=gnu11 -I. -Iboard -DDT_FV2_REVC

all: $(OUT).bin
$(OUT).elf: $(SRCS) $(HDRS) board/link.ld
	@mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) -lm
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
# Rev.C (GigaDevice GD32F103, 64 KB RAM): a test build, no USB
revc: $(OUTC).bin
$(OUTC).elf: $(SRCS) $(HDRS) board/link_revc.ld
	@mkdir -p build
	$(CC) $(CFLAGSC) -T board/link_revc.ld -nostartfiles -Wl,--gc-sections -specs=nano.specs -specs=nosys.specs -o $@ $(SRCS) -lm
$(OUTC).bin: $(OUTC).elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<
fonts:
	python3 tools/mkfonts.py
sim: build/sim
build/sim: $(SRCS) $(HDRS) sim/sim.c
	@mkdir -p build
	cc -O1 -g -DTNG_SIM -I. -Iboard -o $@ sim/sim.c core.c gfx.c ui.c shell.c fonts.c -lm
clean:
	rm -rf build
.PHONY: all revc fonts sim clean
