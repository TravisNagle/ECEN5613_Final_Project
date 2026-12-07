#
# @file code.py
# @brief USB-MIDI bridge between the 8051's UART and Reaper.
#
# KB2040 USB-MIDI bridge (A2). Passes bytes both ways, unchanged, between the
# 8051's UART and the KB2040's class-compliant USB-MIDI port, so Reaper sees the
# 8051's MIDI stream. Copy to the CIRCUITPY drive as code.py.
#   8051 P3.1 TXD -> A3 HV1/LV1 -> KB2040 D1 (RX)
#   KB2040 D0 (TX) -> A3 LV2/HV2 -> JP_RX pin 1 -> 8051 P3.0 RXD
# KB2040 pins are 3.3 V only: always go through A3.
#
# @author Travis Nagle
# @date December 7 2026
# @version 2.0
# @tools CircuitPython on the Adafruit KB2040.
#
# @cite CircuitPython usb_midi and busio.UART documentation
# (docs.circuitpython.org):
# https://docs.circuitpython.org/en/latest/shared-bindings/usb_midi/index.html
# https://docs.circuitpython.org/en/latest/shared-bindings/busio/index.html
# @cite CircuitPython source (adafruit/circuitpython): KB2040 pins.c (board.TX,
# board.RX) and usb_midi __init__.c, PortIn.c, PortOut.c (port order, raw byte
# stream):
# https://github.com/adafruit/circuitpython/blob/main/ports/raspberrypi/boards/adafruit_kb2040/pins.c
# https://github.com/adafruit/circuitpython/blob/main/shared-module/usb_midi/__init__.c
# https://github.com/adafruit/circuitpython/blob/main/shared-module/usb_midi/PortIn.c
# https://github.com/adafruit/circuitpython/blob/main/shared-module/usb_midi/PortOut.c
# @cite Adafruit, "Adafruit KB2040" guide: pinout and installing CircuitPython:
# https://learn.adafruit.com/adafruit-kb2040
# @cite USB-IF, "Universal Serial Bus Device Class Definition for MIDI Devices",
# Release 1.0:
# https://www.usb.org/sites/default/files/midi10.pdf
# @cite SparkFun, "Bi-Directional Logic Level Converter Hookup Guide" (A3):
# https://learn.sparkfun.com/tutorials/bi-directional-logic-level-converter-hookup-guide
#
# Drafted with AI assistance (Anthropic Claude). Headers and comments formatted
# with AI assistance.
#

import board
import busio
import usb_midi

# Default MIDI baud rate
BAUD = 31250

# Board pulled from KB2040, board.TX = KB2040 TX pin, board.RX = KB2040 RX pin
uart = busio.UART(board.TX, board.RX, baudrate=BAUD, timeout=0,
                  receiver_buffer_size=256)
usb_in = usb_midi.ports[0]    # from Reaper
usb_out = usb_midi.ports[1]   # to Reaper

while True:
    data = uart.read(64)      # None when nothing is waiting (timeout=0)
    if data:
        usb_out.write(data)
    data = usb_in.read(64)
    if data:
        uart.write(data)
