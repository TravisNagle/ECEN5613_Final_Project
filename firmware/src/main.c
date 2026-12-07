/**
* @file main.c
* @brief This file implements the firmware entry point and main loop.
*
* The 8051 as a Mackie Control (MCU) surface for Reaper, through the KB2040
* USB-MIDI bridge:
*   - footswitch board and panel buttons send MCU button notes; the footswitch
*     LEDs show Reaper's state (surface.c);
*   - faders 1 and 2 set the volume of strips 1 and 2 (Reaper tracks 1 and 2 of
*     the current bank), with touch from the knob sensors (fader.c);
*   - bytes from Reaper are parsed (midi_in.c) for the LEDs and the motors;
*   - the motors move faders 1 and 2 to the positions Reaper sends (motors.c);
*   - the LCD shows the start-up menu and the selected track (lcd.c, surface.c);
*   - the status LED blinks at 1 Hz while the main loop runs, and at 5 Hz from
*     the first byte from Reaper that was lost.
* Interrupts only count or move bytes; the work runs in the main loop.
*
* @author Travis Nagle
* @date December 7 2026
* @version 6.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite SDCC library source lib/src/mcs51/crtxinit.asm (Erik Petrich, 2004):
* SDCC's own XINIT copy loop, which the XRAM copy has the same structure as.
* @cite SDCC 4.6.0 manual, section 3.5.11 (__sdcc_external_startup) and
* section 4.1.4 (MCS51/DS390 Startup Code):
* https://sdcc.sourceforge.net/doc/sdccman.pdf
* @cite Atmel AT89C51RB2/RC2 datasheet (doc4180), AUXR register (Table 19):
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4180.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "board.h"
#include "clock.h"
#include "serial.h"
#include "spi.h"
#include "buttons.h"
#include "fader.h"
#include "footswitch.h"
#include "pcf8574.h"
#include "midi_in.h"
#include "surface.h"
#include "motors.h"
#include "lcd.h"

#define LED_HALF_PERIOD_MS      500     /* 1 Hz: running */
#define LED_HALF_PERIOD_LOST_MS 100     /* 5 Hz: a byte from Reaper was lost since reset */
#define LED_OFF                 1U      /* LED_N is lit when 0 */
#define INTERRUPTS_ENABLED      1U
/* XRS1:XRS0 = 11 (1 KB on-chip XRAM), EXTRAM = 0, AO = 0 */
#define AUXR_INIT               0x0CU

static uint8_t fader_timer;
static uint16_t led_timer;

/*
 * Copied from Nathan Cohen's bench test (his Lab 4 code). The RC2's internal XRAM
 * ignores the P2 page byte that SDCC's own XINIT copy uses, so initialised xdata
 * above 0x00FF would start with the wrong values; this copies it with MOVX @DPTR.
 * Then AUXR = AUXR_INIT (0x0C): XRS1:XRS0 = 11 (1 KB on-chip XRAM), EXTRAM = 0, AO = 0 keeps ALE
 * on for the LCD's RS/R/W latch.
 *
 * Sources:
 *   - Nathan Cohen, firmware/bench_test/src/main.c, copied there from his Lab 4
 *     main.c.
 *   - SDCC's own XINIT copy, lib/src/mcs51/crtxinit.asm (Erik Petrich, 2004; GPL
 *     with the SDCC linking exception). The loop below has the same structure,
 *     with the P2-paged MOVX @R0 replaced by MOVX @DPTR.
 *   - SDCC 4.6.0 manual, section 3.5.11 (__sdcc_external_startup) and section
 *     4.1.4 (MCS51/DS390 Startup Code): https://sdcc.sourceforge.net/doc/sdccman.pdf
 */
unsigned char __sdcc_external_startup(void)
{
    AUXR = AUXR_INIT;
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
    motors_task();

    if (++fader_timer >= FADER_PERIOD_MS) {
        fader_timer = 0;
        faders_task(buttons_raw() & TOUCH1_BIT);
    }

    if (++led_timer >= (serial_rx_lost() ? LED_HALF_PERIOD_LOST_MS : LED_HALF_PERIOD_MS)) {
        led_timer = 0;
        LED_N = !LED_N;
    }
}

void main(void)
{
    uint8_t ticks_done = 0;
    int16_t c;

    motors_init();

    LED_N = LED_OFF;
    spi_init();
    buttons_init();
    faders_init();
    surface_init();
    midi_in_init();
    footswitch_init();  /* I2C scan, a few ms; no board connected is fine */
    lcdinit();
    clock_init();
    serial_init();
    EA = INTERRUPTS_ENABLED;
    surface_announce(); /* Reaper resends its state, so the LEDs start right */

    lcdgotoxy(SURFACE_MENU_TITLE_ROW, SURFACE_MENU_FIRST_COLUMN);
    lcdputstr("ECEN 5613");
    lcdgotoxy(SURFACE_MENU_NAME_ROW, SURFACE_MENU_FIRST_COLUMN);
    lcdputstr("Expression Board");
    lcdgotoxy(SURFACE_MENU_TRACK_ROW, SURFACE_MENU_FIRST_COLUMN);
    lcdputstr("Now on Track 1");

    for (;;) {
        /* one call per elapsed millisecond; late ticks are caught up one per pass */
        if (ticks_done != tick_ms) {
            ticks_done++;
            every_ms();
        }

        /* Reaper's MCU feedback (LEDs are used, the rest is skipped). Parsed after
           every 1 ms task: every_ms() takes up to a few ms when the faders are
           read, and a burst from Reaper arrives at a byte every 320 us. */
        while ((c = serial_getchar()) >= 0) {
            midi_in_byte((uint8_t)c);
        }
    }
}
