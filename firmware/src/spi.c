/**
* @file spi.c
* @brief This file implements SPI communication with the ADC.
*
* Bit-banged SPI (mode 0,0) read of the MCP3008. Pins are in board.h.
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
* @cite Adafruit, "Raspberry Pi Analog to Digital Converters", MCP3008 page:
* https://learn.adafruit.com/raspberry-pi-analog-to-digital-converters/mcp3008
* @cite Atmel 8051 Microcontrollers Hardware Manual (doc4316), section 2.5: a
* port pin used as an input needs a 1 in its latch:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4316.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "spi.h"

void spi_init(void)
{
    ADC_CS_N = CS_HIGH;
    ADC_SCK = SPI_LINE_LOW;
    ADC_MOSI = SPI_LINE_LOW;
    ADC_MISO = SPI_LINE_HIGH;           /* input: latch must be 1 */
}

uint16_t mcp_read(uint8_t channel)
{
    /* locals in internal RAM: the large model would put them in XRAM, which is slower */
    __data uint8_t cmd = COMMAND_BYTE | (channel & ADC_CHANNEL_MASK);
    __data uint16_t result = 0;
    __data uint8_t i;

    ADC_CS_N = CS_LOW;

    /* clocks 1-5: the MCP3008 latches DIN on each rising edge */
    for (i = 0; i < ADC_COMMAND_BIT_COUNT; i++) {
        ADC_MOSI = (cmd & ADC_COMMAND_MSB_MASK) ? SPI_LINE_HIGH : SPI_LINE_LOW;
        cmd <<= SPI_BIT_SHIFT_WIDTH;
        ADC_SCK = SPI_LINE_HIGH;
        ADC_SCK = SPI_LINE_LOW;
    }

    /*
     * Clock 6 ends the sample; DOUT then shows the null bit after its falling
     * edge, and B9..B0 after the falling edges of clocks 7-16. Read 11 bits
     * after each falling edge and keep the low 10.
     */
    for (i = 0; i < ADC_RESULT_BIT_COUNT; i++) {
        ADC_SCK = SPI_LINE_HIGH;
        ADC_SCK = SPI_LINE_LOW;
        result = (result << SPI_BIT_SHIFT_WIDTH) | ADC_MISO;
    }

    ADC_CS_N = CS_HIGH;
    return result & ADC_MASK;
}
