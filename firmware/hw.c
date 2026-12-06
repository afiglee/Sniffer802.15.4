#include "hw.h"

#pragma config FOSC = INTIO67, PLLCFG = OFF, PRICLKEN = ON, FCMEN = OFF, IESO = OFF
#pragma config PWRTEN = ON, BOREN = SBORDIS, BORV = 190
//#pragma config PWRTEN = ON, BOREN = SBORDIS, BORV = 285
#pragma config WDTEN = OFF
#pragma config PBADEN = OFF, MCLRE = EXTMCLR
#pragma config STVREN = ON, LVP = OFF, XINST = OFF

volatile uint16_t hw_t0_hi;

void hw_init(void)
{
    ANSELA = 0;
    LATA  = 0x00;
    TRISA = 0x00;                       /* LCD, LED, all outputs */
    LED = 1;
    /* 16 MHz HFINTOSC, then enable the 4x PLL -> 64 MHz */
    OSCCON = 0x70;                      /* IRCF = 111, SCS = 00 */
    OSCTUNEbits.PLLEN = 1;
    while (!OSCCON2bits.PLLRDY)
        ;

//    ANSELA = 0;
    ANSELB = 0;
    ANSELC = 0;
    LED = 0;
//    LATA  = 0x00;
//    TRISA = 0x00;                       /* LCD, LED, all outputs */

    LATB  = 0x00;
    TRISB = 0xDF;                       /* RB5 output, rest inputs */
    WPUB  = BTN_MASK;                   /* pull-ups on buttons */
    INTCON2bits.RBPU = 0;

    LATC  = 0x04;                       /* CS high, RESET low, WAKE low */
    TRISC = 0x90;                       /* RC4 (SDI1) and RC7 (RX1) inputs */

    /* Timer0: 16-bit, Fosc/4 = 16 MHz, prescaler 1:16 -> 1 us tick */
    T0CON = 0x83;
    INTCONbits.TMR0IF = 0;
    INTCONbits.TMR0IE = 1;
}

uint32_t hw_micros_isr(void)
{
    uint8_t lo = TMR0L;                 /* reading TMR0L latches TMR0H */
    uint8_t hi8 = TMR0H;
    uint16_t hi = hw_t0_hi;
    /* Overflow pending but not yet serviced: count it. */
    if (INTCONbits.TMR0IF && hi8 < 0x80)
        hi++;
    return ((uint32_t)hi << 16) | ((uint16_t)hi8 << 8) | lo;
}

uint32_t hw_micros(void)
{
    uint8_t gie = INTCONbits.GIE;
    INTCONbits.GIE = 0;
    uint32_t t = hw_micros_isr();
    INTCONbits.GIE = gie;
    return t;
}

uint8_t ee_read(uint16_t addr)
{
    EEADRH = (uint8_t)(addr >> 8);
    EEADR  = (uint8_t)addr;
    EECON1bits.EEPGD = 0;
    EECON1bits.CFGS = 0;
    EECON1bits.RD = 1;
    return EEDATA;
}

void ee_write(uint16_t addr, uint8_t val)
{
    if (ee_read(addr) == val)
        return;
    EEADRH = (uint8_t)(addr >> 8);
    EEADR  = (uint8_t)addr;
    EEDATA = val;
    EECON1bits.EEPGD = 0;
    EECON1bits.CFGS = 0;
    EECON1bits.WREN = 1;

    uint8_t gie = INTCONbits.GIE;
    INTCONbits.GIE = 0;                 /* required unlock sequence */
    EECON2 = 0x55;
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    INTCONbits.GIE = gie;               /* don't block capture during the ~4 ms write */

    while (EECON1bits.WR)
        ;
    EECON1bits.WREN = 0;
}
