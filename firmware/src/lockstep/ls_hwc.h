/* PicoCIA: plans each CIA write to a timer as lists of operations for ls_hwc_dma.h.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_HWC_H
#define TRL_LS_HWC_H
#include <stdint.h>

#define LS_HWC_ENG_ST         9u
#define LS_HWC_ENG_RISE       22u
#define LS_HWC_ENG_W0         27u
#define LS_HWC_ENG_TOP        26u
#define LS_HWC_ENG_HELD       31u
#define LS_HWC_I_MOV_ISR_OSR  0xA0C7u
#define LS_HWC_I_PULL_NB      0x8080u
#define LS_HWC_I_MOV_Y_OSR    0xA047u
#define LS_HWC_I_MOV_X_OSR    0xA027u
#define LS_HWC_I_MOV_OSR_ISR  0xA0E6u
#define LS_HWC_I_MOV_X_Y      0xA022u
#define LS_HWC_I_MOV_ISR_X    0xA0C1u
#define LS_HWC_I_MOV_ISR_Y    0xA0C2u
#define LS_HWC_I_MOV_X_NX     0xA029u
#define LS_HWC_I_MOV_X_NULL   0xA023u
#define LS_HWC_I_SET_PD_1     0xE081u
#define LS_HWC_I_MOV_OSR_NULL 0xA0E3u
#define LS_HWC_I_MOV_PD_OSR   0xA067u
#define LS_HWC_I_MOV_PD_NST   0xA06Du
#define LS_HWC_I_PUT0         0x8018u
/* Not `w0`: with phi2 still low the engine would take the same fall twice. */
#define LS_HWC_I_JMP_XDEC_W0 (0x0040u | LS_HWC_ENG_TOP)
#define LS_HWC_I_JMP_ST      (0x0000u | LS_HWC_ENG_ST)
#define LS_HWC_I_IRQ_SET_RUN 0xC014u
#define LS_HWC_I_IRQ_CLR_RUN 0xC054u
#define LS_HWC_CNTW_SM       3u

enum {
    LS_HWC_EXEC = 1,
    LS_HWC_TXF_LAT,
    LS_HWC_CONT_SET,
    LS_HWC_CONT_CLR,
    LS_HWC_LAT_LO,
    LS_HWC_LAT_HI,
    LS_HWC_PB,
    LS_HWC_LOADCHK,
    LS_HWC_OSCHK,
    LS_HWC_PULSE_OFF,
    LS_HWC_RND_PULSE,
    LS_HWC_RND_OSCHK,
    LS_HWC_BUSY_SET,
    LS_HWC_BUSYCHK,
    LS_HWC_BUSY_CLR,
    LS_HWC_RND_ON,
    LS_HWC_RND_OFF,
    LS_HWC_RND_STOP,
    LS_HWC_WATCH_ON,
    LS_HWC_WATCH_OFF,
    LS_HWC_RND_TAIL,
    LS_HWC_RND_MAP,
    LS_HWC_RND_FUNC,
    LS_HWC_GAP
};
/* A tainted $0D read adds the image's bits: clear once the lines show them all. */
static inline uint32_t ls_hwc_tnt_clear_ok(uint32_t taint, int32_t wr_d, uint32_t lines, uint32_t icr) {
    if (taint == 0u || wr_d <= 0) {
        return 0u;
    }
    return (icr & ~lines & 0x93u) == 0u ? 1u : 0u;
}
#define LS_HWC_OP(k, a) ((uint32_t) (k) << 24 | ((uint32_t) (a) & 0xFFFFFFu))
#define LS_HWC_KIND(op) ((op) >> 24)
#define LS_HWC_ARG(op)  ((op) & 0xFFFFFFu)
#define LS_HWC_SEQ_MAX  16u
typedef struct {
    uint32_t n;
    uint32_t op[LS_HWC_SEQ_MAX];
} ls_hwc_seq_t;
typedef struct {
    uint32_t t;
    uint32_t snap;
    uint32_t live;
    ls_hwc_seq_t pre, r1pre, r1, r2;
    ls_hwc_seq_t wpost;
    ls_hwc_seq_t rclr;
} ls_hwc_plan_t;

static inline void ls_hwc_add(ls_hwc_seq_t *s, uint32_t kind, uint32_t arg) {
    if (s->n < LS_HWC_SEQ_MAX) {
        s->op[s->n++] = LS_HWC_OP(kind, arg);
    }
}
static inline void ls_hwc_exec(ls_hwc_seq_t *s, uint32_t ins) {
    ls_hwc_add(s, LS_HWC_EXEC, ins);
}
static inline void ls_hwc_y(ls_hwc_seq_t *s, uint32_t x) {
    ls_hwc_exec(s, LS_HWC_I_MOV_ISR_OSR);
    ls_hwc_exec(s, LS_HWC_I_PULL_NB);
    if (x != 0u) {
        ls_hwc_exec(s, LS_HWC_I_MOV_X_OSR);
    }
    ls_hwc_exec(s, LS_HWC_I_MOV_Y_OSR);
    ls_hwc_exec(s, LS_HWC_I_MOV_OSR_ISR);
}
static inline void ls_hwc_pub(ls_hwc_seq_t *s) {
    ls_hwc_exec(s, LS_HWC_I_MOV_ISR_X);
    ls_hwc_exec(s, LS_HWC_I_PUT0);
}
static inline void ls_hwc_fl2_r2(ls_hwc_seq_t *s) {
    ls_hwc_exec(s, LS_HWC_I_MOV_ISR_Y);
    ls_hwc_exec(s, LS_HWC_I_PUT0);
    ls_hwc_add(s, LS_HWC_BUSY_CLR, 0u);
}
static inline void ls_hwc_xplus1(ls_hwc_seq_t *s) {
    ls_hwc_exec(s, LS_HWC_I_MOV_X_NX);
    ls_hwc_exec(s, LS_HWC_I_JMP_XDEC_W0);
    ls_hwc_exec(s, LS_HWC_I_MOV_X_NX);
}

#define LS_HWC_RND_WTOP 27u
#define LS_HWC_RND_WBOT 29u
#define LS_HWC_RB_BYTE  2u
#define LS_HWC_RB_ON    0x80u
#define LS_HWC_RB_CNT   0x08u
#define LS_HWC_RB_STOP  0x20u /* port B reads clear this byte's bits from pio1's flags */
static inline uint32_t ls_hwc_render_cap(uint32_t reg, uint32_t d) {
    return (d & 1u) != 0u && (((reg & 15u) == 15u && (d & 0x60u) != 0u) || ((reg & 15u) == 14u && (d & 0x20u) != 0u))
               ? 1u
               : 0u;
}

/* `cls`: 1 stopped, 2 running.  `q`: the write's cycle follows a reload. */
static inline void ls_hwc_plan0(uint32_t reg, uint32_t d, uint32_t cls, uint32_t q, ls_hwc_plan_t *p) {
    reg &= 15u;
    d &= 0xFFu;
    p->pre.n = p->r1pre.n = p->r1.n = p->r2.n = p->rclr.n = p->wpost.n = 0u;
    p->t = 2u;
    p->snap = 0u;
    p->live = 0u;
    if ((reg >= 4u && reg <= 7u) || reg == 14u || reg == 15u) {
        ls_hwc_add(&p->rclr, LS_HWC_BUSYCHK, 0u);
    }
    if (reg >= 4u && reg <= 7u) {
        const uint32_t hi = reg & 1u;
        p->t = (reg >> 1) & 1u;
        p->snap = 2u;
        ls_hwc_add(&p->pre, hi != 0u ? LS_HWC_LAT_HI : LS_HWC_LAT_LO, d);
        if (cls == 1u) {
            ls_hwc_y(&p->r1, q);
            if (q != 0u) {
                ls_hwc_pub(&p->r1);
            } else if (hi != 0u) {
                ls_hwc_exec(&p->r2, LS_HWC_I_MOV_X_Y);
                ls_hwc_pub(&p->r2);
            }
        } else {
            ls_hwc_y(&p->r1, q);
            ls_hwc_add(&p->r2, LS_HWC_OSCHK, 0u);
        }
        return;
    }
    if (reg != 14u && reg != 15u) {
        return;
    }
    const uint32_t t = reg - 14u;
    p->t = t;
    p->snap = 1u;
    const uint32_t start = d & 1u;
    const uint32_t load = (d >> 4) & 1u, one = (d >> 3) & 1u, pbon = (d >> 1) & 1u;
    const uint32_t outm = (d >> 2) & 1u;
    p->live = start == 0u ? 1u : 0u;
    /* PB6 or PB7 first: its EXEC must reach the idle engine before the next fall */
    ls_hwc_add(&p->r1pre, LS_HWC_PB, pbon == 0u ? 0u : (outm == 0u ? 1u : 2u));
    if (one != 0u) {
        ls_hwc_add(&p->pre, LS_HWC_CONT_CLR, 0u);
    } else {
        ls_hwc_add(&p->r1pre, LS_HWC_CONT_SET, 0u);
    }
    if (cls == 1u) {
        if (start != 0u) {
            ls_hwc_exec(&p->r1, LS_HWC_I_MOV_OSR_NULL);
            ls_hwc_exec(&p->r1, LS_HWC_I_MOV_PD_OSR);
            ls_hwc_xplus1(&p->r1);
            ls_hwc_exec(&p->r1, LS_HWC_I_IRQ_SET_RUN);
            if (load != 0u) {
                ls_hwc_fl2_r2(&p->r2);
                ls_hwc_add(&p->r2, LS_HWC_LOADCHK, 0u);
            }
        } else if (load != 0u) {
            ls_hwc_exec(&p->r1, LS_HWC_I_MOV_X_Y);
            ls_hwc_pub(&p->r1);
        }
        return;
    }
    if (start != 0u) {
        if (load != 0u) {
            ls_hwc_fl2_r2(&p->r2);
            ls_hwc_add(&p->r2, LS_HWC_LOADCHK, 0u);
        }
    } else if (load != 0u) {
        ls_hwc_exec(&p->r1, LS_HWC_I_IRQ_CLR_RUN);
        ls_hwc_exec(&p->r1, LS_HWC_I_MOV_X_Y);
        ls_hwc_pub(&p->r1);
    } else {
        ls_hwc_exec(&p->r1, LS_HWC_I_IRQ_CLR_RUN);
        ls_hwc_exec(&p->r1, LS_HWC_I_JMP_ST);
    }
}
#ifdef LS_HOST
#define LS_HWC_RND_FN static __attribute__((noinline, unused))
#else
#define LS_HWC_RND_FN static __attribute__((noinline, unused, section(".ls_sps_text")))
#endif
LS_HWC_RND_FN void ls_hwc_rnd_leaf2(uint32_t d, uint32_t cls, ls_hwc_plan_t *p) {
    p->r2.n = 0u;
    if (((d >> 4) & 1u) != 0u) {
        /* LOAD must take the latch now, not at Timer A's next underflow. */
        ls_hwc_exec(&p->r2, LS_HWC_I_MOV_X_Y);
        ls_hwc_xplus1(&p->r2);
        ls_hwc_pub(&p->r2);
        if (p->t == 1u && ((d >> 5) & 3u) == 3u) {
            ls_hwc_add(&p->r2, LS_HWC_RND_ON, 3u);
        }
        /* a one-shot that stopped in the write's own cycle: the watch would be too late */
        ls_hwc_add(&p->r2, LS_HWC_RND_OSCHK, 0u);
    } else if (cls == 2u && ((d >> 3) & 1u) == 0u) {
        /* one made continuous as it stopped has no watch */
        ls_hwc_add(&p->r2, LS_HWC_RND_OSCHK, 0u);
    }
}
LS_HWC_RND_FN void ls_hwc_rnd_leaf(uint32_t reg, uint32_t d, uint32_t cls, uint32_t q, ls_hwc_plan_t *p) {
    static ls_hwc_plan_t phi;
    ls_hwc_plan0(reg, d, cls, q, p);
    ls_hwc_plan0(reg, d & ~0x60u, cls, q, &phi);
    const uint32_t pbon = (d >> 1) & 1u, outm = (d >> 2) & 1u;
    p->r1.n = 0u;
    if (reg == 14u) {
        ls_hwc_add(&p->r1, LS_HWC_RND_ON, 1u);
        for (uint32_t i = 0u; i < phi.r1.n; i++) {
            ls_hwc_add(&p->r1, LS_HWC_KIND(phi.r1.op[i]), LS_HWC_ARG(phi.r1.op[i]));
        }
        ls_hwc_rnd_leaf2(d, cls, p);
        return;
    }
    ls_hwc_add(&p->r1, LS_HWC_RND_ON, ((d >> 5) & 3u) == 2u ? 0u : (d >> 5) & 3u);
    if (cls == 2u && pbon != 0u) {
        if (outm == 0u) {
            ls_hwc_add(&p->r1, LS_HWC_RND_PULSE, 0u);
        } else {
            ls_hwc_exec(&p->r1, LS_HWC_I_MOV_PD_OSR);
        }
    }
    for (uint32_t i = 0u; i < phi.r1.n; i++) {
        ls_hwc_add(&p->r1, LS_HWC_KIND(phi.r1.op[i]), LS_HWC_ARG(phi.r1.op[i]));
    }
    const uint32_t cnt = ((d >> 5) & 3u) == 1u ? 1u : 0u;
    ls_hwc_add(&p->r1, LS_HWC_RND_FUNC, (pbon == 0u ? 0u : (outm == 0u ? 1u : 2u)) | cnt << 2);
    /* here, because this list skips `r1pre` */
    const uint32_t one = (d >> 3) & 1u, gate = ((d >> 5) & 3u) == 3u ? 1u : 0u;
    if (one == 0u) {
        ls_hwc_add(&p->r1, LS_HWC_CONT_SET, 0u);
    }
    ls_hwc_add(&p->r1, LS_HWC_WATCH_ON, one | gate << 1);
    ls_hwc_rnd_leaf2(d, cls, p);
}
/* X = 0 is a reload owed, which must take the old latch, not the one being written. */
LS_HWC_RND_FN void ls_hwc_rnd_latch(ls_hwc_plan_t *p) {
    p->r1.n = p->r2.n = 0u;
    ls_hwc_exec(&p->r1, LS_HWC_I_JMP_ST);
    ls_hwc_add(&p->r1, LS_HWC_GAP, 0u);
    ls_hwc_xplus1(&p->r1);
    ls_hwc_pub(&p->r1);
    ls_hwc_y(&p->r1, 0u);
}
static inline uint32_t ls_hwc_nopre(const ls_hwc_plan_t *p) {
    return p->r1.n != 0u && p->t == 1u && LS_HWC_KIND(p->r1.op[0]) == LS_HWC_RND_ON ? 1u : 0u;
}
LS_HWC_RND_FN void ls_hwc_rnd_post(uint32_t reg, uint32_t d, ls_hwc_plan_t *p) {
    if (p->t >= 2u) {
        return;
    }
    if (reg == 15u) {
        if (ls_hwc_render_cap(reg, d) == 0u) {
            ls_hwc_add(&p->pre, LS_HWC_RND_OFF, 0u);
            ls_hwc_add(&p->wpost, LS_HWC_RND_TAIL, 0u);
        } else {
            const uint32_t pbon = (d >> 1) & 1u, outm = (d >> 2) & 1u;
            ls_hwc_add(&p->pre, LS_HWC_RND_MAP, pbon == 0u ? 0u : (outm == 0u ? 1u : 2u));
        }
    } else if (reg == 14u) {
        const uint32_t cnt = ls_hwc_render_cap(reg, d);
        ls_hwc_add(cnt != 0u ? &p->wpost : &p->pre, cnt != 0u ? LS_HWC_RND_FUNC : LS_HWC_RND_OFF, cnt << 2);
        ls_hwc_add(&p->wpost, LS_HWC_WATCH_ON, cnt & (d >> 3));
        const uint32_t pbon = (d >> 1) & 1u, outm = (d >> 2) & 1u;
        ls_hwc_add(&p->wpost, LS_HWC_RND_MAP, pbon == 0u ? 0u : (outm == 0u ? 1u : 2u));
    }
}
static inline void ls_hwc_planx(uint32_t reg, uint32_t d, uint32_t cls, uint32_t q, ls_hwc_plan_t *p) {
    reg &= 15u;
    d &= 0xFFu;
    if (ls_hwc_render_cap(reg, d) != 0u) {
        ls_hwc_rnd_leaf(reg, d, cls, q, p);
    } else {
        ls_hwc_plan0(reg, d, cls, q, p);
    }
    if (p->rclr.n != 0u) {
        ls_hwc_add(&p->pre, LS_HWC_BUSY_SET, 0u);
    }
    if (p->snap == 2u) {
        ls_hwc_add(&p->pre, LS_HWC_TXF_LAT, 0u);
    }
    ls_hwc_rnd_post(reg, d, p);
}
static inline void ls_hwc_plan(uint32_t reg, uint32_t d, ls_hwc_plan_t *p) {
    ls_hwc_planx(reg, d, 1u, 0u, p);
}
#endif
