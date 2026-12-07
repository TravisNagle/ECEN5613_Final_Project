/**
* @file serial.c
* @brief This file implements the interrupt-driven UART that carries MIDI.
*
* UART mode 1 (8-N-1) clocked by Timer 2 as the baud generator. The ISR moves
* bytes between SBUF and two ring buffers; the main loop does all parsing.
* Receive sizing: Reaper answers a rec-arm press with about 450 bytes and the
* MCU hello with about 800, which arrive back to back at 3,125 bytes/s. 
* The buffer has to hold what the main loop has not
* parsed yet.
*
* @author Travis Nagle
* @date December 7 2026
* @version 3.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite ECEN 5613 Lab 4 serial.h (same author): serial_init() and the UART_
* constant names.
* @cite PDR design doc (docs/MIDI-Controller.pdf, M1): Timer 2 baud formula and
* reload 0xFFF5.
* @cite AT89C51RB2/RC2 errata (doc4181, item 2): TH2/TL2 preload.
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4181.pdf
* @cite Atmel 8051 Microcontrollers Hardware Manual (doc4316): Timer 2 as a baud
* rate generator (section 2.13.5), SCON, and the shared RI/TI interrupt vector:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4316.pdf
* @cite Atmel AT89C51RB2/RC2 datasheet (doc4180): T2CON (Table 20), baud rate
* source selection (Table 32) and SCON (Table 33):
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4180.pdf
* @cite SparkFun, "Serial Communication" tutorial:
* https://learn.sparkfun.com/tutorials/serial-communication
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "serial.h"

static __xdata uint8_t tx_buf[UART_TX_BUFFER_SIZE];
static __xdata uint8_t rx_buf[UART_RX_BUFFER_SIZE];

/* head is written by the producer, tail by the consumer; each is a single byte */
static volatile __data uint8_t tx_head, tx_tail;
static volatile __data uint8_t rx_head, rx_tail;
static volatile __data uint8_t tx_busy;     /* 1 while the ISR is draining tx_buf */
static volatile __data uint8_t rx_lost;     /* 1 once a received byte was dropped */

void serial_init(void)
{
    tx_head = tx_tail = 0;
    rx_head = rx_tail = 0;
    tx_busy = 0;
    rx_lost = 0;

    SCON = UART_SERIAL_MODE_1_RECEIVE_ENABLE;
    T2CON = UART_TIMER2_BAUD_GENERATOR_CONFIG;
    RCAP2H = UART_TIMER2_RELOAD >> UART_TIMER_REGISTER_BYTE_BITS;
    RCAP2L = UART_TIMER2_RELOAD & UART_TIMER_REGISTER_LOW_BYTE_MASK;
    /* errata item 2: without this preload the UART is dead for about 10,000 cycles */
    TH2 = UART_TIMER2_RELOAD >> UART_TIMER_REGISTER_BYTE_BITS;
    TL2 = UART_TIMER2_RELOAD & UART_TIMER_REGISTER_LOW_BYTE_MASK;
    TR2 = UART_ENABLED;
    ES = UART_ENABLED;
}

void serial_putchar(uint8_t c)
{
    uint8_t next = (tx_head + 1) & UART_TX_BUFFER_MASK;

    while (next == tx_tail) {
        /* full: the ISR frees a slot every 320 us */
    }
    tx_buf[tx_head] = c;

    ES = UART_DISABLED;
    tx_head = next;
    if (!tx_busy) {
        tx_busy = 1;
        TI = UART_ENABLED;              /* start the ISR's send chain */
    }
    ES = UART_ENABLED;
}

int16_t serial_getchar(void)
{
    uint8_t c;

    if (rx_tail == rx_head) {
        return UART_RX_EMPTY;
    }
    c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) & UART_RX_BUFFER_MASK;
    return c;
}

uint8_t serial_rx_lost(void)
{
    return rx_lost;
}

void serial_isr(void) __interrupt(UART_INTERRUPT_VECTOR)
{
    uint8_t next;

    if (RI) {
        RI = UART_FLAG_CLEARED;
        next = (rx_head + 1) & UART_RX_BUFFER_MASK;
        if (next == rx_tail) {
            rx_lost = 1;                /* full: dropped; a gap mark is already queued */
        } else {
            if ((uint8_t)((next + 1) & UART_RX_BUFFER_MASK) == rx_tail) {
                /* Last free slot: queue the gap mark instead of this byte, so the
                   parser resynchronises at the next status byte after the gap. */
                rx_buf[rx_head] = UART_RX_GAP;
                rx_lost = 1;
            } else {
                rx_buf[rx_head] = SBUF;
            }
            rx_head = next;
        }
    }
    if (TI) {
        TI = UART_FLAG_CLEARED;
        if (tx_tail != tx_head) {
            SBUF = tx_buf[tx_tail];
            tx_tail = (tx_tail + 1) & UART_TX_BUFFER_MASK;
        } else {
            tx_busy = 0;
        }
    }
}
