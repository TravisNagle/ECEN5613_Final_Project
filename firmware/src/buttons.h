/**
* @file buttons.h
* @brief This header file provides an abstraction for the panel buttons.
*
* Panel buttons read through U16 at 0xF800: the five D-pad buttons and F1/F2,
* debounced 20 ms (Hardware_Map 3.7). Bit 7 of the same byte is the fader 1
* touch sensor, passed on raw for fader.c to debounce.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite Jack Ganssle, "A Guide to Debouncing", parts 1 and 2 (Internet Archive
* copies):
* https://web.archive.org/web/20260101050847/https://www.ganssle.com/debouncing.htm
* https://web.archive.org/web/20251214114716/https://www.ganssle.com/debouncing-pt2.htm
* @cite SDCC 4.6.0 manual: __xdata __at absolute addressing:
* https://sdcc.sourceforge.net/doc/sdccman.pdf
* @cite TI SN74HCT244 datasheet (U16, the button buffer):
* https://www.ti.com/lit/ds/symlink/sn74hct244.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef BUTTONS_H
#define BUTTONS_H

#include "board.h"

#define BUTTONS_DEBOUNCE_MS     20      /* Hardware_Map 3.7 */

/**
 * @brief Resets the debounced button state.
 *
 * @return None.
 */
void buttons_init(void);

/**
 * @brief Reads 0xF800 and updates the debounced state.
 *
 * Call once per millisecond.
 *
 * @return None.
 */
void buttons_poll(void);

/**
 * @brief Returns the buttons that went down since the last call.
 *
 * Each call clears what it returns.
 *
 * @return BTN_* bits that were pressed.
 */
uint8_t buttons_pressed(void);

/**
 * @brief Returns the buttons that went up since the last call.
 *
 * Each call clears what it returns.
 *
 * @return BTN_* bits that were released.
 */
uint8_t buttons_released(void);

/**
 * @brief Returns the last byte read from 0xF800.
 *
 * @return All eight bits as read (for TOUCH1_BIT).
 */
uint8_t buttons_raw(void);

#endif
