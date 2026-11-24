/*
 * File        : uart.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 2, 2026-11-23: UART_RX_GAP, uart_rx_lost(). 1, 2026-11-02
 * Project     : ECEN 5613 final project, 8051 firmware (MVP)
 * Description : Hardware UART on Timer 2: the MIDI link to the KB2040.
 *               Interrupt-driven, with a ring buffer each way.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef UART_H
#define UART_H

#include "board.h"

/*
 * Queued where received bytes were lost because the buffer was full. 0xF5 is an
 * undefined MIDI system-common status: midi_in.c ignores data bytes after it
 * until the next real status byte. Without it, a lost status byte would make
 * the bytes after it read as the previous message type (for example, the
 * "00 00" at the start of a lost-F0 SysEx would read as "track 1 disarmed").
 */
#define UART_RX_GAP     0xF5

void uart_init(void);

/* Queue one byte. Waits while the TX buffer is full; never call with EA = 0. */
void uart_putc(uint8_t c);

/* Next received byte, or -1 when none is waiting. */
int16_t uart_getc(void);

/* 1 once any received byte has been lost (buffer full) since reset. */
uint8_t uart_rx_lost(void);

/* The prototype must be visible in main.c so SDCC places the vector. */
void uart_isr(void) __interrupt(SI0_VECTOR);

#endif /* UART_H */
