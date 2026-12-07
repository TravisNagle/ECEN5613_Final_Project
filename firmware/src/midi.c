/**
* @file midi.c
* @brief This file implements the MIDI message senders.
*
* Builds channel messages and queues them on the UART. Every message carries
* its status byte (no running status) until the KB2040 bridge is shown to pass
* running status through.
*
* @author Travis Nagle
* @date December 7 2026
* @version 3.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "midi.h"
#include "serial.h"

static void send3(uint8_t status, uint8_t data1, uint8_t data2)
{
    serial_putchar(status);
    serial_putchar(data1 & MIDI_DATA_MASK); // & with 0x7F to ensure we fit inside MIDIs 127 data range
    serial_putchar(data2 & MIDI_DATA_MASK);
}

void midi_note_on(uint8_t ch, uint8_t note, uint8_t velocity)
{
    send3(MIDI_NOTE_ON | (ch & MIDI_CHANNEL_MASK), note, velocity);
}

void midi_cc(uint8_t ch, uint8_t controller, uint8_t value)
{
    send3(MIDI_CC | (ch & MIDI_CHANNEL_MASK), controller, value);
}

void midi_pitch_bend(uint8_t ch, uint16_t value14)
{
    /* LSB first: E0 ll mm */
    send3(MIDI_PITCH_BEND | (ch & MIDI_CHANNEL_MASK), value14 & MIDI_DATA_MASK,
          (value14 >> MIDI_PB_MSB_SHIFT) & MIDI_DATA_MASK);
}

void midi_send_raw(__code const uint8_t *bytes, uint8_t len)
{
    while (len--) {
        serial_putchar(*bytes++);
    }
}
