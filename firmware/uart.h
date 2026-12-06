/*
 * uart.h - EUSART1 link to the PC at 1 Mbaud, 8N1.
 *
 * Device -> PC packets:
 *   0xA5 0x5A | type | plen | payload[plen] | chk
 *   chk = (type + plen + sum(payload)) & 0xFF
 *
 *   type 0x01 FRAME : channel, rssi, lqi, ts_us[4] (LE), psdu[len] (incl. FCS)
 *   type 0x02 STATUS: channel, flags (bit0 paused), dropped[2] (LE)
 *
 * PC -> device commands (single bytes):
 *   'C' <ch>   set channel 11..26
 *   'P'        toggle pause
 *   'S'        request STATUS
 */
#ifndef UART_H
#define UART_H

#include "hw.h"
#include "capture.h"

#define PKT_FRAME  0x01
#define PKT_STATUS 0x02

void uart_init(void);
void uart_send_frame(const frame_t *f);
void uart_send_status(uint8_t channel, bool paused, uint16_t dropped);
/* Returns a received byte, or -1 if none. */
int16_t uart_getc(void);

#endif
