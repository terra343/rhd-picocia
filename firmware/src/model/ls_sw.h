/* PicoCIA: the text command a program writes to SDR in serial input mode.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef LS_SW_H
#define LS_SW_H

#include <stdint.h>

#define LS_SW_NAME        7u
#define LS_SW_W3(a, b, c) ((uint32_t) (a) << 16 | (uint32_t) (b) << 8 | (uint32_t) (c))
#define LS_SW_INFO        16u
#define LS_SW_LED         0x100u

typedef struct {
    uint32_t at;
    uint32_t w;
    uint32_t type; /* 'O' or 'N': this start-up's timing; LS_SW_LED: lit */
    uint32_t want;
    volatile uint32_t req;
    uint8_t info[LS_SW_INFO];
} ls_sw_t;
extern ls_sw_t ls_sw;
/* The new timing: a late chip's, as on the 8521. */
static inline uint32_t ls_sw_late(void) {
    return (uint8_t) ls_sw.type == 'N' ? 1u : 0u;
}
static inline uint32_t ls_sw_led(void) {
    return (ls_sw.type & LS_SW_LED) != 0u ? 1u : 0u;
}
#ifdef LS_HOST
#define LS_SW_COLD __attribute__((noinline, unused))
#else
#define LS_SW_COLD __attribute__((noinline, cold, unused, section(".ls_pa_text")))
#endif

static uint32_t LS_SW_COLD ls_sw_byte(ls_sw_t *c, uint32_t v) {
    static const char name[] = "PICOCIA ";
    const uint32_t at = c->at;
    if (at <= LS_SW_NAME) {
        c->at = v == (uint8_t) name[at] ? at + 1u : (v == 'P' ? 1u : 0u);
        return v;
    }
    const uint32_t w = (c->w << 8 | v) & 0xFFFFFFu;
    c->w = w;
    c->at = at + 1u;
    if (at < LS_SW_NAME + 3u) {
        return v;
    }
    c->at = LS_SW_NAME;
    switch (w) {
        case LS_SW_W3('A', 'S', 'K'):
            return c->type & 0xFFu;
        case LS_SW_W3('O', 'L', 'D'):
        case LS_SW_W3('N', 'E', 'W'):
            c->want = (c->want & LS_SW_LED) | w >> 16;
            return w >> 16;
        case LS_SW_W3('L', 'E', 'D'):
            return (c->type & LS_SW_LED) != 0u ? '1' : '0';
        case LS_SW_W3('L', 'E', '0'):
        case LS_SW_W3('L', 'E', '1'):
            c->want = (c->want & 0xFFu) | (v == '1' ? LS_SW_LED : 0u);
            return v;
        case LS_SW_W3('T', 'R', 'Y'):
        case LS_SW_W3('S', 'A', 'V'):
        case LS_SW_W3('R', 'E', 'S'):
            c->req = w;
            return '*';
        default:
            if (w >> 8 == ('I' << 8 | 'D') && v - '@' < LS_SW_INFO) {
                return c->info[v - '@'];
            }
            c->at = 0u;
            return v;
    }
}

#endif
