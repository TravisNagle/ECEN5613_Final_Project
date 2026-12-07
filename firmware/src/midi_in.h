/**
* @file midi_in.h
* @brief This header file provides an abstraction for the MIDI receive parser.
*
* MIDI receive parser for Reaper's MCU feedback. Assembles channel messages
* (with running status) and hands each complete one to surface_midi_in(). SysEx
* (Reaper's LCD text), system common and real-time bytes are skipped.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef MIDI_IN_H
#define MIDI_IN_H

#include <stdint.h>

/**
 * @brief Clears the running status and the message being collected.
 *
 * @return None.
 */
void midi_in_init(void);

/**
 * @brief Feeds one received byte to the parser.
 *
 * Main loop only, not from the UART ISR.
 *
 * @param b Received byte.
 * @return None.
 */
void midi_in_byte(uint8_t b);

#endif /* MIDI_IN_H */
