/**
* @file footswitch.c
* @brief This file implements the footswitch board's switches and LEDs.
*
* Polls the footswitch board through Nathan Cohen's PCF8574 driver (pcf8574.c,
* unchanged from his Lab 4). One I2C read every 5 ms (about 0.25 ms each); a
* switch pattern has to repeat on 4 reads in a row (20 ms) to count. A read
* that gets no ACK means the board was unplugged: the search then repeats once
* a second. The board's /INT (BUS_INT_N) is not needed for this; pcf_init()
* still enables its INT0 interrupt, which only counts.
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

#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "i2c.h"
#include "pcf8574.h"
#include "footswitch.h"

static uint8_t present;
static uint16_t timer_ms;
static uint8_t candidate;           /* pressed bits waiting to be stable */
static uint8_t stable_reads;
static uint8_t state;               /* debounced pressed bits */
static uint8_t went_down, went_up;
static uint8_t leds_wanted;         /* bit n = LED n+1 on */
static uint8_t leds_written;        /* what the chip has; FS_LEDS_UNKNOWN = unknown */

static void board_found(void)
{
    present = 1;
    candidate = 0;
    stable_reads = 0;
    state = 0;
    leds_written = FS_LEDS_UNKNOWN; /* pcf_init() set its own LED pattern: rewrite */
}

void footswitch_init(void)
{
    i2c_init();
    present = 0;
    timer_ms = 0;
    went_down = 0;
    went_up = 0;
    leds_wanted = 0;
    if (pcf_init()) {
        board_found();
    }
}

static void write_leds(void)
{
    /* LEDs are active low on P4-P7 */
    uint8_t value = (uint8_t)(~(uint8_t)(leds_wanted << PCF_OUTPUT_SHIFT)) & PCF_OUTPUT_MASK;

    if (pcf_write_outputs(value, PCF_OUTPUT_MASK)) {
        leds_written = leds_wanted;
    } else {
        present = 0;
    }
}

static void read_switches(void)
{
    uint8_t pins;
    uint8_t now;

    if (!pcf_read(&pins)) {
        present = 0;                /* no ACK: board gone */
        return;
    }
    now = (uint8_t)(~pins) & FS_MASK;   /* switches read 0 when pressed */

    if (now != candidate) {
        candidate = now;
        stable_reads = 1;
        return;
    }
    if (stable_reads < FS_DEBOUNCE_READS) {
        stable_reads++;
    }
    if (stable_reads >= FS_DEBOUNCE_READS && candidate != state) {
        went_down |= candidate & (uint8_t)~state;
        went_up |= state & (uint8_t)~candidate;
        state = candidate;
    }
}

void footswitch_poll(void)
{
    timer_ms++;

    if (!present) {
        if (timer_ms >= FS_SEARCH_PERIOD_MS) {
            timer_ms = 0;
            if (pcf_init()) {
                board_found();
            }
        }
        return;
    }
    if (timer_ms < FS_READ_PERIOD_MS) {
        return;
    }
    timer_ms = 0;

    read_switches();
    if (present && leds_wanted != leds_written) {
        write_leds();
    }
}

uint8_t footswitch_pressed(void)
{
    uint8_t b = went_down;

    went_down = 0;
    return b;
}

uint8_t footswitch_released(void)
{
    uint8_t b = went_up;

    went_up = 0;
    return b;
}

void footswitch_set_leds(uint8_t on_mask)
{
    leds_wanted = on_mask & FS_MASK;
}

uint8_t footswitch_present(void)
{
    return present;
}
