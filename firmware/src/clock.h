/**
* @file clock.h
* @brief This header file provides the 1 ms system tick and a millisecond delay.
*
* This file defines the interface for the 1 ms system tick on Timer 1 and the
* polled Timer 0 delay. The ISR only counts; the main loop runs the
* per-millisecond work.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite ECEN 5613 Lab 4 clock.h and clock.c (same author): delay_ms() and the
* CLOCK_ constant names.
* @cite PDR design doc (docs/MIDI-Controller.pdf, M2): reload value 0xFC66.
* @cite Atmel 8051 Microcontrollers Hardware Manual (doc4316): Timer 1 mode 1
* (section 2.11.2), TMOD (Table 2-4) and the interrupt vector table:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4316.pdf
* @cite SDCC 4.6.0 manual, section 3.8 (Interrupt Service Routines):
* https://sdcc.sourceforge.net/doc/sdccman.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef CLOCK_H
#define CLOCK_H

#include "board.h"

/*
 * Timer 1 counts at fosc / 12 = 921.6 kHz; 922 counts = 1.0004 ms. Reloading
 * in the ISR loses the few counts of interrupt latency, so the tick runs about
 * 1-2 % slow: fine for debounce and pacing, not for timekeeping.
 */
#define TIMER1_1MS_RELOAD (65536u - 922u)     /* 0xFC66 */

/* 922 Timer 0 ticks is about 1 ms at 11.0592 MHz in normal mode. */
#define TIMER0_1MS_RELOAD 0xFC66

#define CLOCK_TIMER1_MODE_MASK 0x0FU
#define CLOCK_TIMER1_MODE_16_BIT 0x10U
#define CLOCK_TIMER0_MODE_MASK 0xF0U
#define CLOCK_TIMER0_MODE_16_BIT 0x01U
#define CLOCK_TIMER_REGISTER_LOW_BYTE_MASK 0xFFU
#define CLOCK_TIMER_REGISTER_BYTE_BITS 8U
#define CLOCK_INTERRUPT_VECTOR_TIMER1 TF1_VECTOR
#define CLOCK_ENABLED 1U
#define CLOCK_DISABLED 0U

/**
 * @brief Free-running millisecond count.
 *
 * 8 bits so the main loop reads it in one instruction.
 */
extern volatile __data uint8_t tick_ms;

/**
 * @brief Configures and starts the Timer 1 tick interrupt.
 *
 * @return void.
 */
void clock_init(void);

/**
 * @brief Handles a Timer 1 overflow interrupt and counts one millisecond.
 *
 * The prototype must be visible in main.c so SDCC places the vector.
 *
 * @return void.
 */
void timer_isr(void) __interrupt(CLOCK_INTERRUPT_VECTOR_TIMER1);

/**
 * @brief Delays execution for the requested number of milliseconds.
 *
 * @param milliseconds Delay duration in milliseconds.
 * @return void.
 */
void delay_ms(uint16_t milliseconds);

#endif
