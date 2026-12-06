/*
 * hw.h - board definitions for the PIC18F26K22 + MRF24J40MA sniffer.
 *
 * Clock: HFINTOSC 16 MHz x4 PLL = 64 MHz (16 MIPS). Supply 3.3 V.
 *
 * Pin map
 *   RA0..RA3  LCD D4..D7      (LCD powered at 5 V, R/W tied to GND)
 *   RA4       LCD RS
 *   RA5       LCD E
 *   RA6       (free)
 *   RA7       activity LED (to GND through resistor)
 *   RB0/INT0  MRF24J40 INT
 *   RB1       button CH-    (to GND, internal pull-up)
 *   RB2       button CH+
 *   RB3       button MODE
 *   RB4       button PAUSE
 *   RB5       LCD backlight enable (NPN/N-MOSFET gate)
 *   RB6/RB7   ICSP PGC/PGD
 *   RC0       MRF24J40 WAKE (held low)
 *   RC1       MRF24J40 RESET
 *   RC2       MRF24J40 CS
 *   RC3       SCK1 -> MRF SCK
 *   RC4       SDI1 <- MRF SDO
 *   RC5       SDO1 -> MRF SDI
 *   RC6       TX1  -> USB-UART RX
 *   RC7       RX1  <- USB-UART TX
 */
#ifndef HW_H
#define HW_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#define _XTAL_FREQ 64000000UL

/* MRF24J40 control lines */
#define MRF_CS      LATCbits.LATC2
#define MRF_RESET   LATCbits.LATC1
#define MRF_WAKE    LATCbits.LATC0

/* LCD control lines (data on RA0..RA3) */
#define LCD_RS      LATAbits.LATA4
#define LCD_E       LATAbits.LATA5

#define LED         LATAbits.LATA7
#define BACKLIGHT   LATBbits.LATB5

/* Buttons, active low */
#define BTN_MASK    0x1E            /* RB1..RB4 */
#define BTN_CH_DN   0x02
#define BTN_CH_UP   0x04
#define BTN_MODE    0x08
#define BTN_PAUSE   0x10

void     hw_init(void);

/* Free-running 1 us timebase (Timer0 + software high word). */
extern volatile uint16_t hw_t0_hi;
uint32_t hw_micros_isr(void);       /* call with interrupts disabled / from ISR */
uint32_t hw_micros(void);

uint8_t  ee_read(uint16_t addr);
void     ee_write(uint16_t addr, uint8_t val);

#endif
