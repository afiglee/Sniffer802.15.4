/*
 * Portable IEEE 802.15.4 sniffer
 * PIC18F26K22 + MRF24J40MA + LCD 1602, frames streamed over UART to a PC.
 *
 * Buttons: CH- / CH+ change channel, MODE cycles screens, PAUSE toggles
 * capture. The first press while the backlight is off only wakes it.
 */
#include "hw.h"
#include "capture.h"
#include "mrf24j40.h"
#include "lcd.h"
#include "uart.h"
#include "frame.h"
#include "ui.h"

#define EE_MAGIC_ADDR   0
#define EE_CHANNEL_ADDR 1
#define EE_MAGIC        0x5A

#define TICK_US         10000UL         /* button scan / spectrum step */
#define RENDER_US       200000UL        /* LCD refresh, 5 Hz */
#define LED_US          20000UL
#define BACKLIGHT_US    30000000UL      /* backlight off after 30 s idle */
#define SPECTRUM_SAMPLES 8

static app_t app;

static uint8_t load_channel(void)
{
    if (ee_read(EE_MAGIC_ADDR) == EE_MAGIC) {
        uint8_t ch = ee_read(EE_CHANNEL_ADDR);
        if (ch >= MRF_CH_MIN && ch <= MRF_CH_MAX)
            return ch;
    }
    return 15;
}

static void save_channel(uint8_t ch)
{
    ee_write(EE_MAGIC_ADDR, EE_MAGIC);
    ee_write(EE_CHANNEL_ADDR, ch);
}

static void reset_stats(void)
{
    app.total = 0;
    for (uint8_t i = 0; i < 5; i++)
        app.by_type[i] = 0;
    app.have_last = false;
}

static void apply_capture_state(void)
{
    capture_enable(!app.paused && app.screen != SCR_SPECTRUM);
}

static void set_channel(uint8_t ch)
{
    if (ch < MRF_CH_MIN) ch = MRF_CH_MAX;          /* wrap around */
    if (ch > MRF_CH_MAX) ch = MRF_CH_MIN;
    app.channel = ch;
    capture_set_channel(ch);
    save_channel(ch);
    reset_stats();
    uart_send_status(app.channel, app.paused, app.dropped);
}

static void set_paused(bool p)
{
    app.paused = p;
    apply_capture_state();
    uart_send_status(app.channel, app.paused, app.dropped);
}

static void next_screen(void)
{
    bool was_spectrum = (app.screen == SCR_SPECTRUM);
    app.screen = (screen_t)((app.screen + 1) % SCR_COUNT);
    if (app.screen == SCR_SPECTRUM) {
        for (uint8_t i = 0; i < 16; i++)
            app.spectrum[i] = 0;
    } else if (was_spectrum) {
        capture_set_channel(app.channel);           /* scan left it elsewhere */
    }
    apply_capture_state();
}

/* Debounced buttons; returns bits that were just pressed. */
static uint8_t scan_buttons(void)
{
    static uint8_t last_raw, stable, count;
    uint8_t raw = (uint8_t)(~PORTB & BTN_MASK);
    if (raw == last_raw) {
        if (count < 3) count++;
    } else {
        count = 0;
        last_raw = raw;
    }
    uint8_t pressed = 0;
    if (count == 2) {                   /* stable for ~20 ms */
        pressed = (uint8_t)(raw & ~stable);
        stable = raw;
    }
    return pressed;
}

static void handle_pc_command(void)
{
    static bool want_channel;
    int16_t c;
    while ((c = uart_getc()) >= 0) {
        if (want_channel) {
            want_channel = false;
            if (c >= MRF_CH_MIN && c <= MRF_CH_MAX)
                set_channel((uint8_t)c);
        } else if (c == 'C') {
            want_channel = true;
        } else if (c == 'P') {
            set_paused(!app.paused);
        } else if (c == 'S') {
            uart_send_status(app.channel, app.paused, app.dropped);
        }
    }
}

/* Measure one channel per call and keep a slowly decaying peak. */
static void spectrum_step(void)
{
    static uint8_t idx;
    uint8_t peak = 0;
    for (uint8_t i = 0; i < SPECTRUM_SAMPLES; i++) {
        uint8_t e = capture_energy((uint8_t)(MRF_CH_MIN + idx));
        if (e > peak) peak = e;
    }
    uint8_t lv = (uint8_t)(((uint16_t)peak * 17) >> 8);   /* 0..16 */
    if (lv >= app.spectrum[idx])
        app.spectrum[idx] = lv;
    else
        app.spectrum[idx]--;
    idx = (uint8_t)((idx + 1) & 0x0F);
}

void main(void)
{
    hw_init();
    uart_init();
    BACKLIGHT = 1;
    lcd_init();
    ui_init();
    ui_message("802.15.4 sniffer", "PIC18 + MRF24J40");

    app.channel = load_channel();
    app.screen = SCR_SUMMARY;
    reset_stats();
    capture_start(app.channel);
    uart_send_status(app.channel, app.paused, app.dropped);
    __delay_ms(800);

    uint32_t t_tick = hw_micros();
    uint32_t t_render = t_tick;
    uint32_t t_led = t_tick;
    uint32_t t_activity = t_tick;

    for (;;) {
        uint32_t now = hw_micros();

        /* 1. Drain captured frames: stream to PC, update counters. */
        frame_t *f;
        while ((f = capture_peek()) != 0) {
            uart_send_frame(f);
            frame_decode(f->data, f->len, &app.last);
            app.last.rssi = f->rssi;
            app.last.lqi = f->lqi;
            app.have_last = true;
            app.total++;
            app.by_type[app.last.type < 4 ? app.last.type : 4]++;
            capture_release();
            LED = 1;
            t_led = now;
        }
        app.dropped = capture_dropped;

        /* 2. Commands from the PC. */
        handle_pc_command();

        /* 3. Buttons and spectrum scan every 10 ms. */
        if ((uint32_t)(now - t_tick) >= TICK_US) {
            t_tick = now;
            uint8_t pressed = scan_buttons();
            if (pressed) {
                t_activity = now;
                if (!BACKLIGHT) {
                    BACKLIGHT = 1;              /* wake only */
                } else {
                    if (pressed & BTN_MODE)  next_screen();
                    if (pressed & BTN_PAUSE) set_paused(!app.paused);
                    if (app.screen != SCR_SPECTRUM) {
                        if (pressed & BTN_CH_UP) set_channel((uint8_t)(app.channel + 1));
                        if (pressed & BTN_CH_DN) set_channel((uint8_t)(app.channel - 1));
                    }
                    t_render = now - RENDER_US;  /* redraw right away */
                }
            }
            if (app.screen == SCR_SPECTRUM)
                spectrum_step();
        }

        /* 4. LCD refresh. */
        if ((uint32_t)(now - t_render) >= RENDER_US) {
            t_render = now;
            ui_render(&app);
        }

        /* 5. Housekeeping. */
        if (LED && (uint32_t)(now - t_led) >= LED_US)
            LED = 0;
        if (BACKLIGHT && (uint32_t)(now - t_activity) >= BACKLIGHT_US)
            BACKLIGHT = 0;
    }
}
