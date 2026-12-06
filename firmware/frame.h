/*
 * frame.h - minimal IEEE 802.15.4 MAC header decoder for the LCD.
 */
#ifndef FRAME_H
#define FRAME_H

#include "hw.h"

#define FT_BEACON 0
#define FT_DATA   1
#define FT_ACK    2
#define FT_CMD    3

#define AM_NONE   0
#define AM_SHORT  2
#define AM_LONG   3

typedef struct {
    bool     valid;                     /* header parsed within frame length */
    uint8_t  len;                       /* PSDU length incl. FCS */
    uint8_t  type;
    uint8_t  seq;
    uint8_t  security;
    uint8_t  ack_req;
    uint8_t  version;
    uint8_t  dst_mode, src_mode;
    uint16_t pan;                       /* dst PAN, or src PAN if no dst */
    bool     has_pan;
    uint16_t dst, src;                  /* short addr, or low 16 bits of long */
    uint8_t  rssi, lqi;
} frame_info_t;

void frame_decode(const uint8_t *d, uint8_t len, frame_info_t *out);

/* 4-char type name: "BCN ", "DATA", "ACK ", "CMD ", "T4  " ... */
void frame_type_name(uint8_t type, char out4[4]);

/*
 * 4-char address: short "1A2B" (upper case), long address shown as its
 * low 16 bits in lower case "a1b2", no address "----".
 */
void frame_addr_str(uint8_t mode, uint16_t a, char out4[4]);

#endif
