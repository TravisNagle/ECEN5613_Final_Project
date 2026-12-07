#
# @file Makefile
# @brief Builds and flashes the AT89C51RC2 firmware.
#
# Builds build/main.hex for the AT89C51RC2 with SDCC 4.6.0.
#   make                  build/main.hex
#   make clean            remove build/
#   make flash PORT=COM4  Windows only: FLIP's batchisp
# Flash with JP_RX in the PC position and SW3 (PSEN) held through reset; move
# JP_RX back to KB afterwards.
#
# @author Travis Nagle
# @date December 7 2026
# @version 3.0
# @tools SDCC 4.6.0, BatchISP/FLIP.
#
# @cite Nathan Cohen, firmware/bench_test/Makefile: flags and the batchisp
# command line.
# @cite SDCC 4.6.0 manual: --model-large, --xram-size, and the rule that the
# first object file holds main():
# https://sdcc.sourceforge.net/doc/sdccman.pdf
#
# Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
# comments formatted with AI assistance.
#

SDCC    := sdcc
CFLAGS  := -mmcs51 --model-large --std-c11 -Isrc
# U4 (NVSRAM) is removed, so only the 1 KB on-chip XRAM exists (AUXR = 0x0C).
LDFLAGS := -mmcs51 --model-large --code-loc 0x0000 --code-size 0x8000 \
           --xram-loc 0x0000 --xram-size 0x0400 --iram-size 0x100 --out-fmt-ihx

TARGET  := main

# main.c must come first: SDCC takes the program's entry module from the first object.
SOURCES := src/main.c src/clock.c src/serial.c src/midi.c src/spi.c src/buttons.c src/fader.c \
           src/surface.c src/midi_in.c src/footswitch.c src/i2c.c src/pcf8574.c src/motors.c \
           src/lcd.c
OBJECTS := $(patsubst src/%.c,build/%.rel,$(SOURCES))
HEADERS := $(wildcard src/*.h)

# Travis's USB-RS232 adapter; override with: make flash PORT=COMn
PORT    ?= COM5
BAUD    ?= 57600
DEVICE  ?= at89c51rc2

all: build/$(TARGET).hex

build/%.rel: src/%.c $(HEADERS) | build
	$(SDCC) $(CFLAGS) -c $< -o $@

build/$(TARGET).ihx: $(OBJECTS)
	$(SDCC) $(LDFLAGS) $(OBJECTS) -o $@

build/$(TARGET).hex: build/$(TARGET).ihx
	packihx $< > $@

build:
	mkdir build

flash: build/$(TARGET).hex
	batchisp -device $(DEVICE) -hardware RS232 -port $(PORT) -baudrate $(BAUD) -operation erase f memory flash blankcheck loadbuffer build/$(TARGET).hex program verify start reset 1

clean:
ifeq ($(OS),Windows_NT)
	if exist build rmdir /s /q build
else
	rm -rf build
endif

.PHONY: all flash clean
