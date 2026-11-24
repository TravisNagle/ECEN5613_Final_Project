/*
 * File        : footswitch.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : The footswitch (button) daughter board on the I2C bus: a
 *               PCF8574A at 0x38 + n (or a PCF8574 at 0x20 + n), SW1-SW4 on
 *               P0-P3 and LED1-LED4 on P4-P7 (Hardware_Map 4.3). Switches are
 *               debounced 20 ms; LEDs are written only when they change.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef FOOTSWITCH_H
#define FOOTSWITCH_H

#include <stdint.h>

#define FS_SW1  0x01U
#define FS_SW2  0x02U
#define FS_SW3  0x04U
#define FS_SW4  0x08U

/* Looks for the board; LEDs off. Safe to call with no board connected. */
void footswitch_init(void);

/* Call once per millisecond: reads the switches every 5 ms, writes changed LEDs,
   and retries the board search once a second while none is found. */
void footswitch_poll(void);

/* FS_SW* bits that went down / up since the last call; each call clears them. */
uint8_t footswitch_pressed(void);
uint8_t footswitch_released(void);

/* Bit n = LED n+1 on. Takes effect on the next poll. */
void footswitch_set_leds(uint8_t on_mask);

/* Non-zero while a board is answering. */
uint8_t footswitch_present(void);

#endif /* FOOTSWITCH_H */
