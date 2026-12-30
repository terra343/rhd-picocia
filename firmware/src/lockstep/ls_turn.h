/* PicoCIA: Core 0's turn, the work for one capture word.  No bus edge waits on it.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_TURN_H
#define TRL_LS_TURN_H

#include <stdint.h>

#include "bus_pins.h"

#if !defined(LS_HW_HI_OE_SET) || !defined(LS_HW_HI_OE_CLR) || !defined(LS_HW_HI_OUT_CLR)
#error "define the LS_HW_* pin sink before including ls_turn.h"
#endif

#include "ls_shared.h"
#include "ls4_cia.c"

#ifndef LS_HWT_CMD
#error "define LS_HWT_CMD(L, t), the board's command of timer t's engine from the model (no host twin)"
#endif
#ifndef LS_HWB_CLEAN_TICK
#error "define LS_HWB_CLEAN_TICK(L), the owed CLEAN lines' raise (with its recheck)"
#endif
#if !defined(LS_HWT_CLEAN_SET) || !defined(LS_HWT_CLEAN_CLR)
#error "define LS_HWT_CLEAN_SET(L) and LS_HWT_CLEAN_CLR(), the CLEAN line's set (with its recheck) and clear"
#endif
#ifndef LS_HWB_ICR_TURN
#error "define LS_HWB_ICR_TURN(L), the reconcile owed when the model's ICR byte moves"
#endif
#if !defined(LS_TOD_LEVEL) || !defined(LS_TOD_WATCH)
#error "define LS_TOD_LEVEL() (TOD's pin now) and LS_TOD_WATCH(hi) (the TOD stamp's direction), TOD's edge check"
#endif

#define LS_CAP_BIT(pin)  ((uint32_t) (pin) - (uint32_t) CAP_IN_BASE)
#define LS_CAP_PHI2      (1u << LS_CAP_BIT(PIN_PHI2))
#define LS_CAP_D_SHIFT   LS_CAP_BIT(PIN_D0)
#define LS_CAP_RW        (1u << LS_CAP_BIT(PIN_RW))
#define LS_CAP_RS_SHIFT  LS_CAP_BIT(PIN_RS0)
#define LS_CAP_CS        (1u << LS_CAP_BIT(PIN_CS))
#define LS_CAP_CNT_BIT   LS_CAP_BIT(PIN_CNT)
#define LS_CAP_FLAG_BIT  LS_CAP_BIT(PIN_FLAG)
#define LS_CAP_SP_BIT    LS_CAP_BIT(PIN_SP)
#define LS_CAP_RES       (1u << LS_CAP_BIT(PIN_RES))
#define LS_AUX_TOD_SHIFT 0u
#define LS_AUX_TOD_HIGH  (1u << LS_AUX_TOD_SHIFT)

_Static_assert(PIN_CNT >= CAP_IN_BASE && PIN_CNT < CAP_IN_BASE + CAP_WIDTH && PIN_FLAG >= CAP_IN_BASE &&
                   PIN_FLAG < CAP_IN_BASE + CAP_WIDTH && PIN_SP >= CAP_IN_BASE && PIN_SP < CAP_IN_BASE + CAP_WIDTH,
               "CNT, /FLAG and SP must be in the capture word (the pin map)");
_Static_assert(PIN_TOD >= AUX_IN_BASE && PIN_TOD < AUX_IN_BASE + AUX_WIDTH, "TOD must be in GPIO1 .. 20 (the pin map)");
_Static_assert(PIN_PA0 + 8 <= 32 && PIN_PB0 + 8 <= 32, "the ports are in the low SIO bank");
_Static_assert(PIN_IRQ >= 32 && PIN_IRQ < 48 && PIN_CNT >= 32 && PIN_SP >= 32,
               "/IRQ, CNT and SP are in the high SIO bank");
_Static_assert(BUS_IRQ_GATE_ACTIVE_HIGH == 1, "GPIO39 HIGH turns the 2N7002 on: /IRQ low");

#define LS_CNT_HI (1u << (PIN_CNT - 32))
#define LS_SP_HI  (1u << (PIN_SP - 32))

#define LS_COLD __attribute__((noinline, cold))
static uint32_t ls_sp_line(ls_loop_t *L, uint32_t d, uint32_t want);
static void ls_sp_guarded(ls_loop_t *L, uint32_t d, uint32_t want);
static void ls_sp_release(ls_loop_t *L);
static void ls_sp_rise(ls_loop_t *L, uint32_t m);
#define LS_RS_TC_NEXT(L) ((L)->o_last_tc + (L)->o_ahead)
static void LS_COLD ls_reset_enter(ls_loop_t *L) {
    ls_sh.rs_c1lat = 0u;
    L->icr_hist = 0u;
    L->sp_hold = 0u;
    ls4_init(&ls_sh.s);
    /* only CNT and SP: pio2 has /IRQ, and the DMA programs the port pads */
    LS_HW_HI_OUT_CLR(LS_CNT_HI | LS_SP_HI);
    LS_HW_HI_OE_CLR(LS_CNT_HI | LS_SP_HI);
    ls_sh.rs_cnt_sio = 0u;
    ls_hwc_ser_reset();
    /* main() sets the engines up at boot */
    if (L->hwt_live != 0u) {
        LS_HWT_CLEAN_CLR(L);
        LS_HWT_CMD(L, 0u);
        LS_HWT_CMD(L, 1u);
    }
}

static inline void ls_loop_init(ls_loop_t *L) {
    *L = (ls_loop_t) {0};
    ls_reset_enter(L);
    L->prev_main = ~0u;
    L->prev_lv = LS_LV_ALL;
    L->prev_aux = LS_AUX_TOD_HIGH;
}

static uint32_t LS_COLD ls_hwt_tod_slow(ls_loop_t *L, uint32_t s) {
    if (L->hwt_tod_lv != 0u) {
        L->hwt_tod_lv = 0u;
        return 0u;
    }
    if (!ls_tod_due(&ls_tod_q, s, L->o_last_tc + L->o_ahead, LS_CAP_XFERS / 2u)) {
        return 0u;
    }
    L->hwt_tod_seen = s;
    const uint32_t q = ls_tod_qualify(&ls_tod_q, LS_TOD_LEVEL());
    if (q == LS_TODQ_DROP) {
        return 0u;
    }
    LS_TOD_WATCH(ls_tod_q.hi);
    if (q == LS_TODQ_FALL) {
        return 0u;
    }
    L->hwt_tod_lv = LS_AUX_TOD_HIGH;
    return LS_AUX_TOD_HIGH;
}
#ifndef LS_HOST
#define LS_LDRD(lo, hi, base, off)  \
    __asm__("ldrd %0, %1, [%2, %3]" \
            : "=r"(lo), "=r"(hi)    \
            : "r"(base), "i"(off), "m"(*(const uint64_t *) ((const uint8_t *) (base) + (off))))
#else
#define LS_LDRD(lo, hi, base, off)                                      \
    ((lo) = ((const uint32_t *) ((const uint8_t *) (base) + (off)))[0], \
     (hi) = ((const uint32_t *) ((const uint8_t *) (base) + (off)))[1])
#endif
_Static_assert(offsetof(ls_loop_t, hwt_tod_lv) == offsetof(ls_loop_t, hwt_tod_seen) + 4u, "one LDRD");
_Static_assert(offsetof(ls_loop_t, hwb_owed) == offsetof(ls_loop_t, hwb_icr_seen) + 4u, "one LDRD");
_Static_assert(offsetof(ls_loop_t, hwb_icr_seen) < 1020u && offsetof(ls_loop_t, hwt_tod_seen) < 1020u, "LDRD's offset");
static inline uint32_t ls_hwt_aux(ls_loop_t *L) {
    const uint32_t s = ls_sh.hwt_tod;
    uint32_t seen, lv;
    LS_LDRD(seen, lv, L, offsetof(ls_loop_t, hwt_tod_seen));
    if (__builtin_expect(((s ^ seen) | lv) != 0u, 0)) {
        return ls_hwt_tod_slow(L, s);
    }
    return 0u;
}

/* 1: the read showed every flag, so read4() can clear them. */
static uint32_t LS_COLD ls_read_mismatch(ls_loop_t *L, uint32_t d, uint32_t want) {
    /* served by the line arm */
    const uint32_t widx = (L->now + L->wskew) & 0xFFFu;
    if (ls_sh.rs_tag[widx & 15u] == (widx | 0x4000u)) {
        return ls_sp_line(L, d, want);
    }
    const uint32_t h = L->icr_hist;
    const uint32_t held = want | h | (h >> 8) | (h >> 16) | (h >> 24);
    L->icr_hist = (h << 8) | want;
    if ((d & ~held & 0x9Fu) != 0u) {
        return 1u;
    }
    guard4(&ls_sh.s, d);
    ls_sp_guarded(L, d, want);
    return 0u;
}

static inline void ls_turn_read(ls_loop_t *L, uint32_t rs, uint32_t d) {
    if (rs == 0x0Du) {
        const uint32_t want = LS_STEP_IMG(&ls_sh.s)[13];
        if (__builtin_expect(d != want, 0) && ls_read_mismatch(L, d, want) == 0u) {
            return;
        }
        L->icr_hist = (L->icr_hist << 8) | d;
    }
    read4(&ls_sh.s, rs);
}

#define LS_CAP_PINS ((1u << LS_CAP_CNT_BIT) | (1u << LS_CAP_FLAG_BIT) | (1u << LS_CAP_SP_BIT))

static inline uint32_t ls_pin_levels(uint32_t m, uint32_t aux) {
    return ((m >> LS_CAP_CNT_BIT) & 1u) | (((m >> LS_CAP_FLAG_BIT) & 1u) << 1) | (((m >> LS_CAP_SP_BIT) & 1u) << 2) |
           (((aux >> LS_AUX_TOD_SHIFT) & 1u) << 3);
}

static void ls_sp_fix8(uint32_t base);
static void LS_COLD ls_pins_moved(ls_loop_t *L, uint32_t m, uint32_t aux) {
    /* the 6526 shows a serial byte's flag late, so its eighth rise is held back */
    const uint32_t armed = (((ls_sh.s.ser >> R_IN_COUNT) & 0xFu) == 7u) ? 1u : 0u;
    const uint32_t out = ((LS_STEP_IMG(&ls_sh.s)[14] & 0x40u) != 0u) ? 1u : 0u;
    const uint32_t h0 = L->sp_hold;
    const uint32_t lv = ls_sp_hold_levels(&L->sp_hold, ls_pin_levels(m, aux), L->prev_lv, armed & (out ^ 1u), out);
    if (h0 == 0u && (L->sp_hold & 0xFu) == (uint32_t) LS_SP_IN_DELAY) {
        ls_sp_fix8(L->now + L->wskew);
    }
    const uint32_t pch = lv ^ L->prev_lv;
    L->prev_lv = lv;
    L->prev_aux = aux;
    if (pch != 0u) {
        pins4_impl(&ls_sh.s, lv, pch);
        if ((pch & lv & LS_LV_CNT) != 0u) {
            ls_sp_rise(L, m);
        }
    }
}

static void LS_COLD ls_res_lines(void) {
    for (uint32_t sm = LS_ASS_SM_C; sm <= LS_ASS_SM_B; sm++) {
        pio_sm_exec(pio2, sm, pio_encode_mov(pio_pc, pio_osr) | pio_encode_sideset_opt(1u, 0u));
    }
    ls_w5_res_gate();
    pio2->irq = 1u << LS_W0D_FLAG; /* leave no asserter waiting on a $0D write's program */
}

static void LS_COLD ls_release(ls_loop_t *L, uint32_t m, uint32_t aux) {
    ls_res_lines();
    const uint32_t lv = ls_pin_levels(m, aux);
    L->prev_lv = (LS_LV_ALL & ~LS_LV_FLAG) | (lv & LS_LV_FLAG);
    ls_pins_moved(L, m, aux);
    ls_sp_release(L);
}

#define LS_OUT_BEHIND 8u

static inline void ls_out_before(ls_loop_t *L, uint32_t pending) {
    L->o_ahead = pending - 1u;
}
static inline uint32_t ls_out_unmasks(uint32_t m) {
    return (m & (0x88u << LS_CAP_D_SHIFT)) == (0x08u << LS_CAP_D_SHIFT) ? 1u : 0u;
}
static inline uint32_t ls_out_releases(uint32_t m) {
    return ((m & LS_CAP_RES) == 0u || ((m & LS_CAP_CS) == 0u && ((m >> LS_CAP_RS_SHIFT) & 0x0Fu) == 0x0Du &&
                                       ((m & LS_CAP_RW) != 0u || ls_out_unmasks(m) != 0u)))
               ? 1u
               : 0u;
}

/* Output mode sets the serial flag early: a mask cleared before its real cycle takes the interrupt back. */
static inline void ls_sp_unmask(ls_loop_t *L, ls_step_t *x, uint32_t m) {
    const uint32_t due = ls_sh.rs_due_sp;
    if (((m >> LS_CAP_RS_SHIFT) & 0x0Fu) == 0x0Du && ls_out_unmasks(m) != 0u && (LS_STEP_IMG(x)[13] & 0x1Fu) == 0x08u &&
        due != 0u && ls_sp_due(due, LS_RS_TC_NEXT(L) + 1u) == 0u) {
        LS_STEP_IMG(x)[13] = 0x08u;
        x->st &= ~(S_PEND | S_SOFT);
    }
}

static inline void ls_turn(ls_loop_t *L, uint32_t m) {
    ls_step_t *const x = &ls_sh.s;
    const uint32_t chm = m ^ L->prev_main;
    L->prev_main = m;
    const uint32_t aux = ls_hwt_aux(L);
    if (__builtin_expect(((~m | chm) & LS_CAP_RES) != 0u, 0)) {
        if ((m & LS_CAP_RES) == 0u) {
            if (chm & LS_CAP_RES) {
                ls_reset_enter(L);
                ls_res_lines();
            }
            LS_CON(L->sample_faults += (m & LS_CAP_PHI2) != 0u ? 1u : 0u;)
            L->wskew++;
            return;
        }
        ls_release(L, m, aux);
    } else if (__builtin_expect(((chm & LS_CAP_PINS) | ((aux ^ L->prev_aux) & LS_AUX_TOD_HIGH) | L->sp_hold) != 0u,
                                0)) {
        ls_pins_moved(L, m, aux);
    }

    const uint32_t now = L->now;
    const uint32_t due = ls_sh.rs_due_sp;
    if (__builtin_expect(due != 0u && (LS_STEP_IMG(x)[13] & 0x08u) == 0u, 0)) {
        /* early in output mode, for time to pull /IRQ */
        const uint32_t lead = (LS_STEP_IMG(x)[14] & 0x40u) != 0u ? LS_SP_OUT_LEAD : 0u;
        if (ls_sp_due(due + lead, LS_RS_TC_NEXT(L) + 1u) != 0u) {
            flag_set4(x, 0x08u);
        }
    }
    uint32_t rs_pub = 0u;
    uint32_t hwt_w = 0u;
    if ((m & LS_CAP_CS) == 0u) {
        const uint32_t rs = (m >> LS_CAP_RS_SHIFT) & 0x0Fu;
        const uint32_t d = (m >> LS_CAP_D_SHIFT) & 0xFFu;
        if (m & LS_CAP_RW) {
            ls_turn_read(L, rs, d);
        } else {
            hwt_w = 1u;
            ls_ddrg.b[rs] = (uint8_t) d;
            ls_sp_unmask(L, x, m);
            write4(x, rs, d, L->o_idx);
            rs_pub = ((0x4030u >> rs) & 1u) | (((0x80C0u >> rs) & 1u) << 1);
        }
    }
    if (idle4(x, now) == 0u) {
        step4(x, now);
    }

    L->now = now + 1u;
    LS_CON(L->sample_faults += (m & LS_CAP_PHI2) != 0u ? 1u : 0u;)
    if (__builtin_expect(rs_pub != 0u, 0)) {
        if (rs_pub & 1u) {
            ls_sh.rs_cnt_sio = (LS_STEP_IMG(x)[14] >> 6) & 1u;
        }
        LS_HWT_CMD(L, rs_pub >> 1);
    }
    uint32_t icr_seen, owed;
    LS_LDRD(icr_seen, owed, L, offsetof(ls_loop_t, hwb_icr_seen));
    if (__builtin_expect(LS_STEP_IMG(x)[13] != icr_seen, 0)) {
        LS_HWB_ICR_TURN(L);
        owed = L->hwb_owed;
    }
    if (hwt_w != 0u) {
        LS_HWT_CLEAN_SET(L);
    } else if (__builtin_expect(owed != 0u, 0)) {
        if (L->o_ahead == 0u || ++L->hwb_skip >= LS_HWB_AGE) {
            L->hwb_skip = 0u;
            LS_HWB_CLEAN_TICK(L);
        }
    }
}

#endif
