/*
 * lcd.h - HD44780 16x2 LCD, 4-bit, write-only (R/W tied to GND).
 *
 * The LCD runs at 5 V; the HD44780 accepts the PIC's 3.3 V outputs as
 * logic high (VIH ~2.2 V), and because R/W is grounded it never drives
 * 5 V back into the PIC.
 */
#ifndef LCD_H
#define LCD_H

#include "hw.h"

#define LCD_COLS 16

void lcd_init(void);
void lcd_clear(void);
/* Write exactly 16 bytes to a row. Bytes 0..7 show custom characters. */
void lcd_row(uint8_t row, const char *buf16);
/* Load a 5x8 custom character into CGRAM slot 0..7. */
void lcd_custom_char(uint8_t slot, const uint8_t rows[8]);

#endif
