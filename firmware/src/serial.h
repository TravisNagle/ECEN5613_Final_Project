/**
* @file serial.h
* @brief This header file provides an abstraction for the UART that carries MIDI.
*
* This file defines the interface for the hardware UART on Timer 2: the MIDI
* link to the KB2040. It is interrupt-driven, with a ring buffer each way. It
* also includes constants related to UART configuration and operation.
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

#ifndef SERIAL_H
#define SERIAL_H

#include "board.h"

/*
 * Timer 2 baud generator, X1 mode: baud = fosc / (32 * (65536 - RCAP2)).
 * 65536 - 11 gives 31,418 baud, +0.54 % from MIDI's 31,250 (MIDI allows about 1 %).
 * OPEN #4 (Hardware_Map section 9): 31,250-baud MIDI is the listed default;
 * 115,200-baud packets would use 65536 - 3 (0xFFFD) and a different bridge.
 */
#define UART_TIMER2_RELOAD (65536u - 11u)      /* 0xFFF5 */

/* RCLK = TCLK = 1; EXEN2 = 0 (P1.1 stays the LED); TR2 = 0 */
#define UART_TIMER2_BAUD_GENERATOR_CONFIG 0x30U
/* mode 1, REN = 1 */
#define UART_SERIAL_MODE_1_RECEIVE_ENABLE 0x50U
#define UART_TIMER_REGISTER_LOW_BYTE_MASK 0xFFU
#define UART_TIMER_REGISTER_BYTE_BITS 8U
#define UART_INTERRUPT_VECTOR SI0_VECTOR
#define UART_ENABLED 1U
#define UART_DISABLED 0U
#define UART_FLAG_CLEARED 0U

/* Powers of two up to 256: the one-byte indexes wrap with a mask. */
#define UART_TX_BUFFER_SIZE 64
#define UART_RX_BUFFER_SIZE 256
#define UART_TX_BUFFER_MASK (UART_TX_BUFFER_SIZE - 1)
#define UART_RX_BUFFER_MASK (UART_RX_BUFFER_SIZE - 1)

/*
 * Queued where received bytes were lost because the buffer was full. 0xF5 is an
 * undefined MIDI system-common status: midi_in.c ignores data bytes after it
 * until the next real status byte. Without it, a lost status byte would make
 * the bytes after it read as the previous message type (for example, the
 * "00 00" at the start of a lost-F0 SysEx would read as "track 1 disarmed").
 */
#define UART_RX_GAP     0xF5

/* Returned by serial_getchar() when no byte is waiting. */
#define UART_RX_EMPTY (-1)

/**
 * @brief Initializes the UART for MIDI and enables its interrupt.
 *
 * @return void.
 */
void serial_init(void);

/**
 * @brief Queues one byte for transmission.
 *
 * Waits while the TX buffer is full; never call with EA = 0.
 *
 * @param c Byte to send.
 * @return void.
 */
void serial_putchar(uint8_t c);

/**
 * @brief Returns the next received byte.
 *
 * @return The next received byte, or UART_RX_EMPTY when none is waiting.
 */
int16_t serial_getchar(void);

/**
 * @brief Reports whether a received byte has been lost since reset.
 *
 * @return 1 once any received byte has been lost (buffer full), otherwise 0.
 */
uint8_t serial_rx_lost(void);

/**
 * @brief Handles the UART interrupt and moves bytes between SBUF and the ring
 * buffers.
 *
 * The prototype must be visible in main.c so SDCC places the vector.
 *
 * @return void.
 */
void serial_isr(void) __interrupt(UART_INTERRUPT_VECTOR);

#endif
