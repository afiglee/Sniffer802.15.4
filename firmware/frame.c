#include "frame.h"

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

void frame_decode(const uint8_t *d, uint8_t len, frame_info_t *o)
{
    o->valid = false;
    o->len = len;
    o->has_pan = false;
    o->pan = 0;
    o->dst = o->src = 0;
    o->dst_mode = o->src_mode = AM_NONE;
    o->type = o->seq = o->security = o->ack_req = o->version = 0;

    if (len < 5)                        /* FCF + seq + FCS */
        return;

    uint8_t end = (uint8_t)(len - 2);   /* exclude FCS */
    uint16_t fcf = le16(d);
    o->type     = (uint8_t)(fcf & 0x07);
    o->security = (uint8_t)((fcf >> 3) & 1);
    o->ack_req  = (uint8_t)((fcf >> 5) & 1);
    uint8_t panc = (uint8_t)((fcf >> 6) & 1);
    o->dst_mode = (uint8_t)((fcf >> 10) & 3);
    o->version  = (uint8_t)((fcf >> 12) & 3);
    o->src_mode = (uint8_t)((fcf >> 14) & 3);
    o->seq = d[2];

    uint8_t p = 3;
    if (o->dst_mode != AM_NONE) {
        if (p + 2 > end) return;
        o->pan = le16(d + p);
        o->has_pan = true;
        p += 2;
        if (p + 2 > end) return;
        o->dst = le16(d + p);           /* long addr: LE, low bytes first */
        p += (o->dst_mode == AM_LONG) ? 8 : 2;
        if (p > end) return;
    }
    if (o->src_mode != AM_NONE) {
        if (!panc || o->dst_mode == AM_NONE) {
            if (p + 2 > end) return;
            if (!o->has_pan) {
                o->pan = le16(d + p);
                o->has_pan = true;
            }
            p += 2;
        }
        if (p + 2 > end) return;
        o->src = le16(d + p);
        p += (o->src_mode == AM_LONG) ? 8 : 2;
        if (p > end) return;
    }
    o->valid = true;
}

void frame_type_name(uint8_t type, char out[4])
{
    static const char names[4][4] = { {'B','C','N',' '}, {'D','A','T','A'},
                                      {'A','C','K',' '}, {'C','M','D',' '} };
    if (type < 4) {
        for (uint8_t i = 0; i < 4; i++) out[i] = names[type][i];
    } else {
        out[0] = 'T'; out[1] = (char)('0' + type); out[2] = ' '; out[3] = ' ';
    }
}

void frame_addr_str(uint8_t mode, uint16_t a, char out[4])
{
    static const char HU[] = "0123456789ABCDEF";
    static const char HL[] = "0123456789abcdef";
    if (mode == AM_NONE || mode == 1) {
        out[0] = out[1] = out[2] = out[3] = '-';
        return;
    }
    const char *h = (mode == AM_LONG) ? HL : HU;
    out[0] = h[(a >> 12) & 0xF];
    out[1] = h[(a >> 8) & 0xF];
    out[2] = h[(a >> 4) & 0xF];
    out[3] = h[a & 0xF];
}
