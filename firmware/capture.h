/*
 * capture.h - interrupt-driven frame capture into a RAM ring buffer.
 *
 * The MRF24J40 RX FIFO holds a single frame, so the INT0 ISR copies every
 * received frame out immediately. The main loop consumes the ring.
 */
#ifndef CAPTURE_H
#define CAPTURE_H

#include "hw.h"

#define FRAME_MAX  127
#define RING_N     16                   /* 16 x 135 B = 2160 B of RAM */

typedef struct {
    uint32_t ts_us;                     /* timestamp at end of reception */
    uint8_t  len;                       /* PSDU length incl. 2-byte FCS */
    uint8_t  channel;
    uint8_t  lqi;
    uint8_t  rssi;
    uint8_t  data[FRAME_MAX];
} frame_t;

extern volatile uint16_t capture_dropped;   /* ring full */

void     capture_start(uint8_t channel);
void     capture_enable(bool on);       /* off: frames are read and discarded */
uint8_t  capture_channel(void);
void     capture_set_channel(uint8_t channel);

/* Energy detect on a channel (temporarily retunes; restores nothing). */
uint8_t  capture_energy(uint8_t channel);

/* Consumer side. Returns NULL if empty. Call capture_release() when done. */
frame_t *capture_peek(void);
void     capture_release(void);

#endif
