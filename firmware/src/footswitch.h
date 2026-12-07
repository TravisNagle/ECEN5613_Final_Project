/**
* @file footswitch.h
* @brief This header file provides an abstraction for the footswitch board.
*
* The footswitch (button) daughter board on the I2C bus: a PCF8574A at 0x38 + n
* (or a PCF8574 at 0x20 + n), SW1-SW4 on P0-P3 and LED1-LED4 on P4-P7. Switches are debounced 20 ms; LEDs are written only when
* they change.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite pcf8574.c, i2c.c and config.h by Nathan Cohen (Lab 4 code).
* @cite TI PCF8574A datasheet: address table, quasi-bidirectional I/O (inputs
* are written 1) and /INT:
* https://www.ti.com/lit/ds/symlink/pcf8574a.pdf
* @cite TI PCF8574 datasheet (the 0x20 + n variant):
* https://www.ti.com/lit/ds/symlink/pcf8574.pdf
* @cite SparkFun, "I2C" tutorial:
* https://learn.sparkfun.com/tutorials/i2c
* @cite NXP UM10204, "I2C-bus specification and user manual":
* https://www.nxp.com/docs/en/user-guide/UM10204.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef FOOTSWITCH_H
#define FOOTSWITCH_H

#include <stdint.h>

#define FS_SW1  0x01U
#define FS_SW2  0x02U
#define FS_SW3  0x04U
#define FS_SW4  0x08U
#define FS_MASK 0x0FU               /* SW1-SW4 on P0-P3 */

#define FS_READ_PERIOD_MS   5
#define FS_DEBOUNCE_READS   4       /* 4 x 5 ms = 20 ms */
#define FS_SEARCH_PERIOD_MS 1000
#define FS_LEDS_UNKNOWN     0xFF    /* forces the next LED write */

/**
 * @brief Looks for the board and turns the LEDs off.
 *
 * Safe to call with no board connected.
 *
 * @return None.
 */
void footswitch_init(void);

/**
 * @brief Reads the switches every 5 ms, writes changed LEDs, and retries the
 * board search once a second while none is found.
 *
 * Call once per millisecond.
 *
 * @return None.
 */
void footswitch_poll(void);

/**
 * @brief Returns the switches that went down since the last call.
 *
 * Each call clears what it returns.
 *
 * @return FS_SW* bits that were pressed.
 */
uint8_t footswitch_pressed(void);

/**
 * @brief Returns the switches that went up since the last call.
 *
 * Each call clears what it returns.
 *
 * @return FS_SW* bits that were released.
 */
uint8_t footswitch_released(void);

/**
 * @brief Sets which LEDs should be on. Takes effect on the next poll.
 *
 * @param on_mask Bit n = LED n+1 on.
 * @return None.
 */
void footswitch_set_leds(uint8_t on_mask);

/**
 * @brief Reports whether a board is answering.
 *
 * @return Non-zero while a board is answering.
 */
uint8_t footswitch_present(void);

#endif
