/* PicoCIA: tells the TOD line's edges from its spikes.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_TOD_Q_H
#define TRL_LS_TOD_Q_H

#include <stdint.h>

/* The line carries 10 ns spikes, which a 6526 ignores. */
#define LS_TOD_CHECK_WORDS 1
#define LS_TOD_PEND_MAX    64u

typedef struct {
    uint32_t hi;
    uint32_t pnd;
    uint32_t pw;
} ls_tod_t;

static inline uint32_t ls_tod_due(ls_tod_t *q, uint32_t s, uint32_t cw, uint32_t half) {
    if (q->pnd == 0u) {
        q->pnd = 1u;
        q->pw = cw;
    }
    const int32_t d = (int32_t) ((s - 1u) - cw);
    if (d >= LS_TOD_CHECK_WORDS || d <= -(int32_t) half || (d >= 0 && (q->pw - cw) >= LS_TOD_PEND_MAX)) {
        q->pnd = 0u;
        return 1u;
    }
    return 0u;
}

#define LS_TODQ_DROP 0u
#define LS_TODQ_RISE 1u
#define LS_TODQ_FALL 2u

static inline uint32_t ls_tod_qualify(ls_tod_t *q, uint32_t level) {
    const uint32_t lv = level != 0u ? 1u : 0u;
    if (lv == q->hi) {
        return LS_TODQ_DROP;
    }
    q->hi = lv;
    return lv != 0u ? LS_TODQ_RISE : LS_TODQ_FALL;
}

#endif
