/*
 * File        : buttons.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Panel buttons read through U16 at 0xF800: the five D-pad
 *               buttons and F1/F2, debounced 20 ms (Hardware_Map 3.7). Bit 7 of
 *               the same byte is the fader 1 touch sensor, passed on raw for
 *               fader.c to debounce.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef BUTTONS_H
#define BUTTONS_H

#include "board.h"

void buttons_init(void);

/* Call once per millisecond: reads 0xF800 and updates the debounced state. */
void buttons_poll(void);

/* BTN_* bits that went down (pressed) or up (released) since the last call;
   each call clears what it returns. */
uint8_t buttons_pressed(void);
uint8_t buttons_released(void);

/* The last byte read from 0xF800, all eight bits (for TOUCH1_BIT). */
uint8_t buttons_raw(void);

#endif /* BUTTONS_H */
