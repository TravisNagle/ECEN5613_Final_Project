/*
 * File        : midi_in.c
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Byte-at-a-time MIDI 1.0 parser:
 *                 - 0xF8-0xFF real-time: ignored, running status kept;
 *                 - 0xF0 starts SysEx, which is skipped up to the next status
 *                   byte (normally 0xF7);
 *                 - 0xF1-0xF7 system common: ignored, running status cleared;
 *                 - 0x80-0xEF channel status: collect 1 data byte (program
 *                   change, channel pressure) or 2 (the rest), then deliver;
 *                   further data bytes reuse the status (running status).
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : message lengths and running-status rules from the MIDI 1.0
 *               "Summary of MIDI 1.0 Messages" (midi.org)
 */
#include "midi_in.h"
#include "surface.h"

static uint8_t status;      /* running status; 0 = none (data bytes are dropped) */
static uint8_t data1;
static uint8_t count;       /* data bytes collected for the current message */
static uint8_t needed;      /* data bytes the current status takes */

void midi_in_init(void)
{
    status = 0;
    count = 0;
    needed = 0;
}

void midi_in_byte(uint8_t b)
{
    if (b >= 0xF8) {
        return;                         /* real-time */
    }
    if (b & 0x80) {
        count = 0;
        if (b >= 0xF0) {
            status = 0;                 /* SysEx, system common, or uart.c's gap
                                           mark UART_RX_GAP: skip data bytes */
            return;
        }
        status = b;
        needed = ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 1 : 2;
        return;
    }
    if (status == 0) {
        return;                         /* data with no status, or inside SysEx */
    }
    if (count == 0 && needed == 2) {
        data1 = b;
        count = 1;
        return;
    }
    surface_midi_in(status, needed == 2 ? data1 : b, needed == 2 ? b : 0);
    count = 0;
}
