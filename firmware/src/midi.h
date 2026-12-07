/**
* @file midi.h
* @brief This header file provides the MIDI message senders and constants.
*
* MIDI message senders and the Mackie Control (MCU) note numbers Reaper uses
* (README "Mackie Control Messages Used", Hardware_Map section 5). Channels are
* 0-15 (0 = MIDI ch 1).
*
* @author Travis Nagle
* @date December 7 2026
* @version 3.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite https://theproaudiofiles.com/midi-basics/
* @cite MIDI Association, "Summary of MIDI 1.0 Messages": status bytes for Note
* On, Control Change and Pitch Bend:
* https://midi.org/summary-of-midi-1-0-messages
* @cite MIDI Association, "MIDI 1.0 Detailed Specification":
* https://midi.org/midi-1-0-detailed-specification
* @cite Reaper csurf_mcu.cpp (reaper-sdk; main branch, line numbers may drift):
* MCU note numbers (lines 23-26, 91, 676-694, 820-847) and the pitch bend fader
* format (lines 18, 117-119, 430, 449):
* https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp
* @cite "Mackie Control MIDI Map" (third-party table, used as a cross-check):
* https://www.rncbc.org/drupal/files/Mackie%20Control%20MIDI%20Map.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef MIDI_H
#define MIDI_H

#include "board.h"

/* Channel message status bytes (the low four bits are the channel) */
#define MIDI_NOTE_OFF           0x80
#define MIDI_NOTE_ON            0x90
#define MIDI_CC                 0xB0
#define MIDI_PROGRAM_CHANGE     0xC0
#define MIDI_CHANNEL_PRESSURE   0xD0
#define MIDI_PITCH_BEND         0xE0

#define MIDI_STATUS_BIT         0x80    /* set in every status byte, clear in data bytes */
#define MIDI_STATUS_MASK        0xF0    /* the message type */
#define MIDI_CHANNEL_MASK       0x0F
#define MIDI_DATA_MASK          0x7F    /* data bytes are 7 bits */
#define MIDI_SYSTEM_FIRST       0xF0    /* 0xF0 and above: SysEx and system messages */
#define MIDI_REALTIME_FIRST     0xF8    /* 0xF8 and above: real-time messages */

#define MIDI_PB_MAX         16383u      /* 14-bit pitch bend */
#define MIDI_PB_MSB_SHIFT   7           /* the upper 7 bits go in the second data byte */

/* MCU notes, all on channel 1 (index 0). Press = velocity 127, release = 0. */
#define MCU_NOTE_CHANNEL    0               /* MIDI channel 1 */
#define MCU_LAST_STRIP      7               /* strips are 0-7 */
#define MCU_PRESS           0x7F
#define MCU_RELEASE         0x00
#define MCU_REC(n)          (0x00 + (n))    /* strip n = 0-7 */
#define MCU_SOLO(n)         (0x08 + (n))
#define MCU_MUTE(n)         (0x10 + (n))
#define MCU_SELECT(n)       (0x18 + (n))
#define MCU_STOP            0x5D
#define MCU_PLAY            0x5E
#define MCU_RECORD          0x5F
#define MCU_FADER_TOUCH(n)  (0x68 + (n))

/* MCU fader n is pitch bend on channel n (E0 + n). */

/**
 * @brief Sends a note-on message.
 *
 * @param ch MIDI channel, 0-15.
 * @param note Note number, 0-127.
 * @param velocity Velocity, 0-127.
 * @return None.
 */
void midi_note_on(uint8_t ch, uint8_t note, uint8_t velocity);

/**
 * @brief Sends a control change message.
 *
 * @param ch MIDI channel, 0-15.
 * @param controller Controller number, 0-127.
 * @param value Controller value, 0-127.
 * @return None.
 */
void midi_cc(uint8_t ch, uint8_t controller, uint8_t value);

/**
 * @brief Sends a pitch bend message, LSB first.
 *
 * @param ch MIDI channel, 0-15.
 * @param value14 14-bit value, 0-16383.
 * @return None.
 */
void midi_pitch_bend(uint8_t ch, uint16_t value14);

/**
 * @brief Sends bytes as they are.
 *
 * @param bytes Bytes to send, in code memory.
 * @param len Number of bytes.
 * @return None.
 */
void midi_send_raw(__code const uint8_t *bytes, uint8_t len);

#endif /* MIDI_H */
