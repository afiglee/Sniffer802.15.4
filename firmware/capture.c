#include "capture.h"
#include "mrf24j40.h"

static frame_t ring[RING_N];
static volatile uint8_t head;           /* written by ISR */
static volatile uint8_t tail;           /* written by main loop */
static volatile bool    enabled;
static volatile uint8_t cur_channel = MRF_CH_MIN;
volatile uint16_t capture_dropped;

#define NEXT(i) ((uint8_t)(((i) + 1) & (RING_N - 1)))

/* Mask the MRF interrupt while main-loop code talks to the radio. */
#define MRF_LOCK()   (INTCONbits.INT0IE = 0)
#define MRF_UNLOCK() (INTCONbits.INT0IE = 1)

static void rx_frame(void)
{
    uint8_t d;
    uint32_t ts = hw_micros_isr();

    /* Stop the radio from overwriting the FIFO while we read it. */
    mrf_wr_s(MRF_BBREG1, MRF_BBREG1_RXDECINV);

    uint8_t len = mrf_rd_l(MRF_RXFIFO);
    uint8_t h = head;

    if (!enabled || len == 0 || len > FRAME_MAX) {
        /* discard */
    } else if (NEXT(h) == tail) {
        capture_dropped++;
    } else {
        frame_t *f = &ring[h];
        uint16_t a = MRF_RXFIFO + 1;
        uint8_t *p = f->data;

        /* Inlined long-address reads: this is the hot path. */
        for (uint8_t i = 0; i < len; i++, a++) {
            MRF_CS = 0;
            MRF_XFER((uint8_t)(0x80 | (a >> 3)), d);
            MRF_XFER((uint8_t)(a << 5), d);
            MRF_XFER(0x00, *p);
            MRF_CS = 1;
            p++;
        }
        f->lqi     = mrf_rd_l(a);
        f->rssi    = mrf_rd_l(a + 1);
        f->len     = len;
        f->channel = cur_channel;
        f->ts_us   = ts;
        head = NEXT(h);
    }

    mrf_wr_s(MRF_BBREG1, 0x00);
}

void __interrupt() isr(void)
{
    if (INTCONbits.INT0IF) {
        INTCONbits.INT0IF = 0;
        /* Reading INTSTAT clears the MRF interrupt and releases its INT pin. */
        if (mrf_rd_s(MRF_INTSTAT) & MRF_INTSTAT_RXIF)
            rx_frame();
    }
    if (INTCONbits.TMR0IF) {
        INTCONbits.TMR0IF = 0;
        hw_t0_hi++;
    }
}

void capture_start(uint8_t channel)
{
    mrf_spi_init();
    cur_channel = channel;
    mrf_init(channel, false);

    INTCON2bits.INTEDG0 = 0;            /* falling edge */
    INTCONbits.INT0IF = 0;
    enabled = true;
    MRF_UNLOCK();
    INTCONbits.GIE = 1;

    /* If INT was already low before we enabled, clear it on the MRF side. */
    MRF_LOCK();
    (void)mrf_rd_s(MRF_INTSTAT);
    MRF_UNLOCK();
}

void capture_enable(bool on)
{
    enabled = on;
}

uint8_t capture_channel(void)
{
    return cur_channel;
}

void capture_set_channel(uint8_t channel)
{
    MRF_LOCK();
    mrf_set_channel(channel);
    cur_channel = channel;
    MRF_UNLOCK();
}

uint8_t capture_energy(uint8_t channel)
{
    MRF_LOCK();
    mrf_set_channel(channel);
    cur_channel = channel;
    uint8_t v = mrf_energy_detect();
    MRF_UNLOCK();
    return v;
}

frame_t *capture_peek(void)
{
    if (tail == head)
        return 0;
    return &ring[tail];
}

void capture_release(void)
{
    if (tail != head)
        tail = NEXT(tail);
}
