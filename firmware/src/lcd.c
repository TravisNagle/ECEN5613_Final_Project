/**
* @file lcd.c
* @brief This file provides the implementation for the LCD code.
*
* This file defines the implementation for LCD manipulation, including functions for initializing the LCD,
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
* @cite DigiKey, "Create Custom Characters":
* https://www.digikey.com/en/maker/tutorials/2022/create-custom-characters-using-a-common-16x2-liquid-crystal-display
*
* Headers and comments formatted with AI assistance, all code is written by hand.
*/

#include "lcd.h"
#include "clock.h"

/* Basic lookup table for each block on the LCD */
static __code const unsigned char row_start[LCD_NUM_ROWS] = {
    LCD_DDRAM_ROW_0_ADDRESS,
    LCD_DDRAM_ROW_1_ADDRESS,
    LCD_DDRAM_ROW_2_ADDRESS,
    LCD_DDRAM_ROW_3_ADDRESS
};

static volatile __xdata __at (LCD_COMMAND_REGISTER_ADDRESS) unsigned char lcd_command_write;
static volatile __xdata __at (LCD_DATA_REGISTER_ADDRESS) unsigned char lcd_data_write;
static volatile __xdata __at (LCD_STATUS_REGISTER_ADDRESS) unsigned char lcd_status_read;
static unsigned char lcd_present;

void lcdinit(void)
{
    lcd_present = 1;
    delay_ms(LCD_POWER_ON_DELAY_MS);
    lcd_command_write = LCD_FUNCTION_SET_8_BIT_COMMAND;
    delay_ms(LCD_FIRST_FUNCTION_SET_DELAY_MS);
    lcd_command_write = LCD_FUNCTION_SET_8_BIT_COMMAND;
    delay_ms(LCD_SECOND_FUNCTION_SET_DELAY_MS);
    lcd_command_write = LCD_FUNCTION_SET_8_BIT_COMMAND;
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_FUNCTION_SET_8_BIT_2_LINE_COMMAND;
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_DISPLAY_OFF_COMMAND;
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_CLEAR_DISPLAY_COMMAND;
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_ENTRY_MODE_INCREMENT_COMMAND;
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_DISPLAY_ON_NO_CURSOR_COMMAND;
}

void lcdclear(void)
{
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_CLEAR_DISPLAY_COMMAND;
}

void lcdgotoxy(unsigned char row, unsigned char column)
{
    if (row >= LCD_NUM_ROWS || column >= LCD_NUM_COLS) {
        return;
    }

    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    unsigned char address = row_start[row];
    address += column;
    lcdgotoaddr(address);
}

void lcdputch(char cc)
{
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_data_write = (unsigned char)cc;
}

void lcdgotoaddr(unsigned char address)
{
    lcdbusywait();
    if (!lcd_present) {
        return;
    }
    lcd_command_write = LCD_SET_DDRAM_ADDRESS_COMMAND | address;
}

void lcdputstr(char *ss)
{
    while (*ss) {
        lcdputch(*ss++);
    }
}

void lcdbusywait(void)
{
    unsigned char status;
    uint16_t timeout;

    if (!lcd_present) {
        return;
    }
    for (timeout = 0; timeout < LCD_BUSY_TIMEOUT; timeout++) {
        status = lcd_status_read; 
        if (!(status & LCD_BUSY_FLAG_MASK)) {
            return;
        }
    }
    lcd_present = 0;
}
