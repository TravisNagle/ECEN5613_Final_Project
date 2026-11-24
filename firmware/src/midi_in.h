/*
 * File        : midi_in.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : MIDI receive parser for Reaper's MCU feedback. Assembles channel
 *               messages (with running status) and hands each complete one to
 *               surface_midi_in(). SysEx (Reaper's LCD text), system common and
 *               real-time bytes are skipped.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef MIDI_IN_H
#define MIDI_IN_H

#include <stdint.h>

void midi_in_init(void);

/* Feed one received byte (main loop only, not from the UART ISR). */
void midi_in_byte(uint8_t b);

#endif /* MIDI_IN_H */
