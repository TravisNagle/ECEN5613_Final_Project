/*
 * File        : fader.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Faders 1 and 2 as Mackie Control (MCU) faders 1 and 2: position
 *               as pitch bend on channels 1-2, touch as notes 0x68-0x69
 *               (Hardware_Map section 5). Touch comes from the AT42QT1010
 *               sensors (TOUCH1 at 0xF800 bit 7, TOUCH2 on P1.5).
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef FADER_H
#define FADER_H

#include "board.h"

#define FADER_COUNT         2
#define FADER_PERIOD_MS     10      /* call faders_task() this often */

void faders_init(void);

/* Reads both faders and both touch sensors, and sends any MIDI that changed.
   touch1_raw: TOUCH1_BIT from the latest read of 0xF800 (non-zero = touched). */
void faders_task(uint8_t touch1_raw);
uint16_t fader_pb_to_adc(uint8_t n, uint16_t value14);  /* 14-bit MCU fader value -> calibrated reading */
uint8_t fader_touched(uint8_t n);  /* 1 = touched, 0 = not touched */   

#endif /* FADER_H */
