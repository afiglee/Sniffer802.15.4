#include "uart.h"

static uint8_t chk;

void uart_init(void)
{
    BAUDCON1 = 0x08;                    /* BRG16 = 1 */
    SPBRGH1  = 0;
    SPBRG1   = 15;                      /* 64 MHz / (4 * (15 + 1)) = 1 000 000 baud */
    TXSTA1   = 0x24;                    /* TXEN, BRGH */
    RCSTA1   = 0x90;                    /* SPEN, CREN */
}

static void put(uint8_t b)
{
    while (!PIR1bits.TX1IF)
        ;
    TXREG1 = b;
    chk = (uint8_t)(chk + b);
}

static void begin(uint8_t type, uint8_t plen)
{
    put(0xA5);
    put(0x5A);
    chk = 0;
    put(type);
    put(plen);
}

static void end(void)
{
    uint8_t c = chk;
    put(c);
}

void uart_send_frame(const frame_t *f)
{
    begin(PKT_FRAME, (uint8_t)(7 + f->len));
    put(f->channel);
    put(f->rssi);
    put(f->lqi);
    put((uint8_t)(f->ts_us));
    put((uint8_t)(f->ts_us >> 8));
    put((uint8_t)(f->ts_us >> 16));
    put((uint8_t)(f->ts_us >> 24));
    for (uint8_t i = 0; i < f->len; i++)
        put(f->data[i]);
    end();
}

void uart_send_status(uint8_t channel, bool paused, uint16_t dropped)
{
    begin(PKT_STATUS, 4);
    put(channel);
    put(paused ? 0x01 : 0x00);
    put((uint8_t)dropped);
    put((uint8_t)(dropped >> 8));
    end();
}

int16_t uart_getc(void)
{
    if (RCSTA1bits.OERR) {              /* overrun: restart receiver */
        RCSTA1bits.CREN = 0;
        RCSTA1bits.CREN = 1;
    }
    if (!PIR1bits.RC1IF)
        return -1;
    return RCREG1;
}
