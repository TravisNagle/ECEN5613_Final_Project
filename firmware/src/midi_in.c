/**
* @file midi_in.c
* @brief This file implements the MIDI receive parser.
*
* Byte-at-a-time MIDI 1.0 parser:
*   - 0xF8-0xFF real-time: ignored, running status kept;
*   - 0xF0 starts SysEx, which is skipped up to the next status byte (normally
*     0xF7);
*   - 0xF1-0xF7 system common: ignored, running status cleared;
*   - 0x80-0xEF channel status: collect 1 data byte (program change, channel
*     pressure) or 2 (the rest), then deliver; further data bytes reuse the
*     status (running status).
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite MIDI 1.0 "Summary of MIDI 1.0 Messages" (midi.org): message lengths
* and running-status rules.
* https://midi.org/summary-of-midi-1-0-messages
* @cite MIDI specification pages (midi.teragonaudio.com): "Running Status" and
* the real-time messages:
* http://midi.teragonaudio.com/tech/midispec/run.htm
* http://midi.teragonaudio.com/tech/midispec.htm
* @cite Reaper csurf_mcu.cpp (reaper-sdk; main branch, line numbers may drift),
* lines 96-106: what Reaper sends to the surface (display SysEx, meters,
* fader positions):
* https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "midi_in.h"
#include "midi.h"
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
    if (b >= MIDI_REALTIME_FIRST) {
        return;                         /* real-time */
    }
    if (b & MIDI_STATUS_BIT) {
        count = 0;
        if (b >= MIDI_SYSTEM_FIRST) {
            status = 0;                 /* SysEx, system common, or serial.c's gap
                                           mark UART_RX_GAP: skip data bytes */
            return;
        }
        status = b;
        needed = ((b & MIDI_STATUS_MASK) == MIDI_PROGRAM_CHANGE
               || (b & MIDI_STATUS_MASK) == MIDI_CHANNEL_PRESSURE) ? 1 : 2;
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
