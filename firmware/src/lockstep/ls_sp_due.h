/* PicoCIA: when a $0D read must show the alarm's and serial flags before Core 0's model has them.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_SP_DUE_H
#define TRL_LS_SP_DUE_H

#include <stdint.h>

#define LS_AL_DUE_BIT 0x04u
#define LS_FL_DUE_BIT 0x10u

/* A 6526 shows ICR bit 3 three cycles after the model's eighth CNT rise (measured on a 6526). */
#define LS_SP_IN_DELAY 3

/* IR is a cycle later (measured on a 6526). */

#define LS_SP_DUE_M (1 + LS_SP_IN_DELAY)
#define LS_SP_IRQ_M 2u

static inline uint32_t ls_sp_slice_on(uint32_t sio) {
    return sio == 0u ? 1u : 0u;
}

static inline uint32_t ls_sp_late_check(uint32_t pub_ok, uint32_t rec) {
    return (pub_ok == 0u || rec == 0u) ? 1u : 0u;
}

#define LS_SP_FIX_EXACT   0u
#define LS_SP_FIX_LATE    1u
#define LS_SP_FIX_NEITHER 2u
static inline uint32_t ls_sp_fix_class(uint32_t rec, uint32_t base, uint32_t ring) {
    const uint32_t d = (rec + base) & (ring - 1u);
    if (rec != 0u && d == ring - 1u) {
        return LS_SP_FIX_LATE;
    }
    return (rec != 0u && d == 0u) ? LS_SP_FIX_EXACT : LS_SP_FIX_NEITHER;
}

static inline uint32_t ls_sp_fix_value(uint32_t rec, uint32_t base, uint32_t ring) {
    return ls_sp_fix_class(rec, base, ring) == LS_SP_FIX_LATE ? rec + 1u : 0u;
}

static inline uint32_t ls_al_due_word(uint32_t bits, uint32_t mask) {
    return bits | ((mask & bits) != 0u ? 0x80u : 0u);
}

static inline uint32_t ls_al_retire_ok(uint32_t answer) {
    return (answer & (LS_AL_DUE_BIT | LS_FL_DUE_BIT)) != 0u ? 1u : 0u;
}

/* The count reloads every lap; its low bits run on. */
#define LS_SP_LAP_SHL 5u
#define LS_SP_LAP_LEN (1u << (32u - LS_SP_LAP_SHL))

/* Positive when a is earlier. */
static inline int32_t ls_cnt_diff(uint32_t a, uint32_t b) {
    return (int32_t) ((a - b) << LS_SP_LAP_SHL) >> LS_SP_LAP_SHL;
}
static inline uint32_t ls_cnt_age(uint32_t c, uint32_t tc) {
    return (c - tc) & (LS_SP_LAP_LEN - 1u);
}

/* Core 0's words can be behind the stamp. */
static inline uint32_t ls_sp_due(uint32_t s, uint32_t cnt) {
    return (s != 0u && ls_cnt_diff(s, cnt) >= LS_SP_DUE_M) ? 1u : 0u;
}

/* ls_ra_f4's rule, for any age.  A stamp can be a few cycles newer than cnt. */
#define LS_SP_NEWER 64u
static inline uint32_t ls_sp_shown(uint32_t s, uint32_t cnt) {
    return (s != 0u && ls_cnt_age(s + LS_SP_NEWER, cnt) >= LS_SP_NEWER + (uint32_t) LS_SP_DUE_M) ? 1u : 0u;
}

static inline uint32_t ls_sp_early(uint32_t s, uint32_t tc) {
    return (s != 0u && ls_cnt_age(s + LS_SP_NEWER, tc) < LS_SP_NEWER + LS_SP_IRQ_M) ? 1u : 0u;
}

/* How long before Core 0's next word the last write came; 0 or less: still ahead. */
#define LS_WR_AHEAD_MAX 4096
static inline int32_t ls_wr_age(uint32_t lastw, uint32_t next) {
    return (int32_t) ls_cnt_age(lastw + LS_WR_AHEAD_MAX, next) - LS_WR_AHEAD_MAX;
}

static inline uint32_t ls_al_republish(uint32_t rec, uint32_t bits, uint32_t rcnt, uint32_t tc, uint32_t cnt_l) {
    return ((rec & bits) == 0u && ls_cnt_age(rcnt, tc) >= cnt_l - tc) ? 1u : 0u;
}

static inline uint32_t ls_cnt_of_word(uint32_t tc, uint32_t n) {
    return tc + n + 1u;
}

static inline uint32_t ls_sp_publish_value(uint32_t k) {
    return k + (uint32_t) LS_SP_DUE_M;
}

static inline uint32_t ls_sp_rises(const volatile uint32_t *ring, uint32_t mask, uint32_t base, uint32_t n,
                                   uint32_t cnt_bit, uint32_t *last) {
    uint32_t prev = (ring[base & mask] >> cnt_bit) & 1u;
    uint32_t rises = 0u;
    for (uint32_t j = 1u; j <= n; j++) {
        const uint32_t lv = (ring[(base + j) & mask] >> cnt_bit) & 1u;
        rises += lv & (prev ^ 1u);
        prev = lv;
    }
    *last = prev;
    return rises;
}

static inline uint32_t ls_sp_phase_target(uint32_t model, uint32_t rises, uint32_t hi, uint32_t newest_lv) {
    return (model + rises + (hi & (newest_lv ^ 1u))) & 7u;
}

#define LS_SPH_CNT   1u
#define LS_SPH_SP    4u
#define LS_SPH_N     0xFu
#define LS_SPH_SPLV  (1u << 4)
#define LS_SPH_RESYN (1u << 5)
static inline uint32_t ls_sp_hold_levels(uint32_t *hold, uint32_t lv, uint32_t prev, uint32_t armed, uint32_t out) {
    const uint32_t h = *hold;
    if (h != 0u) {
        if ((h & LS_SPH_N) == 0u || out != 0u) {
            *hold = 0u;
            return lv;
        }
        if ((h & LS_SPH_N) > 1u) {
            *hold = h - 1u;
            return (lv & ~LS_SPH_CNT) | (prev & LS_SPH_CNT);
        }
        const uint32_t sp = (h & LS_SPH_SPLV) != 0u ? LS_SPH_SP : 0u;
        *hold = ((lv & (LS_SPH_CNT | LS_SPH_SP)) != (LS_SPH_CNT | sp)) ? LS_SPH_RESYN : 0u;
        return (lv & ~(LS_SPH_CNT | LS_SPH_SP)) | LS_SPH_CNT | sp;
    }
    if (armed != 0u && (lv & ~prev & LS_SPH_CNT) != 0u) {
        *hold = (uint32_t) LS_SP_IN_DELAY | ((lv & LS_SPH_SP) != 0u ? LS_SPH_SPLV : 0u);
        return lv & ~LS_SPH_CNT;
    }
    return lv;
}

static inline uint32_t ls_sp_word_served3(uint32_t m, uint32_t cs_bit, uint32_t rw_bit, uint32_t rs_shift,
                                          uint32_t d_shift) {
    return (((m >> cs_bit) & 1u) == 0u && ((m >> rw_bit) & 1u) != 0u && ((m >> rs_shift) & 0x0Fu) == 0x0Du &&
            ((m >> d_shift) & 0x08u) != 0u)
               ? 1u
               : 0u;
}

/* Cycles from a byte's last shift to its flag (measured on a 6526). */
#define LS_SP_OUT_DELAY 4
#define LS_SP_OUT_LEAD  4u
static inline uint32_t ls_sp_ahead_value(uint32_t cf) {
    return cf + (uint32_t) LS_SP_DUE_M - 1u - (uint32_t) LS_SP_OUT_DELAY;
}

typedef struct {
    uint32_t setup;
    uint32_t sio_seen;
    uint32_t pub_ok;
    uint32_t note_ok, note;
} ls_sp_t;

#endif
