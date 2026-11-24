/*
 * File        : main.c
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 5, 2026-11-23: panel F1/F2 mute tracks 1/2 (surface.c rev 3).
 *               4, 2026-11-23: received bytes are parsed after every 1 ms task
 *               (not only once the ticks have caught up), so Reaper's reply
 *               bursts cannot fill the receive buffer; the status LED blinks at
 *               5 Hz once a received byte has been lost (uart_rx_lost()).
 *               3, 2026-11-23: footswitch board (SW1-SW4 and LEDs), MIDI
 *               receive parser, MCU hello at start-up; button mapping moved to
 *               surface.c.
 *               2, 2026-11-23: panel buttons and touch sensors, two faders,
 *               Nathan's XRAM start-up copy; SW4 no longer used.
 *               1, 2026-11-02: MVP (SW4 Play/Stop, fader 1)
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : The 8051 as a Mackie Control (MCU) surface for Reaper, through
 *               the KB2040 USB-MIDI bridge:
 *                 - footswitch board and panel buttons send MCU button notes;
 *                   the footswitch LEDs show Reaper's state (surface.c);
 *                 - faders 1 and 2 set the volume of strips 1 and 2 (Reaper
 *                   tracks 1 and 2 of the current bank), with touch from the
 *                   knob sensors (fader.c);
 *                 - bytes from Reaper are parsed (midi_in.c) for the LEDs;
 *                 - the status LED blinks at 1 Hz while the main loop runs, and
 *                   at 5 Hz from the first byte from Reaper that was lost;
 *                 - the motors stay off: both PWM pins low and the U14 latch 0.
 *               Interrupts only count or move bytes; the work runs in the main
 *               loop.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : __sdcc_external_startup XRAM copy from Nathan Cohen's
 *               firmware/bench_test/src/main.c (from his Lab 4 main.c)
 */
#include "board.h"
#include "tick.h"
#include "uart.h"
#include "adc.h"
#include "buttons.h"
#include "fader.h"
#include "footswitch.h"
#include "pcf8574.h"        /* its INT0 ISR prototype must be visible here */
#include "midi_in.h"
#include "surface.h"

#define LED_HALF_PERIOD_MS      500     /* 1 Hz: running */
#define LED_HALF_PERIOD_LOST_MS 100     /* 5 Hz: a byte from Reaper was lost since reset */

static volatile __xdata __at(ADDR_MOTOR_LATCH) uint8_t motor_latch;

static uint8_t fader_timer;
static uint16_t led_timer;

/*
 * Copied from Nathan Cohen's bench test (his Lab 4 code). The RC2's internal XRAM
 * ignores the P2 page byte that SDCC's own XINIT copy uses, so initialised xdata
 * above 0x00FF would start with the wrong values; this copies it with MOVX @DPTR.
 * Then AUXR = 0x0C: XRS1:XRS0 = 11 (1 KB on-chip XRAM), EXTRAM = 0, AO = 0 keeps ALE
 * on for the LCD's RS/R/W latch.
 */
unsigned char __sdcc_external_startup(void)
{
    AUXR = 0x0C;
    __asm
        .globl  s_XINIT
        .globl  l_XINIT
        .globl  s_XISEG
        mov     r1,#l_XINIT
        mov     a,r1
        orl     a,#(l_XINIT >> 8)
        jz      00003$
        mov     r2,#((l_XINIT + 255) >> 8)
        mov     r4,#s_XINIT
        mov     r5,#(s_XINIT >> 8)
        mov     r6,#s_XISEG
        mov     r7,#(s_XISEG >> 8)
00001$:
        mov     dpl,r4
        mov     dph,r5
        clr     a
        movc    a,@a+dptr
        inc     dptr
        mov     r4,dpl
        mov     r5,dph
        mov     dpl,r6
        mov     dph,r7
        movx    @dptr,a
        inc     dptr
        mov     r6,dpl
        mov     r7,dph
        djnz    r1,00001$
        djnz    r2,00001$
00003$:
    __endasm;
    return 0;       /* 0: let the C runtime clear the other variables */
}

static void every_ms(void)
{
    buttons_poll();
    footswitch_poll();
    surface_every_ms();

    if (++fader_timer >= FADER_PERIOD_MS) {
        fader_timer = 0;
        faders_task(buttons_raw() & TOUCH1_BIT);
    }

    if (++led_timer >= (uart_rx_lost() ? LED_HALF_PERIOD_LOST_MS : LED_HALF_PERIOD_MS)) {
        led_timer = 0;
        LED_N = !LED_N;
    }
}

void main(void)
{
    uint8_t ticks_done = 0;
    int16_t c;

    /* Motors off (Hardware_Map 3.5 safe state). The port latches reset to 1, which
       would hold both TB6612 PWM inputs high; U14 is cleared by RST_N at reset and
       is written 0 here as well, which keeps STBY low. */
    PWM0 = 0;
    PWM1 = 0;
    motor_latch = 0;

    LED_N = 1;          /* off */
    adc_init();
    buttons_init();
    faders_init();
    surface_init();
    midi_in_init();
    footswitch_init();  /* I2C scan, a few ms; no board connected is fine */
    tick_init();
    uart_init();
    EA = 1;
    surface_announce(); /* Reaper resends its state, so the LEDs start right */

    for (;;) {
        /* one call per elapsed millisecond; late ticks are caught up one per pass */
        if (ticks_done != tick_ms) {
            ticks_done++;
            every_ms();
        }

        /* Reaper's MCU feedback (LEDs are used, the rest is skipped). Parsed after
           every 1 ms task: every_ms() takes up to a few ms when the faders are
           read, and a burst from Reaper arrives at a byte every 320 us. */
        while ((c = uart_getc()) >= 0) {
            midi_in_byte((uint8_t)c);
        }
    }
}
