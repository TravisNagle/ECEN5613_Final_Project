/*
 * File        : buttons.c
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Reads U16 ('244) at 0xF800 once per millisecond. A read of that
 *               address pulses BTN_OE_N, and U16 drives the buttons onto
 *               AD0-AD7. The seven button bits are debounced as one byte: a new
 *               pattern has to hold for 20 consecutive reads before it counts.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : read-and-debounce approach of Nathan Cohen's
 *               firmware/bench_test/src/main.c (which reads the same port)
 */
#include "buttons.h"

#define DEBOUNCE_MS     20      /* Hardware_Map 3.7 */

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
    if (stable_ms < DEBOUNCE_MS) {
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
