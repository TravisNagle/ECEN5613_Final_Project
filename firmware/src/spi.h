/**
* @file spi.h
* @brief This header file provides an abstraction for SPI communication with the ADC.
*
* This file defines the interface for the MCP3008 10-bit ADC (U11) on
* bit-banged SPI. Channels: CH0 fader 1, CH1 fader 2, CH3 pedal
* (Hardware_Map A.9).
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite ECEN 5613 Lab 4 spi.h (same author): spi_init(), mcp_read() and the
* ADC_ and CS_ constant names.
* @cite Microchip MCP3008 datasheet (DS21295, section 6): read sequence.
* https://ww1.microchip.com/downloads/en/DeviceDoc/21295d.pdf
* @cite PDR design doc (docs/MIDI-Controller.pdf, M3): read sequence.
* @cite Adafruit, "Raspberry Pi Analog to Digital Converters", MCP3008 page:
* https://learn.adafruit.com/raspberry-pi-analog-to-digital-converters/mcp3008
* @cite Atmel 8051 Microcontrollers Hardware Manual (doc4316), section 2.5: a
* port pin used as an input needs a 1 in its latch:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4316.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef SPI_H
#define SPI_H

#include "board.h"

/* ADC channels */
#define ADC_CH_FADER1   0
#define ADC_CH_FADER2   1
#define ADC_CH_PEDAL    3

/* ADC command defines: 5 bits here (start bit, SGL = 1, D2-D0) */
#define ADC_START 0x10U
#define ADC_SGL 0x08U
#define ADC_CHANNEL_MASK 0x07U
#define COMMAND_BYTE (ADC_START | ADC_SGL)
#define ADC_COMMAND_MSB_MASK 0x10U
#define ADC_COMMAND_BIT_COUNT 5U

/* The null bit and B9..B0 */
#define ADC_RESULT_BIT_COUNT 11U
/* Keeps the low 10 bits of the result */
#define ADC_MASK 0x03FFU

#define SPI_BIT_SHIFT_WIDTH 1U
#define SPI_LINE_HIGH 1U
#define SPI_LINE_LOW 0U
#define CS_HIGH 1U
#define CS_LOW 0U

/**
 * @brief Sets the bit-banged SPI pins to idle and defaults the ADC chip select
 * to high (off).
 *
 * @return None.
 */
void spi_init(void);

/**
 * @brief Reads one 10-bit sample from the MCP ADC.
 *
 * Single-ended conversion. The ADC chip select is asserted for the command and
 * data transfer, then released before the sample is returned.
 *
 * @param channel ADC channel, 0-7.
 * @return ADC conversion data, 0-1023 (VREF_F = full scale).
 */
uint16_t mcp_read(uint8_t channel);

#endif
