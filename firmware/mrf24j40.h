/*
 * mrf24j40.h - minimal MRF24J40 driver for passive (promiscuous) sniffing.
 *
 * The functions here are NOT interrupt-safe on their own: main-loop code
 * must use the capture_* wrappers, which mask INT0 around SPI access.
 */
#ifndef MRF24J40_H
#define MRF24J40_H

#include "hw.h"

/* Short-address registers */
#define MRF_RXMCR    0x00
#define MRF_RXFLUSH  0x0D
#define MRF_PACON2   0x18
#define MRF_SOFTRST  0x2A
#define MRF_TXSTBL   0x2E
#define MRF_INTSTAT  0x31
#define MRF_INTCON   0x32
#define MRF_RFCTL    0x36
#define MRF_BBREG1   0x39
#define MRF_BBREG2   0x3A
#define MRF_BBREG6   0x3E
#define MRF_CCAEDTH  0x3F

/* Long-address registers */
#define MRF_RFCON0   0x200
#define MRF_RFCON1   0x201
#define MRF_RFCON2   0x202
#define MRF_RFCON3   0x203
#define MRF_RFCON6   0x206
#define MRF_RFCON7   0x207
#define MRF_RFCON8   0x208
#define MRF_RSSI     0x210
#define MRF_SLPCON0  0x211
#define MRF_SLPCON1  0x220
#define MRF_RXFIFO   0x300

/* Bits */
#define MRF_RXMCR_PROMI     0x01
#define MRF_RXMCR_ERRPKT    0x02
#define MRF_RXMCR_NOACKRSP  0x20
#define MRF_INTSTAT_RXIF    0x08
#define MRF_BBREG1_RXDECINV 0x04
#define MRF_BBREG6_RSSIMODE1 0x80
#define MRF_BBREG6_RSSIMODE2 0x40
#define MRF_BBREG6_RSSIRDY   0x01

#define MRF_CH_MIN 11
#define MRF_CH_MAX 26

/* One SPI byte on MSSP1. */
#define MRF_XFER(out, in) do { SSP1BUF = (out); while (!SSP1STATbits.BF) ; (in) = SSP1BUF; } while (0)

void    mrf_spi_init(void);
uint8_t mrf_rd_s(uint8_t addr);
void    mrf_wr_s(uint8_t addr, uint8_t val);
uint8_t mrf_rd_l(uint16_t addr);
void    mrf_wr_l(uint16_t addr, uint8_t val);

void    mrf_init(uint8_t channel, bool accept_bad_crc);
void    mrf_set_channel(uint8_t channel);
uint8_t mrf_energy_detect(void);

/* Rough RSSI (0..255) to dBm conversion, see datasheet RSSI table. */
int8_t  mrf_rssi_dbm(uint8_t rssi);

#endif
