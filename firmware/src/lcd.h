/**
* @file lcd.h
* @brief This header file provides an abstraction for the LCD.
* 
* This file defines the interface for LCD manipulation, including functions for initializing the LCD,
* clearing the display, setting the cursor position, writing characters and strings, and polling the busy flag.
*
* @author Travis Nagle
* @date December 7 2026
* @version 1.0
* @tools SDCC 4.6.0, BatchISP/FLIP, LogicPort, R&S RTB2004.
*
* @cite Hitachi HD44780U datasheet, Figure 25 initialization sequence,
* instruction set, and bus timing; course-site copy.
* @cite PJRC, 8051 memory-mapped LCD example (SDCC):
* https://www.pjrc.com/tech/8051/board5/lcd_example.html
* @cite hd44780_for_sdcc_51 library:
* https://github.com/apachiww/hd44780_for_sdcc_51
* @cite avr-libc HD44780 example driver:
* https://ftp5.gwdg.de/pub/gnu/www/savannah-checkouts/non-gnu/avr-libc/examples/stdiodemo/hd44780.c
* @cite Applied EE, "HD44780 & Compatible Controllers":
* https://applied-ee.github.io/embedded/docs/screens-displays/character-lcds/hd44780-and-compatible/
* @cite LCD Custom Character Generator:
* https://esp32.implrust.com/lcd/lcd-custom-char-generator.html
*
* Headers and comments formatted with AI assistance, all code is written by hand.
*/

#ifndef LCD_H
#define LCD_H

#include <stdint.h>

#define LCD_NUM_ROWS 4U
#define LCD_NUM_COLS 16U

#define LCD_COMMAND_REGISTER_ADDRESS 0xF400U
#define LCD_DATA_REGISTER_ADDRESS 0xF401U
#define LCD_STATUS_REGISTER_ADDRESS 0xF402U

#define LCD_DDRAM_ROW_0_ADDRESS 0x00U
#define LCD_DDRAM_ROW_1_ADDRESS 0x40U
#define LCD_DDRAM_ROW_2_ADDRESS 0x10U
#define LCD_DDRAM_ROW_3_ADDRESS 0x50U
#define LCD_BUSY_FLAG_MASK 0x80U
#define LCD_SET_DDRAM_ADDRESS_COMMAND 0x80U

#define LCD_FUNCTION_SET_8_BIT_COMMAND 0x30U
#define LCD_FUNCTION_SET_8_BIT_2_LINE_COMMAND 0x38U
#define LCD_DISPLAY_OFF_COMMAND 0x08U
#define LCD_CLEAR_DISPLAY_COMMAND 0x01U
#define LCD_ENTRY_MODE_INCREMENT_COMMAND 0x06U
#define LCD_DISPLAY_ON_NO_CURSOR_COMMAND 0x0CU

#define LCD_POWER_ON_DELAY_MS 40U
#define LCD_FIRST_FUNCTION_SET_DELAY_MS 5U
#define LCD_SECOND_FUNCTION_SET_DELAY_MS 1U

#define LCD_BUSY_TIMEOUT 2000U

/**
 * @brief Initializes the LCD controller and display.
 *
 * @return void.
 */
void lcdinit(void);

/**
 * @brief Clears the LCD display.
 *
 * @return None.
 */
void lcdclear(void);

/**
 * @brief Positions the cursor at the requested display row and column.
 *
 * The top-left display position is row 0, column 0. Coordinates outside the
 * display dimensions are ignored.
 *
 * @param row Zero-based LCD row.
 * @param column Zero-based LCD column.
 * @return None.
 */
void lcdgotoxy(unsigned char row, unsigned char column);

/**
 * @brief Writes one character at the current LCD cursor position.
 *
 * @param cc Character to write.
 * @return None.
 */
void lcdputch(char cc);

/**
 * @brief Sets the LCD cursor to a DDRAM address.
 *
 * @param address LCD DDRAM address.
 * @return None.
 */
void lcdgotoaddr(unsigned char address);

/**
 * @brief Writes a null-terminated string starting at the current cursor.
 *
 * @param ss String to write.
 * @return None.
 */
void lcdputstr(char *ss);

/**
 * @brief Waits until the LCD controller is ready for another operation.
 *
 * @return None.
 */
void lcdbusywait(void);

#endif
