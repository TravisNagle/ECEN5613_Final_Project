# File        : Makefile
# Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
# Revision    : 2, 2026-11-23: flags match the bench test; buttons.c, fader.c;
#               flash target. 1, 2026-11-02: first version
# Project     : ECEN 5613 final project, 8051 firmware
# Description : Builds build/main.hex for the AT89C51RC2 with SDCC 4.6.0.
#                 make                      build/main.hex
#                 make clean                remove build/
#                 make flash COM_PORT=COM4  Windows only: FLIP's batchisp
#               Flash with JP_RX in the PC position and SW3 (PSEN) held
#               through reset; move JP_RX back to KB afterwards.
# Leveraged   : flags and the batchisp command line from Nathan Cohen's
#               firmware/bench_test/Makefile

CC      := sdcc
CFLAGS  := -mmcs51 --model-large --std-c11 -Isrc
# U4 (NVSRAM) is removed, so only the 1 KB on-chip XRAM exists (AUXR = 0x0C).
LDFLAGS := -mmcs51 --model-large --code-loc 0x0000 --code-size 0x8000 \
           --xram-loc 0x0000 --xram-size 0x0400 --iram-size 0x100 --out-fmt-ihx

# main.c must come first: SDCC takes the program's entry module from the first object.
SRCS    := src/main.c src/tick.c src/uart.c src/midi.c src/adc.c src/buttons.c src/fader.c \
           src/surface.c src/midi_in.c src/footswitch.c src/i2c.c src/pcf8574.c src/motors.c \
OBJS    := $(patsubst src/%.c,build/%.rel,$(SRCS))
HDRS    := $(wildcard src/*.h)

# Travis's USB-RS232 adapter; override with: make flash COM_PORT=COMn
COM_PORT ?= COM7
ISP_BAUD ?= 57600

all: build/main.hex

build/%.rel: src/%.c $(HDRS) | build
	$(CC) $(CFLAGS) -c $< -o $@

build/main.ihx: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

build/main.hex: build/main.ihx
	packihx $< > $@

build:
	mkdir build

flash: build/main.hex
	batchisp -device at89c51rc2 -hardware RS232 -port $(COM_PORT) -baudrate $(ISP_BAUD) -operation erase f memory flash blankcheck loadbuffer build/main.hex program verify start reset 1

clean:
ifeq ($(OS),Windows_NT)
	if exist build rmdir /s /q build
else
	rm -rf build
endif

.PHONY: all flash clean
