/* PicoCIA: Core 0's CIA model: the clock, the serial port and the interrupt flags.  The PIO and DMA programs have the
 * timers and every pin.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#include "ls4_cia.h"
#include "ls_sw.h"

ls_sw_t ls_sw;

#define LS3_CARRY 0x80u

static uint8_t t10[16];
static uint8_t t60[128];
static uint8_t thr[256];
static uint32_t tables_built;

static void tables_build(void) {
    /* A digit carries only from its last value: any other, valid or not, counts on in binary (measured on a 6526). */
    for (uint32_t v = 0u; v < 16u; v++) {
        t10[v] = (uint8_t) ((v == 9u) ? LS3_CARRY : ((v + 1u) & 0x0Fu));
    }
    for (uint32_t v = 0u; v < 128u; v++) {
        uint32_t units = v & 0x0Fu, tens = (v >> 4) & 0x07u, carry = 0u;
        if (units == 9u) {
            units = 0u;
            if (tens == 5u) {
                tens = 0u;
                carry = LS3_CARRY;
            } else {
                tens = (tens + 1u) & 0x07u;
            }
        } else {
            units = (units + 1u) & 0x0Fu;
        }
        t60[v] = (uint8_t) ((tens << 4) | units | carry);
    }
    for (uint32_t v = 0u; v < 256u; v++) {
        uint32_t value = v & 0x1Fu;
        uint32_t pm = v & 0x80u;
        if (value == 0x12u) {
            value = 0x01u;
        } else if (value == 0x11u) {
            value = 0x12u;
            pm ^= 0x80u;
        } else if (value == 0x09u) {
            value = 0x10u;
        } else {
            value = (value & 0x10u) | ((value + 1u) & 0x0Fu);
        }
        thr[v] = (uint8_t) (pm | value);
    }
    tables_built = 1u;
}

/* *rip is the time part-way through a carry out of the seconds, which the alarm also matches. */
static uint32_t tod_next(uint32_t w, uint32_t *rip) {
    const uint32_t x = t10[w & 0x0Fu];
    if (!(x & LS3_CARRY)) {
        *rip = LS3_TOD_NONE;
        return (w & ~0xFFu) | x;
    }
    const uint32_t y = t60[(w >> 8) & 0x7Fu];
    if (!(y & LS3_CARRY)) {
        *rip = LS3_TOD_NONE;
        return (w & 0xFFFF0000u) | (y << 8);
    }
    *rip = w & 0xFFFF0000u;
    const uint32_t z = t60[(w >> 16) & 0x7Fu];
    if (!(z & LS3_CARRY)) {
        return (w & 0xFF000000u) | (z << 16);
    }
    return (uint32_t) thr[w >> 24] << 24;
}

static void tod_pre(ls3_t *s) {
    const uint32_t ts = s->todst;
    uint32_t nw = s->tod, f = ts & T_DIV;
    if (!(ts & T_HALTED)) {
        /* Only an exact match ticks: after a switch to 50 Hz with the count at 5, the next tick is 6 edges away
         * (measured on a 6526). */
        const uint32_t div = (ts & T_DIV) + 1u;
        const uint32_t lim = (s->img.b[14] & 0x80u) ? 5u : 6u;
        if (div == lim) {
            uint32_t rip;
            nw = tod_next(s->tod, &rip);
            const uint32_t al = s->alarm;
            f = PF_TICK | ((nw == al || rip == al) ? PF_ALARM : 0u);
        } else {
            f = div >= 6u ? 0u : div;
        }
    }
    s->pre = nw;
    s->pref = f;
    s->todst = ts | T_PREOK;
}

void ls4_init(ls3_t *s) {
    if (!tables_built) {
        tables_build();
    }
    *s = (ls3_t) {0};
    ls_sw.at = 0u;
    ls_sw.want = ls_sw.type;
    s->img.w[1] = 0xFFFFFFFFu;
    s->img.w[2] = 0x01000000u;
    s->latch = 0xFFFFu;
    s->pin = P_CNT | P_SP | P_FLAG | P_FLAGPREV | P_TOD;
    s->st = ls_sw_late() != 0u ? S_LATE : 0u;
    s->tdue = 0xFFFFFFFFu;
    s->todst = T_HALTED;
    s->tod = 0x01000000u;
    tod_pre(s);
}

static inline __attribute__((always_inline)) void pins4_impl(ls3_t *s, uint32_t lv, uint32_t ch) {
    uint32_t p = s->pin;
    if (s->img.b[14] & 0x40u) {
        ch &= ~5u;
    }
    if (ch & 8u) {
        const uint32_t l = (lv >> 3) & 1u;
        if (l && !(p & P_TOD)) {
            p |= P_TODRISE | P_DIRTY;
        }
        p = (p & ~P_TOD) | (l ? P_TOD : 0u);
    }
    if (ch & 2u) {
        p = (p & ~P_FLAG) | ((lv & 2u) ? P_FLAG : 0u) | P_DIRTY;
    }
    if (ch & 4u) {
        p = (p & ~P_SP) | ((lv & 4u) ? P_SP : 0u);
    }
    if (ch & 1u) {
        if ((lv & 1u) && !(p & P_CNT)) {
            p |= P_PULSE | P_DIRTY;
        }
        p = (p & ~P_CNT) | ((lv & 1u) ? P_CNT : 0u);
    }
    s->pin = p;
}

static uint32_t tod_due4(ls3_t *s, uint32_t now) {
    const uint32_t tp = s->tpipe, k = now - s->tbase;
    if (k >= 32u || !((tp >> k) & 1u)) {
        return 0u;
    }
    if (!(s->todst & T_PREOK)) {
        tod_pre(s);
    }
    const uint32_t f = s->pref;
    if ((f & PF_TICK) && !(s->todst & T_LATCHED)) {
        s->img.w[2] = s->pre;
    }
    return LS4_DUE_EDGE | ((f >> 4) & LS4_DUE_ALARM);
}

static void tod_after(ls3_t *s) {
    const uint32_t f = s->pref;
    if (f & PF_TICK) {
        s->tod = s->pre;
    }
    s->todst = (s->todst & ~(T_DIV | T_PREOK)) | (f & PF_DIV);
}

static void tod_pipe(ls3_t *s, uint32_t now, uint32_t rise) {
    uint32_t tp = s->tpipe;
    if (tp) {
        tp >>= now + 1u - s->tbase;
    }
    tp |= rise << (LS3_TOD_DELAY - 2u);
    s->tpipe = tp;
    s->tbase = now + 1u;
    s->tdue = tp ? now + 1u + (uint32_t) __builtin_ctz(tp) : now;
    if (!(s->todst & T_PREOK)) {
        tod_pre(s);
    }
}

/* 1: the byte is complete, in SDR. */
static uint32_t ser_in(ls3_t *s) {
    const uint32_t ser = s->ser, n = (ser >> R_IN_COUNT) & 0xFu;
    const uint32_t sh = ((ser << 1) | ((s->pin & P_SP) ? 1u : 0u)) & 0xFFu;
    if (n == 7u) {
        s->img.b[12] = (uint8_t) sh;
        s->ser = ser & R_READY;
        return 1u;
    }
    s->ser = (ser & R_READY) | sh | ((n + 1u) << R_IN_COUNT);
    return 0u;
}

static inline __attribute__((always_inline)) uint32_t idle4(const ls3_t *s, uint32_t now) {
    const uint32_t icr = s->img.b[13];
    return ((s->pin & P_DIRTY) == 0u && s->tdue != now &&
            ((icr & (s->st >> S_MASK_SHIFT) & 0x1Fu) == 0u || (icr & 0x80u) != 0u) && (s->st & S_PEND) == 0u)
               ? 1u
               : 0u;
}

static __attribute__((noinline)) void step4(ls3_t *s, uint32_t now) {
    const uint32_t pin = s->pin;
    const uint32_t due = (s->tdue == now) ? tod_due4(s, now) : 0u;
    uint32_t st = s->st;
    uint32_t icr = s->img.b[13] | ((((pin >> 5) & ~(pin >> 4)) & 1u) << 4);
    if ((pin & P_PULSE) && !(s->img.b[14] & 0x40u) && ser_in(s)) {
        icr |= 0x08u;
    }
    if (st & S_PEND) {
        icr |= 0x80u;
    }
    st &= ~S_PEND;
    const uint32_t hit = icr & (st >> S_MASK_SHIFT) & 0x1Fu;
    if (hit) {
        st |= ((icr & 0x80u) ? 0u : S_PEND) | ((hit & 0x0Cu) ? S_SOFT : 0u);
        if (st & S_LATE) {
            st &= ~S_PEND;
            icr |= 0x80u;
        }
    }
    s->img.b[13] = (uint8_t) (icr | (due & LS4_DUE_ALARM));
    s->st = st;
    s->pin = (pin & ~(P_PULSE | P_TODRISE | P_FLAGPREV | P_DIRTY)) | ((pin & P_FLAG) << 1);
    if (due) {
        tod_after(s);
    }
    if (due | (pin & P_TODRISE)) {
        tod_pipe(s, now, (pin & P_TODRISE) ? 1u : 0u);
    }
}

static void tod_write(ls3_t *s, uint32_t r, uint32_t v) {
    static const uint8_t fmask[4] = {0x0Fu, 0x7Fu, 0x7Fu, 0x9Fu};
    const uint32_t sh = (r - 8u) * 8u;
    const uint32_t m = (uint32_t) fmask[r - 8u] << sh;
    uint32_t nv = (v << sh) & m;
    if (s->img.b[15] & 0x80u) {
        const uint32_t old = s->alarm;
        const uint32_t al = (old & ~m) | nv;
        s->alarm = al;
        if (al != old) {
            s->todst &= ~T_PREOK;
            if (s->tod == al) {
                s->img.b[13] |= 0x04u;
            }
        }
        return;
    }
    if (r == 0xBu && (v & 0x1Fu) == 0x12u) {
        nv ^= 0x80u << sh; /* a time write of hour 12 flips AM/PM (measured on a 6526) */
    }
    uint32_t ts = s->todst & ~T_PREOK;
    const uint32_t old = s->tod;
    const uint32_t t = (old & ~m) | nv;
    s->tod = t;
    if (r == 8u) {
        if (ts & T_HALTED) {
            ts &= ~T_DIV;
        }
        ts &= ~T_HALTED;
    } else if (r == 0xBu) {
        ts |= T_HALTED;
    }
    if (t != old) {
        if (t == s->alarm) {
            s->img.b[13] |= 0x04u;
        }
        if (!(ts & T_LATCHED)) {
            s->img.w[2] = t;
        }
    }
    s->todst = ts;
}

#define LS_SP_READY_D0 3
#if defined(__clang__)
#define LS4_SMALL __attribute__((noinline))
#else
#define LS4_SMALL __attribute__((noinline, optimize("Os")))
#endif
/* The output shifter's ready signal as Timer A stops.  At 1, the next start in output mode sets the serial flag
 * (measured on a 6526). */
extern volatile uint32_t ls_hwc_left[6];
extern uint32_t cap_ring[];
extern uint32_t ls_hwc_half[17], ls_hwc_more;
/* d: cycles since the last half bit began, u the half bits so far. */
static LS4_SMALL uint32_t sp_rdy(uint32_t lat, uint32_t u, int32_t d0) {
    const uint32_t per = lat + 1u;
    const int32_t d = d0 + LS_SP_READY_D0;
    int32_t best = INT32_MIN;
    uint32_t sig = 0u;
    for (uint32_t j = 0u; j < 8u && j < u; j++) {
        const uint32_t k = u - j;
        const int32_t t0 = -d - (int32_t) (j * per);
        const uint32_t kind = (k % 2u == 1u && k < 15u) ? 0u : (k == 15u ? 1u : 2u);
        for (uint32_t e = 4u; e <= 7u; e++) {
            const uint32_t lvl = (kind == 0u && (e == 4u || e == 6u)) || (kind == 1u && e == 6u) ? 1u
                                 : (kind != 2u && e == 5u) || (kind == 2u && e == 7u)            ? 0u
                                                                                                 : 2u;
            const int32_t at = t0 + (int32_t) e;
            if (lvl != 2u && at <= 0 && (at > best || (at == best && lvl == 1u))) {
                best = at;
                sig = lvl;
            }
        }
    }
    return sig;
}

/* As a write leaves output mode, word `idx` of the capture ring: bit 0 the ready signal, bit 1 a byte part-way. */
static LS4_SMALL uint32_t sp_left(const ls3_t *s, uint32_t idx) {
    for (uint32_t i = 0u; i < 1000u && ls_hwc_left[5] == 0u; i++) {
    }
    const uint32_t row = ls_hwc_left[3], more = ls_hwc_left[5] == ls_hwc_more;
    ls_hwc_left[5] = 0u;
    const uint32_t lat = s->latch & 0xFFFFu;
    uint32_t u = 17u, since = 0u;
    for (uint32_t i = 0u; i < 17u; i++) {
        if (ls_hwc_half[i] == row) {
            u = i;
        }
    }
    u = u == 0u ? 1u : u;
    const uint32_t newest = ~ls_hwc_left[2] & 1u;
    while (since < 16u) {
        const uint32_t lv = since < 2u ? ~ls_hwc_left[1u - since] & 1u
                                       : (cap_ring[(idx + 2u - since) & 4095u] >> (PIN_CNT - CAP_IN_BASE)) & 1u;
        if (lv != newest) {
            break;
        }
        since++;
    }
    if (lat == 0u) {
        return 3u;
    }
    const uint32_t mid = u <= 14u || (u == 15u && more) || u == 16u;
    const uint32_t raise = mid && !(u == 1u && since < 4u) ? 2u : 0u;
    return raise | sp_rdy(lat, u < 16u ? u : 16u, (int32_t) since);
}
uint32_t ls_sp_rst_raised;

static void sp_raise(ls3_t *s) {
    if (!(s->img.b[13] & 0x08u)) {
        s->img.b[13] |= 0x08u;
        ls_sp_rst_raised++;
    }
}

static void cra_write(ls3_t *s, uint32_t v, uint32_t idx) {
    const uint32_t old = s->img.b[14], chg = v ^ old;
    if (chg & 0x80u) {
        s->todst &= ~T_PREOK;
    }
    if (chg & 0x40u) {
        ls_sw.at = 0u;
        s->ser &= R_READY;
        if (old & 0x40u) {
            /* Leaving output mode mid-byte sets the serial flag, except in the first 4 cycles of the first bit.  At
             * latch 0 it always does (measured on a 6526). */
            const uint32_t left = sp_left(s, idx);
            if (left & 2u) {
                sp_raise(s);
            }
            if ((left & 1u) && (old & 1u) && !(v & 1u)) {
                s->ser |= R_READY;
            }
        }
    }
    if ((v & 0x41u) == 0x41u && !(old & 1u) && (s->ser & R_READY)) {
        s->ser &= ~R_READY;
        sp_raise(s);
    }
    s->img.b[14] = (uint8_t) (v & ~0x10u);
}

static __attribute__((noinline)) void write4(ls3_t *s, uint32_t reg, uint32_t v, uint32_t idx) {
    switch (reg) {
        case 0x4u:
            s->latch = (s->latch & 0xFF00u) | v;
            break;
        case 0x5u:
            s->latch = (s->latch & 0xFFu) | (v << 8);
            break;
        case 0x8u:
        case 0x9u:
        case 0xAu:
        case 0xBu:
            tod_write(s, reg, v);
            break;
        case 0xDu: {
            const uint32_t m = (v & 0x1Fu) << S_MASK_SHIFT;
            s->st = (v & 0x80u) ? (s->st | m) : (s->st & ~m);
            break;
        }
        case 0xEu:
            cra_write(s, v, idx);
            break;
        case 0xCu:
            s->img.b[12] = (uint8_t) v;
            if (__builtin_expect((s->img.b[14] & 0x40u) == 0u, 0)) {
                s->img.b[12] = (uint8_t) ls_sw_byte(&ls_sw, v);
            }
            break;
        case 0x0u:
        case 0x1u:
        case 0xFu:
            s->img.b[reg] = (uint8_t) v;
            break;
        default:
            break;
    }
}

static void read4(ls3_t *s, uint32_t reg) {
    if (reg == 0xDu) {
        s->img.b[13] = 0u;
        s->st &= ~(S_PEND | S_SOFT);
    } else if (reg == 0xBu) {
        s->todst |= T_LATCHED;
    } else if (reg == 0x8u && (s->todst & T_LATCHED)) {
        s->todst &= ~T_LATCHED;
        s->img.w[2] = s->tod;
    }
}

/* A $0D read that showed only `served`: the other flags stay. */
static void guard4(ls3_t *s, uint32_t served) {
    const uint32_t keep = (uint32_t) s->img.b[13] & ~served & 0x1Fu;
    const uint32_t hit = keep & (s->st >> S_MASK_SHIFT);
    s->img.b[13] = (uint8_t) keep;
    s->st = (s->st & ~(S_PEND | S_SOFT)) | (hit ? S_PEND : 0u) | ((hit & 0x0Cu) ? S_SOFT : 0u);
}

static void flag_set4(ls3_t *s, uint32_t bit) {
    s->img.b[13] |= (uint8_t) bit;
    if (s->st & (bit << S_MASK_SHIFT)) {
        s->st |= S_PEND | S_SOFT;
    }
}
