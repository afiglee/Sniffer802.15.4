#include "lcd.h"
#include "hw.h"

static void nibble(uint8_t n)
{
    LATA = (uint8_t)((LATA & 0xF0) | (n & 0x0F));
    LCD_E = 1;
    __delay_us(1);
    LCD_E = 0;
    __delay_us(1);
}

static void write(uint8_t rs, uint8_t b)
{
    LCD_RS = rs;
    nibble(b >> 4);
    nibble(b);
    __delay_us(45);                     /* most instructions: 37 us */
}

static void cmd(uint8_t c)
{
    write(0, c);
    if (c <= 0x03)                      /* clear / home are slow */
        __delay_ms(2);
}

void lcd_init(void)
{
    LCD_E = 0;
    LCD_RS = 0;
    LED = 1;
    __delay_ms(250);
    __delay_ms(250);                     /* power-up at 5 V */
    
    /* Reset into 4-bit mode (HD44780 datasheet, figure 24). */
    nibble(0x3); __delay_ms(5);
    nibble(0x3); __delay_us(200);
    nibble(0x3); __delay_us(200);
    nibble(0x2); __delay_us(200);

    cmd(0x28);                          /* 4-bit, 2 lines, 5x8 */
    cmd(0x08);                          /* display off */
    cmd(0x01);                          /* clear */
    cmd(0x06);                          /* entry mode: increment */
    cmd(0x0C);                          /* display on, no cursor */
    LED = 0;
}

void lcd_clear(void)
{
    cmd(0x01);
}

void lcd_row(uint8_t row, const char *buf16)
{
    cmd((uint8_t)(0x80 | (row ? 0x40 : 0x00)));
    for (uint8_t i = 0; i < LCD_COLS; i++)
        write(1, (uint8_t)buf16[i]);
}

void lcd_custom_char(uint8_t slot, const uint8_t rows[8])
{
    cmd((uint8_t)(0x40 | ((slot & 7) << 3)));
    for (uint8_t i = 0; i < 8; i++)
        write(1, rows[i]);
    cmd(0x80);                          /* back to DDRAM */
}
