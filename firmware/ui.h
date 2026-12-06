/*
 * ui.h - LCD 1602 screens.
 */
#ifndef UI_H
#define UI_H

#include "hw.h"
#include "frame.h"

typedef enum {
    SCR_SUMMARY = 0,                    /* channel, RSSI, count / last frame */
    SCR_DETAIL,                         /* seq, length, PAN / type, flags, LQI */
    SCR_STATS,                          /* per-type counters */
    SCR_SPECTRUM,                       /* energy bars, channels 11..26 */
    SCR_COUNT
} screen_t;

typedef struct {
    uint8_t      channel;
    bool         paused;
    screen_t     screen;
    bool         have_last;
    frame_info_t last;
    uint16_t     total;
    uint16_t     by_type[5];            /* beacon, data, ack, cmd, other */
    uint16_t     dropped;
    uint8_t      spectrum[16];          /* bar level 0..16 per channel */
} app_t;

void ui_init(void);
void ui_message(const char *line1, const char *line2);
void ui_render(const app_t *a);

#endif
