/**
* @file buttons.c
* @brief This file implements the debounced read of the panel buttons.
*
* Reads U16 ('244) at 0xF800 once per millisecond. A read of that address
* pulses BTN_OE_N, and U16 drives the buttons onto AD0-AD7. The seven button
* bits are debounced as one byte: a new pattern has to hold for 20 consecutive
* reads before it counts.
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

#include "buttons.h"

static volatile __xdata __at(ADDR_BUTTONS) uint8_t u16_port;

static uint8_t raw_last;                /* set in buttons_init(), not by an initializer */
static uint8_t candidate;               /* pressed bits waiting to be stable */
static uint8_t stable_ms;               /* reads in a row that matched candidate */
static uint8_t state;                   /* debounced pressed bits */
static uint8_t went_down, went_up;      /* edges not yet collected */

void buttons_init(void)
{
    raw_last = BTN_MASK;
    candidate = 0;
    stable_ms = 0;
    state = 0;
    went_down = 0;
    went_up = 0;
}

void buttons_poll(void)
{
    uint8_t now;

    raw_last = u16_port;
    now = (uint8_t)(~raw_last) & BTN_MASK;      /* buttons read 0 when pressed so we invert for ease of use */

    if (now != candidate) {
        candidate = now;
        stable_ms = 0;
        return;
    }
    if (stable_ms < BUTTONS_DEBOUNCE_MS) {
        stable_ms++;
        return;
    }
    if (candidate != state) {
        went_down |= candidate & (uint8_t)~state;
        went_up |= state & (uint8_t)~candidate;
        state = candidate;
    }
}

uint8_t buttons_pressed(void)
{
    uint8_t b = went_down;

    went_down = 0;
    return b;
}

uint8_t buttons_released(void)
{
    uint8_t b = went_up;

    went_up = 0;
    return b;
}

uint8_t buttons_raw(void)
{
    return raw_last;
}
