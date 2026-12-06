#include "ui.h"
#include "lcd.h"
#include "mrf24j40.h"

static char l1[LCD_COLS], l2[LCD_COLS];

static void clear_bufs(void)
{
    for (uint8_t i = 0; i < LCD_COLS; i++)
        l1[i] = l2[i] = ' ';
}

static uint8_t put_str(char *b, uint8_t pos, const char *s)
{
    while (*s && pos < LCD_COLS)
        b[pos++] = *s++;
    return pos;
}

static uint8_t put_n(char *b, uint8_t pos, const char *s, uint8_t n)
{
    for (uint8_t i = 0; i < n && pos < LCD_COLS; i++)
        b[pos++] = s[i];
    return pos;
}

/* Right-aligned, space-padded decimal in 'width' columns (keeps low digits). */
static uint8_t put_dec(char *b, uint8_t pos, uint16_t v, uint8_t width)
{
    for (uint8_t i = 0; i < width; i++) {
        uint8_t at = (uint8_t)(pos + width - 1 - i);
        if (at < LCD_COLS)
            b[at] = (v || i == 0) ? (char)('0' + v % 10) : ' ';
        v /= 10;
    }
    return (uint8_t)(pos + width);
}

static uint8_t put_hex16(char *b, uint8_t pos, uint16_t v)
{
    static const char H[] = "0123456789ABCDEF";
    for (int8_t s = 12; s >= 0; s -= 4)
        if (pos < LCD_COLS) b[pos++] = H[(v >> s) & 0xF];
    return pos;
}

void ui_init(void)
{
    /* Custom chars 0..7: vertical bars 1..8 pixels high. */
    uint8_t rows[8];
    for (uint8_t k = 0; k < 8; k++) {
        for (uint8_t r = 0; r < 8; r++)
            rows[r] = (r >= 7 - k) ? 0x1F : 0x00;
        lcd_custom_char(k, rows);
    }
}

void ui_message(const char *a, const char *b)
{
    clear_bufs();
    put_str(l1, 0, a);
    put_str(l2, 0, b);
    lcd_row(0, l1);
    lcd_row(1, l2);
}

/* "Ch15 -62dB 12345" / "DATA 1A2B>FFFF" */
static void render_summary(const app_t *a)
{
    uint8_t p = put_str(l1, 0, "Ch");
    p = put_dec(l1, p, a->channel, 2);
    l1[p++] = a->paused ? 'P' : (a->dropped ? '!' : ' ');
    if (a->have_last) {
        int8_t dbm = mrf_rssi_dbm(a->last.rssi);
        l1[p++] = '-';
        p = put_dec(l1, p, (uint16_t)(-dbm), 2);
    } else {
        p = put_str(l1, p, "---");
    }
    p = put_str(l1, p, "dB ");
    put_dec(l1, p, a->total, 5);

    if (!a->have_last) {
        put_str(l2, 0, a->paused ? "paused" : "listening...");
        return;
    }
    const frame_info_t *f = &a->last;
    char t[4], s[4], d[4];
    frame_type_name(f->type, t);
    p = put_n(l2, 0, t, 4);
    p++;
    if (f->type == FT_ACK || !f->valid) {
        p = put_str(l2, p, "seq ");
        put_dec(l2, p, f->seq, 3);
    } else {
        frame_addr_str(f->src_mode, f->src, s);
        frame_addr_str(f->dst_mode, f->dst, d);
        p = put_n(l2, p, s, 4);
        l2[p++] = '>';
        put_n(l2, p, d, 4);
    }
}

/* "#123 L127 PABCD" / "DATA S0A1V1 Q255" */
static void render_detail(const app_t *a)
{
    if (!a->have_last) {
        put_str(l1, 0, "No frame yet");
        return;
    }
    const frame_info_t *f = &a->last;
    uint8_t p = put_str(l1, 0, "#");
    p = put_dec(l1, p, f->seq, 3);
    p = put_str(l1, p, " L");
    p = put_dec(l1, p, f->len, 3);
    p = put_str(l1, p, " P");
    if (f->has_pan) put_hex16(l1, p, f->pan);
    else            put_str(l1, p, "----");

    char t[4];
    frame_type_name(f->type, t);
    p = put_n(l2, 0, t, 4);
    p = put_str(l2, p, " S");
    l2[p++] = (char)('0' + f->security);
    l2[p++] = 'A';
    l2[p++] = (char)('0' + f->ack_req);
    l2[p++] = 'V';
    l2[p++] = (char)('0' + f->version);
    p = put_str(l2, p, " Q");
    put_dec(l2, p, f->lqi, 3);
}

/* "D12345 A12345 !" / "B12345 C12345" */
static void render_stats(const app_t *a)
{
    uint8_t p = put_str(l1, 0, "D");
    p = put_dec(l1, p, a->by_type[FT_DATA], 5);
    p = put_str(l1, p, " A");
    put_dec(l1, p, a->by_type[FT_ACK], 5);

    p = put_str(l2, 0, "B");
    p = put_dec(l2, p, a->by_type[FT_BEACON], 5);
    p = put_str(l2, p, " C");
    p = put_dec(l2, p, a->by_type[FT_CMD], 5);
    if (a->dropped)
        l2[15] = '!';
}

/* Two stacked rows of bars: 16 levels per channel, 11 on the left. */
static void render_spectrum(const app_t *a)
{
    for (uint8_t i = 0; i < 16; i++) {
        uint8_t lv = a->spectrum[i];
        uint8_t lo = lv > 8 ? 8 : lv;
        uint8_t hi = lv > 8 ? (uint8_t)(lv - 8) : 0;
        l2[i] = lo ? (char)(lo - 1) : ' ';
        l1[i] = hi ? (char)(hi - 1) : ' ';
    }
}

void ui_render(const app_t *a)
{
    clear_bufs();
    switch (a->screen) {
    case SCR_SUMMARY:  render_summary(a);  break;
    case SCR_DETAIL:   render_detail(a);   break;
    case SCR_STATS:    render_stats(a);    break;
    case SCR_SPECTRUM: render_spectrum(a); break;
    default: break;
    }
    lcd_row(0, l1);
    lcd_row(1, l2);
}
