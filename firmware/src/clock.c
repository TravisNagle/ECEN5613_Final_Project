/**
* @file clock.c
* @brief This file implements the 1 ms system tick and the millisecond delay.
*
* This file configures Timer 1, mode 1, as the 1 ms system tick and provides the polled Timer 0 delay. Timer 2 is the
* UART baud generator.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite ECEN 5613 Lab 4 clock.h and clock.c (same author): delay_ms() and the
* CLOCK_ constant names.
* @cite PDR design doc (docs/MIDI-Controller.pdf, M2): reload value 0xFC66.
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance. All code written by hand.
*/

#include "clock.h"

volatile __data uint8_t tick_ms;

void clock_init(void)
{
    /* Timer 1: mode 1 (16-bit), timer, no gate */
    TMOD = (TMOD & CLOCK_TIMER1_MODE_MASK) | CLOCK_TIMER1_MODE_16_BIT;
    TH1 = TIMER1_1MS_RELOAD >> CLOCK_TIMER_REGISTER_BYTE_BITS;
    TL1 = TIMER1_1MS_RELOAD & CLOCK_TIMER_REGISTER_LOW_BYTE_MASK;
    ET1 = CLOCK_ENABLED;
    TR1 = CLOCK_ENABLED;
}

void timer_isr(void) __interrupt(CLOCK_INTERRUPT_VECTOR_TIMER1)
{
    TH1 = TIMER1_1MS_RELOAD >> CLOCK_TIMER_REGISTER_BYTE_BITS;
    TL1 = TIMER1_1MS_RELOAD & CLOCK_TIMER_REGISTER_LOW_BYTE_MASK;
    tick_ms++;
}

void delay_ms(uint16_t milliseconds)
{
    uint16_t i;

    TR0 = CLOCK_DISABLED;
    TMOD = (TMOD & CLOCK_TIMER0_MODE_MASK) | CLOCK_TIMER0_MODE_16_BIT;

    for (i = 0; i < milliseconds; i++) {
        TH0 = (unsigned char)(TIMER0_1MS_RELOAD >> CLOCK_TIMER_REGISTER_BYTE_BITS);
        TL0 = (unsigned char)TIMER0_1MS_RELOAD;
        TF0 = CLOCK_DISABLED;
        TR0 = CLOCK_ENABLED;
        while (!TF0)
            ;
        TR0 = CLOCK_DISABLED;
    }
}
