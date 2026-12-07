/**
* @file board.h
* @brief This header file provides the board definitions for the class dev
* board.
*
* Board definitions for the class dev board (AT89C51RC2, 11.0592 MHz, X1 mode):
* the SFR header, the port-pin names from Hardware_Map Rev 13.9 section 3.2, and
* the memory-mapped I/O decoded by U7 (final.pld, section 3.3).
*
* @author Travis Nagle
* @date December 7 2026
* @version 3.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite SDCC at89c51ed2.h: SFR and bit names (the RC2's registers are a subset
* of the ED2's).
* @cite SDCC 4.6.0 manual: __sfr and __sbit declarations:
* https://sdcc.sourceforge.net/doc/sdccman.pdf
*
* Drafted with AI assistance (Anthropic Claude). Headers and comments formatted
* with AI assistance.
*/

#ifndef BOARD_H
#define BOARD_H

#include <at89c51ed2.h>
#include <stdint.h>

#define FOSC_HZ     11059200UL

/*
 * Re-mapping library pin nums for ease of understanding
*/
#define LED_N       P1_1    /* status LED (class board Q1/D8), lit when 0 */
#define ADC_CS_N    P1_2    /* MCP3008 /CS, U11.10 */
#define PWM0        P1_3    /* CEX0 -> U9 -> TB6612 PWMA (fader 1 motor) */
#define PWM1        P1_4    /* CEX1 -> U9 -> TB6612 PWMB (fader 2 motor) */
#define TOUCH2      P1_5    /* A5 OUT, fader 2 touch sensor, 1 = touched (input) */
#define ADC_SCK     P1_6    /* MCP3008 CLK, U11.13 */
#define ADC_MOSI    P1_7    /* MCP3008 DIN, U11.11 */
#define ADC_MISO    P3_3    /* MCP3008 DOUT, U11.12 (input) */
/* P3.2 (BUS_INT_N) is not read: class board SW4 shares it with the button board's
   PCF8574A /INT, which stays low after a button-board press until the chip is read. */

/* Memory-mapped I/O (U7 final.pld, Hardware_Map 3.3) */
#define ADDR_MOTOR_LATCH    0xF000U     /* U14 '273, write only */
#define ADDR_BUTTONS        0xF800U     /* U16 '244, read only */

/* U16 bits at 0xF800 (Hardware_Map 3.7). Buttons read 0 when pressed;
   TOUCH1 (A4 OUT, fader 1 touch sensor) reads 1 when touched. */
#define BTN_CENTER  0x01U
#define BTN_UP      0x02U
#define BTN_DOWN    0x04U
#define BTN_LEFT    0x08U
#define BTN_RIGHT   0x10U
#define BTN_F1      0x20U
#define BTN_F2      0x40U
#define BTN_MASK    0x7FU
#define TOUCH1_BIT  0x80U

#endif /* BOARD_H */
