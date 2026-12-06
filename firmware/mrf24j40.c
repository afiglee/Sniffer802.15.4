#include "mrf24j40.h"

void mrf_spi_init(void)
{
    /* SPI mode 0,0: CKP = 0, CKE = 1, sample in middle. */
    SSP1STAT = 0x40;
    SSP1ADD  = 1;                       /* Fosc / (4 * (1 + 1)) = 8 MHz (MRF max 10 MHz) */
    SSP1CON1 = 0x2A;                    /* SSPEN, SSPM = 1010 (baud from SSP1ADD) */
}

uint8_t mrf_rd_s(uint8_t addr)
{
    uint8_t v;
    MRF_CS = 0;
    MRF_XFER((uint8_t)((addr << 1) & 0x7E), v);
    MRF_XFER(0x00, v);
    MRF_CS = 1;
    return v;
}

void mrf_wr_s(uint8_t addr, uint8_t val)
{
    uint8_t d;
    MRF_CS = 0;
    MRF_XFER((uint8_t)(((addr << 1) & 0x7E) | 0x01), d);
    MRF_XFER(val, d);
    MRF_CS = 1;
}

uint8_t mrf_rd_l(uint16_t addr)
{
    uint8_t v;
    MRF_CS = 0;
    MRF_XFER((uint8_t)(0x80 | (addr >> 3)), v);
    MRF_XFER((uint8_t)(addr << 5), v);
    MRF_XFER(0x00, v);
    MRF_CS = 1;
    return v;
}

void mrf_wr_l(uint16_t addr, uint8_t val)
{
    uint8_t d;
    MRF_CS = 0;
    MRF_XFER((uint8_t)(0x80 | (addr >> 3)), d);
    MRF_XFER((uint8_t)((addr << 5) | 0x10), d);
    MRF_XFER(val, d);
    MRF_CS = 1;
}

void mrf_set_channel(uint8_t channel)
{
    if (channel < MRF_CH_MIN) channel = MRF_CH_MIN;
    if (channel > MRF_CH_MAX) channel = MRF_CH_MAX;
    mrf_wr_l(MRF_RFCON0, (uint8_t)(((channel - MRF_CH_MIN) << 4) | 0x03));
    /* Reset the RF state machine so the new channel takes effect. */
    mrf_wr_s(MRF_RFCTL, 0x04);
    mrf_wr_s(MRF_RFCTL, 0x00);
    __delay_us(200);
}

void mrf_init(uint8_t channel, bool accept_bad_crc)
{
    MRF_CS = 1;
    MRF_WAKE = 0;
    MRF_RESET = 0;
    __delay_ms(5);
    MRF_RESET = 1;
    __delay_ms(5);

    /* Software reset of power management, baseband and MAC. */
    mrf_wr_s(MRF_SOFTRST, 0x07);
    for (uint8_t i = 0; i < 100 && (mrf_rd_s(MRF_SOFTRST) & 0x07); i++)
        __delay_us(10);

    /* Initialisation sequence from the datasheet (section 3.2). */
    mrf_wr_s(MRF_PACON2, 0x98);         /* FIFOEN, TXONTS = 6 */
    mrf_wr_s(MRF_TXSTBL, 0x95);
    mrf_wr_l(MRF_RFCON0, 0x03);
    mrf_wr_l(MRF_RFCON1, 0x01);
    mrf_wr_l(MRF_RFCON2, 0x80);         /* PLL enable */
    mrf_wr_l(MRF_RFCON6, 0x90);
    mrf_wr_l(MRF_RFCON7, 0x80);
    mrf_wr_l(MRF_RFCON8, 0x10);
    mrf_wr_l(MRF_SLPCON1, 0x21);
    mrf_wr_s(MRF_BBREG2, 0x80);         /* CCA mode 1 (ED) */
    mrf_wr_s(MRF_CCAEDTH, 0x60);
    mrf_wr_s(MRF_BBREG6, MRF_BBREG6_RSSIMODE2);   /* append RSSI to RX FIFO */

    /* INT pin: falling edge (SLPCON0.INTEDGE = 0, default). Enable RX only. */
    mrf_wr_l(MRF_SLPCON0, 0x00);
    mrf_wr_s(MRF_INTCON, (uint8_t)~MRF_INTSTAT_RXIF);

    /* Promiscuous, never send ACKs: the sniffer must stay passive. */
    mrf_wr_s(MRF_RXMCR, MRF_RXMCR_PROMI | MRF_RXMCR_NOACKRSP |
                        (accept_bad_crc ? MRF_RXMCR_ERRPKT : 0));

    mrf_set_channel(channel);
    mrf_wr_s(MRF_RXFLUSH, 0x01);
    (void)mrf_rd_s(MRF_INTSTAT);        /* clear pending flags */
}

uint8_t mrf_energy_detect(void)
{
    mrf_wr_s(MRF_BBREG6, MRF_BBREG6_RSSIMODE1 | MRF_BBREG6_RSSIMODE2);
    for (uint8_t i = 0; i < 200; i++) {
        if (mrf_rd_s(MRF_BBREG6) & MRF_BBREG6_RSSIRDY)
            break;
        __delay_us(5);
    }
    uint8_t v = mrf_rd_l(MRF_RSSI);
    mrf_wr_s(MRF_BBREG6, MRF_BBREG6_RSSIMODE2);
    return v;
}

int8_t mrf_rssi_dbm(uint8_t rssi)
{
    /* Approximation of the datasheet curve: ~5 counts per dB from -90 dBm.
     * Good enough for a field display; raw RSSI is also sent to the PC. */
    int16_t dbm = -90 + (int16_t)(rssi / 5);
    if (dbm > -10) dbm = -10;
    return (int8_t)dbm;
}
