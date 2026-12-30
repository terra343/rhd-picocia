/* PicoCIA: builds the DMA programs that carry out CIA writes, from ls_hwc.h's plans, at Core 1's boot.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_HWC_DMA_H
#define TRL_LS_HWC_DMA_H
#include <string.h>
#include <hardware/dma.h>
#include <hardware/pio.h>
#include <hardware/structs/io_bank0.h>
#include <hardware/structs/pwm.h>
#include "ls_hwc.h"
#include <hardware/structs/pads_bank0.h>
#ifdef LS_HOST
#define HWC_SECTION(name)
#define HWC_NOIPA __attribute__((noinline))
#define HWC_P(a)  (LS_HOST_HI | (uintptr_t) (a))
#define HWC_OS
#else
#define HWC_SECTION(name) __attribute__((section(name)))
#define HWC_NOIPA         __attribute__((noipa))
#define HWC_P(a)          ((uintptr_t) (a))
#define HWC_OS            __attribute__((optimize("Os")))
#endif
void ls_f4_res_wait(uint64_t us);

#define HWC_POOL_WORDS (40u * 1024u)
#define HWC_JT_N       88u
#define HWC_MEMO_N     256u

typedef struct {
    uint32_t ld, ex, paced;
} hwc_prog_t;

static uint32_t __attribute__((aligned(16))) hwc_pool[HWC_POOL_WORDS];
static inline uint32_t hwc_a(const volatile void *p);
typedef struct {
    uint32_t dat[16][16][4];
    uint32_t ctl2[2][64];
    uint32_t gap0[128]; /* keeps c 1 KB-aligned */
    uint32_t c[4][16][4];
    uint8_t pg[256];
    uint32_t tw, s;
    uint32_t pad, mis, lw;
    uint32_t list[4], blk[5];
} hwc_pt_t;
_Static_assert(__builtin_offsetof(hwc_pt_t, ctl2) == 4096u && __builtin_offsetof(hwc_pt_t, c) == 5120u &&
                   __builtin_offsetof(hwc_pt_t, pg) == 6144u,
               "the ports' struct's alignments");
#define HWC_PT_BASE   ((hwc_a(&hwc_pool[HWC_POOL_WORDS]) - (uint32_t) sizeof(hwc_pt_t)) & ~0xFFFu)
#define HWC_PT        ((hwc_pt_t *) HWC_P(HWC_PT_BASE))
#define HWC_PT_SW     ((HWC_PT_BASE - hwc_a(hwc_pool)) / 4u)
#define HWC_PT_SN     ((hwc_a(&hwc_pool[HWC_POOL_WORDS]) - HWC_PT_BASE) / 4u)
#define ls_hwc_ctl2   (HWC_PT->ctl2)
#define hwc_pt_dat    (HWC_PT->dat)
#define hwc_pt_c      (HWC_PT->c)
#define hwc_pt_pg     (HWC_PT->pg)
#define hwc_pt_tw     (HWC_PT->tw)
#define hwc_pt_s      (HWC_PT->s)
#define hwc_pt_pad    (HWC_PT->pad)
#define ls_hwc_pt_mis (HWC_PT->mis)
#define hwc_pt_list   (HWC_PT->list)
#define hwc_pt_blk    (HWC_PT->blk)
static uint32_t hwc_blk_n;
static uint32_t hwc_k_lo;
static uint32_t __attribute__((aligned(256))) hwc_jt[HWC_JT_N][64];
static uint32_t hwc_jt_n;
static uint8_t __attribute__((aligned(256))) hwc_k8[256];
static uint32_t hwc_eb_exec[3], hwc_ea_exec[2];
#define HWC_RBA(t) (hwc_a(&ls_sh.hwc_rb) + LS_HWC_RB_BYTE + ((t) ^ 1u))
static uint32_t __attribute__((aligned(16))) hwc_idle[24];
#define hwc_slotb (&hwc_idle[8])
static uint32_t hwc_idle_l, hwc_idle_j, hwc_idle_os;
/* 64 KB-aligned: a flag's byte in the address picks the page.  hwc_ser_row: [0] no underflow, [1] one, [2] with a byte
 * waiting, [3] a byte's end, [4] queueing, [5] the idle rise's end, [6] after a $0C write, [7], [8] the usual values. */
static uint32_t *hwc_lk;
#define HWC_LK_N     132u
#define hwc_ser_row  (&hwc_lk[63])
#define hwc_ser_q    (hwc_ser_row[4])
#define hwc_idle_end (&hwc_ser_row[5])
/* bit 0: a one-shot's watch, bit 1: the CNT gate */
static uint32_t hwc_rnd_idle[4][4];
#define HWC_LK_GATE  1u /* and 128 on: CNT low, high */
#define HWC_CNT_HIGH IO_BANK0_GPIO0_STATUS_INFROMPAD_BITS
#define HWC_RND_TEXT HWC_SECTION(".ls_sps_text") __attribute__((noinline))
static volatile uint32_t hwc_snap_irq, hwc_zero, hwc_sink;
static uint32_t hwc_rt, hwc_rt_prog[6][128];
static uint32_t hwc_rt_rsl[2][128];
static volatile uint32_t hwc_snap5[5];
/* Adjacent, so that one block sets both. */
volatile uint32_t ls_hwc_rsl[2];
#define ls_hwc_r1pre (ls_hwc_rsl[1])
static uint32_t hwc_tail_list;
#define HWC_RX(t) (hwc_a(&hwc_snap5[0]) + 16u * (t))
ls_ddrg_t HWC_SECTION(".scratch_y.ls_ddrg") __attribute__((used)) ls_ddrg;
uint32_t ls_hwc_r_idle;
static uint32_t hwc_failed;
typedef struct {
    /* to hwc_ser_row[1], `full` to [3] */
    uint32_t armed[8], off[8], queued[4], full[2], ended[3], begun[3];
    uint32_t end, fast, gap;
    uint32_t kidle;
    uint32_t tail;
    /* the ends of a CRA write, bit 6 clear or set, and a Timer A latch write: now, in input, in output */
    uint32_t next[3], in[3], out[3];
} hwc_ser_t;
static hwc_ser_t hwc_ser;
static struct {
    uint32_t addr, n, hash;
} hwc_memo[HWC_MEMO_N];
static uint32_t hwc_memo_n;
static uint32_t hwc_tmp[4u * 48u];
static uint32_t hwc_tmp_n;
static hwc_prog_t hwc_w, hwc_r;
#define HWC_PG_N 2u
static const uint8_t hwc_pg_b3[HWC_PG_N] = {0x00u, 0xFFu};
static uint32_t hwc_win;
#define HWC_RV_N   (HWC_PG_N + 3u)
#define HWC_LK_W   ((hwc_a(hwc_lk) - hwc_a(hwc_pool)) / 4u)
#define HWC_PT_L_N 1024u
#define HWC_RV_W(i) \
    ((i) < HWC_PG_N ? hwc_pg_w[i] : (i) == HWC_PG_N ? HWC_PT->lw : (i) == HWC_PG_N + 1u ? HWC_LK_W : HWC_PT_SW)
#define HWC_RV_END(i) \
    (HWC_RV_W(i) + ((i) < HWC_PG_N ? 64u : (i) == HWC_PG_N ? HWC_PT_L_N : (i) == HWC_PG_N + 1u ? HWC_LK_N : HWC_PT_SN))
static uint32_t hwc_pg_w[HWC_PG_N];
static uint32_t hwc_rsv_a;
static uint32_t hwc_pg_hit(uint32_t w, uint32_t n) {
    for (uint32_t i = 0u; i < HWC_RV_N; i++) {
        if (w < HWC_RV_END(i) && HWC_RV_W(i) < w + n) {
            return i;
        }
    }
    return HWC_RV_N;
}
static uint32_t hwc_place(uint32_t n) {
    for (uint32_t i = hwc_pg_hit(hwc_blk_n, n); i < HWC_RV_N; i = hwc_pg_hit(hwc_blk_n, n)) {
        hwc_blk_n = HWC_RV_END(i);
    }
    return hwc_blk_n;
}
static inline uint32_t hwc_a(const volatile void *p) {
    return (uint32_t) (uintptr_t) p;
}
static uint32_t hwc_rsv(uint32_t n) {
    hwc_tmp_n = 0u;
    hwc_rsv_a = hwc_a(&hwc_pool[hwc_place(n)]);
    return hwc_rsv_a;
}
static uint32_t hwc_ctrl(uint32_t ex, uint32_t chain, enum dma_channel_transfer_size sz, bool rinc) {
    dma_channel_config c = dma_channel_get_default_config(ex);
    channel_config_set_transfer_data_size(&c, sz);
    channel_config_set_read_increment(&c, rinc);
    channel_config_set_write_increment(&c, false);
    channel_config_set_chain_to(&c, chain);
    channel_config_set_irq_quiet(&c, true);
    channel_config_set_high_priority(&c, true);
    return channel_config_get_ctrl_value(&c);
}
static uint32_t hwc_ctrl_n(uint32_t ex, uint32_t chain) {
    dma_channel_config c;
    c.ctrl = hwc_ctrl(ex, chain, DMA_SIZE_32, true);
    channel_config_set_write_increment(&c, true);
    return channel_config_get_ctrl_value(&c);
}
static uint32_t hwc_k(uint32_t v) {
    for (uint32_t i = hwc_k_lo; i < HWC_POOL_WORDS; i++) {
        if (hwc_pool[i] == v && hwc_pg_hit(i, 1u) == HWC_RV_N) {
            return hwc_a(&hwc_pool[i]);
        }
    }
    for (uint32_t i = hwc_pg_hit(hwc_k_lo - 1u, 1u); i < HWC_RV_N; i = hwc_pg_hit(hwc_k_lo - 1u, 1u)) {
        hwc_k_lo = HWC_RV_W(i);
    }
    if (hwc_k_lo <= hwc_blk_n + 4u) {
        hwc_failed = 1u;
        return hwc_a(&hwc_zero);
    }
    hwc_pool[--hwc_k_lo] = v;
    return hwc_a(&hwc_pool[hwc_k_lo]);
}
static uint32_t hwc_kn(const uint32_t *v, uint32_t n);
static uint32_t hwc_k2(uint32_t a, uint32_t b) {
    for (uint32_t i = hwc_k_lo; i + 1u < HWC_POOL_WORDS; i++) {
        if (hwc_pool[i] == a && hwc_pool[i + 1u] == b && hwc_pg_hit(i, 2u) == HWC_RV_N) {
            return hwc_a(&hwc_pool[i]);
        }
    }
    const uint32_t v[2] = {a, b};
    return hwc_kn(v, 2u);
}
static uint32_t hwc_kn(const uint32_t *v, uint32_t n) {
    for (uint32_t i = hwc_k_lo; i + n <= HWC_POOL_WORDS; i++) {
        uint32_t k = 0u;
        while (k < n && hwc_pool[i + k] == v[k]) {
            k++;
        }
        if (k == n && hwc_pg_hit(i, n) == HWC_RV_N) {
            return hwc_a(&hwc_pool[i]);
        }
    }
    for (uint32_t i = hwc_pg_hit(hwc_k_lo - n, n); hwc_k_lo >= n && i < HWC_RV_N; i = hwc_pg_hit(hwc_k_lo - n, n)) {
        hwc_k_lo = HWC_RV_W(i);
    }
    if (hwc_k_lo < hwc_blk_n + n + 4u) {
        hwc_failed = 1u;
        return hwc_a(&hwc_zero);
    }
    hwc_k_lo -= n;
    for (uint32_t i = 0u; i < n; i++) {
        hwc_pool[hwc_k_lo + i] = v[i];
    }
    return hwc_a(&hwc_pool[hwc_k_lo]);
}
uint32_t ls_w5_f4dst[8], ls_w5_f4n;
volatile uint32_t ls_w5_rel = 1u << LS_W0D_FLAG;
static uint32_t hwc_w5_list[16];
static void hwc_w5_lists(void);
static void hwc_w5_end(uint32_t d);
static void hwc_w5_free(void);
static void hwc_tb(uint32_t ctrl, uint32_t rd, uint32_t wr, uint32_t n) {
    if (hwc_tmp_n + 4u > sizeof hwc_tmp / sizeof hwc_tmp[0]) {
        hwc_failed = 1u;
        return;
    }
    hwc_tmp[hwc_tmp_n++] = ctrl;
    hwc_tmp[hwc_tmp_n++] = rd;
    hwc_tmp[hwc_tmp_n++] = wr;
    hwc_tmp[hwc_tmp_n++] = n;
}
static void hwc_c32(const hwc_prog_t *P, uint32_t rd, uint32_t wr) {
    hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, false), rd, wr, 1u);
}
static void hwc_c8(const hwc_prog_t *P, uint32_t rd, uint32_t wr) {
    hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_8, false), rd, wr, 1u);
}
static void hwc_jump(const hwc_prog_t *P, uint32_t list) {
    hwc_c32(P, hwc_k(list), hwc_a(&dma_hw->ch[P->ld].read_addr));
}
static void hwc_via(const hwc_prog_t *P, const uint32_t *cell) {
    hwc_c32(P, hwc_a(cell), hwc_a(&dma_hw->ch[P->ld].read_addr));
}
static void hwc_end(const hwc_prog_t *P) {
    hwc_tb(hwc_ctrl(P->ex, P->paced, DMA_SIZE_32, false), hwc_a(&hwc_zero), hwc_a(&hwc_sink), 1u);
}
static void hwc_term(const hwc_prog_t *P) {
    if (hwc_tmp_n == 0u || hwc_tmp[hwc_tmp_n - 2u] == hwc_a(&dma_hw->ch[P->ld].read_addr)) {
        hwc_end(P);
        return;
    }
    uint32_t *const c = &hwc_tmp[hwc_tmp_n - 4u];
    *c = (*c & ~DMA_CH0_CTRL_TRIG_CHAIN_TO_BITS) | P->paced << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB;
}
static uint32_t hwc_ser_go;
/* The end of the lists after a write: [0] now, [1] and [2] with serial output off and on. */
static uint32_t hwc_bc_go[3];
/* What follows a first rise: as above, or the CNT look. */
static uint32_t hwc_tail_go[3], hwc_gate_go[3];
static uint32_t hwc_commit(int memo) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0u; i < hwc_tmp_n; i++) {
        h = (h ^ hwc_tmp[i]) * 16777619u;
    }
    if (memo) {
        for (uint32_t i = 0u; i < hwc_memo_n; i++) {
            if (hwc_memo[i].hash == h && hwc_memo[i].n == hwc_tmp_n &&
                memcmp(&hwc_pool[(hwc_memo[i].addr - hwc_a(hwc_pool)) / 4u], hwc_tmp, 4u * hwc_tmp_n) == 0) {
                hwc_tmp_n = 0u;
                return hwc_memo[i].addr;
            }
        }
    }
    (void) hwc_place(hwc_tmp_n);
    const uint32_t rsv = hwc_rsv_a;
    hwc_rsv_a = 0u;
    if (hwc_blk_n + hwc_tmp_n + 4u > hwc_k_lo) {
        hwc_failed = 1u;
        hwc_tmp_n = 0u;
        return hwc_a(hwc_pool);
    }
    const uint32_t a = hwc_a(&hwc_pool[hwc_blk_n]);
    if (rsv != 0u && rsv != a) {
        hwc_failed = 1u;
    }
    memcpy(&hwc_pool[hwc_blk_n], hwc_tmp, 4u * hwc_tmp_n);
    hwc_blk_n += hwc_tmp_n;
    if (memo && hwc_memo_n < HWC_MEMO_N) {
        hwc_memo[hwc_memo_n].addr = a;
        hwc_memo[hwc_memo_n].n = hwc_tmp_n;
        hwc_memo[hwc_memo_n].hash = h;
        hwc_memo_n++;
    }
    hwc_tmp_n = 0u;
    return a;
}
/* `src`: pio1's INTS1 or its copy.  Byte 1 holds the run flags alone, 0x10 and 0x20. */
static uint32_t hwc_decide(const hwc_prog_t *P, uint32_t t, uint32_t src, const uint32_t *child) {
    if (hwc_jt_n >= HWC_JT_N || hwc_blk_n + 8u + 4u > hwc_k_lo) {
        hwc_failed = 1u;
        return child[0];
    }
    uint32_t *const jt = hwc_jt[hwc_jt_n++];
    for (uint32_t i = 0u; i < 4u; i++) {
        jt[4u * i] = child[(i >> t) & 1u];
    }
    hwc_c8(P, src + 1u, hwc_rsv(8u) + 16u + 4u);
    hwc_c32(P, hwc_a(jt), hwc_a(&dma_hw->ch[P->ld].read_addr));
    return hwc_commit(0);
}
/* INMODE 11: Timer A's underflow counts if CNT was high two cycles before it (measured on a 6526).  Engine B's
 * switch comes first: it must be set by the next fall. */
static void HWC_RND_TEXT hwc_gate_look(const hwc_prog_t *P, uint32_t i, uint32_t base) {
    hwc_c8(P, hwc_a(&ls_sh.hwc_cnt[i]) + 2u, base + 4u * hwc_tmp_n + 16u + 5u);
    hwc_c32(P, hwc_a(&hwc_lk[HWC_LK_GATE]), hwc_a(&pio1->sm[1].execctrl));
    hwc_c32(P, hwc_a(&io_bank0_hw->io[PIN_CNT].status), hwc_a(&ls_sh.hwc_cnt[1]));
}
static uint32_t hwc_pinctrl_p(uint32_t a) {
    return ls_hwc_pinctrl[1][a] | (a == 1u ? 1u << PIO_SM0_PINCTRL_OUT_COUNT_LSB : 0u);
}
/* A plain CRB write's end: [1] undoes a render, [2] is the one in use. */
static uint32_t hwc_rnd_end[3];
static void hwc_ops(const hwc_prog_t *P, uint32_t t, const ls_hwc_seq_t *q) {
    uint32_t burst[LS_HWC_SEQ_MAX], nb = 0u;
    if (q->n >= LS_HWC_SEQ_MAX) {
        hwc_failed = 1u;
    }
    const uint32_t instr = hwc_a(&pio1->sm[t].instr);
    for (uint32_t i = 0u; i <= q->n; i++) {
        const uint32_t op = i < q->n ? q->op[i] : 0u;
        const uint32_t kind = LS_HWC_KIND(op), a = LS_HWC_ARG(op);
        if (kind == LS_HWC_EXEC) {
            burst[nb++] = a;
            continue;
        }
        if (nb != 0u) {
            hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, true), hwc_kn(burst, nb), instr, nb);
            nb = 0u;
        }
        switch (kind) {
            case 0u:
            case LS_HWC_GAP:
                break;
            case LS_HWC_TXF_LAT:
                hwc_c32(P, hwc_a(&ls_sh.hwc_lat32[t]), hwc_a(&pio1->txf[t]));
                break;
            case LS_HWC_CONT_SET:
                hwc_c32(P, hwc_k(LS_HWB_A_INV << t), hwc_a(&pwm_hw->slice[LS_HWB_SLICE].csr) + REG_ALIAS_SET_BITS);
                break;
            case LS_HWC_CONT_CLR:
                hwc_c32(P, hwc_k(LS_HWB_A_INV << t), hwc_a(&pwm_hw->slice[LS_HWB_SLICE].csr) + REG_ALIAS_CLR_BITS);
                break;
            case LS_HWC_LAT_LO:
            case LS_HWC_LAT_HI:
                if (hwc_rt == 0u) {
                    hwc_c8(P, hwc_a(&hwc_k8[a & 0xFFu]),
                           hwc_a(&ls_sh.hwc_lat32[t]) + (kind == LS_HWC_LAT_HI ? 1u : 0u));
                }
                break;
            case LS_HWC_PB: {
                if (t == 1u) {
                    hwc_c32(P, hwc_k(ls_hwc_pinctrl[1][a]), hwc_a(&pio1->sm[1].pinctrl));
                }
                if (a != 0u) {
                    const uint32_t ins = a == 2u ? LS_HWC_I_MOV_PD_OSR : LS_HWC_I_SET_PD_1;
                    hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, true), hwc_kn(&ins, 1u), instr, 1u);
                }
                hwc_c32(P, a == 0u ? hwc_a(&ls_hwc_ctl2[0][t]) : hwc_k((uint32_t) GPIO_FUNC_PIO1),
                        hwc_a(&io_bank0_hw->io[PIN_PB0 + 6u + t].ctrl));
                break;
            }
            case LS_HWC_BUSY_SET:
                hwc_c32(P, hwc_k(ls_busy_bits()), hwc_a(&io_bank0_hw->io[LS_HWB_MSD].ctrl) + REG_ALIAS_SET_BITS);
                break;
            case LS_HWC_BUSY_CLR:
                hwc_c32(P, hwc_k(ls_busy_bits()), hwc_a(&io_bank0_hw->io[LS_HWB_MSD].ctrl) + REG_ALIAS_CLR_BITS);
                break;
            case LS_HWC_RND_MAP:
                hwc_c32(P, hwc_k(ls_hwc_pinctrl[t][a]), hwc_a(&pio1->sm[t].pinctrl));
                if (t == 1u) {
                    hwc_c32(P, hwc_a(&hwc_rnd_end[1]), hwc_a(&hwc_rnd_end[2]));
                    if (a != 0u) {
                        hwc_c32(P, hwc_k(hwc_pinctrl_p(a)), hwc_a(&pio1->sm[LS_ENG_SM_P].pinctrl));
                    }
                }
                break;
            case LS_HWC_PULSE_OFF:
                hwc_c32(P, hwc_k(ls_hwc_pinctrl[1][0]), hwc_a(&pio1->sm[LS_ENG_SM_P].pinctrl));
                break;
            case LS_HWC_RND_PULSE: {
                const uint32_t ins = LS_HWC_I_MOV_PD_NST;
                hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, true), hwc_kn(&ins, 1u), hwc_a(&pio1->sm[LS_ENG_SM_P].instr),
                       1u);
                break;
            }
            case LS_HWC_RND_FUNC:
                if (t == 1u) {
                    hwc_c32(P, (a & 3u) == 0u ? hwc_a(&ls_hwc_ctl2[0][1]) : hwc_k((uint32_t) GPIO_FUNC_PIO1),
                            hwc_a(&io_bank0_hw->io[PIN_PB0 + 7u].ctrl));
                }
                hwc_c8(P, hwc_a(&hwc_k8[LS_HWC_RB_ON | (a >> 2) * LS_HWC_RB_CNT]), HWC_RBA(t));
                break;
            case LS_HWC_RND_ON:
                if (a == 3u) {
                    hwc_gate_look(P, 1u, hwc_rsv_a);
                    break;
                }
                hwc_c32(P, hwc_k(t == 0u ? hwc_ea_exec[1] : hwc_eb_exec[1u + a]), hwc_a(&pio1->sm[t].execctrl));
                break;
            case LS_HWC_RND_OFF:
            case LS_HWC_RND_STOP:
                hwc_c8(P, hwc_a(&hwc_k8[kind == LS_HWC_RND_OFF ? 0u : LS_HWC_RB_STOP]), HWC_RBA(t));
                hwc_c32(P, hwc_k(t == 0u ? hwc_ea_exec[0] : hwc_eb_exec[0]), hwc_a(&pio1->sm[t].execctrl));
                break;
            case LS_HWC_WATCH_ON:
            case LS_HWC_WATCH_OFF: {
                const uint32_t w = kind == LS_HWC_WATCH_ON ? a : 0u;
                if (t == 0u) {
                    if (kind == LS_HWC_WATCH_ON) {
                        hwc_c32(P, w != 0u ? hwc_k(hwc_idle_j) : hwc_a(&ls_hwc_r_idle), hwc_k(ls_hwc_r_idle));
                    }
                    if (kind == LS_HWC_WATCH_OFF || w != 0u) {
                        hwc_c32(P, hwc_k(w != 0u ? hwc_idle_os : hwc_a(&hwc_idle[8])), hwc_a(&hwc_idle_l));
                    }
                    break;
                }
                /* first: this cycle's R1 reads it */
                hwc_tb(hwc_ctrl_n(P->ex, P->ld), (w & 2u) != 0u ? hwc_a(hwc_gate_go) : hwc_a(hwc_bc_go),
                       hwc_a(hwc_tail_go), 3u);
                if ((w & 2u) == 0u) {
                    hwc_tb(hwc_ctrl_n(P->ex, P->ld), hwc_k2(HWC_CNT_HIGH, HWC_CNT_HIGH), hwc_a(&ls_sh.hwc_cnt[0]), 2u);
                }
                hwc_tb(hwc_ctrl_n(P->ex, P->ld), hwc_a(hwc_rnd_idle[w]), hwc_a(hwc_slotb), 4u);
                break;
            }
            case LS_HWC_RND_TAIL:
            case LS_HWC_LOADCHK:
            case LS_HWC_OSCHK:
            case LS_HWC_RND_OSCHK:
            case LS_HWC_BUSYCHK:
                break;
            default:
                hwc_failed = 1u;
                break;
        }
    }
}
static uint32_t hwc_tail(void) {
    if (hwc_tail_list == 0u) {
        hwc_tmp_n = 0u;
        hwc_via(&hwc_r, hwc_tail_go);
        hwc_tail_list = hwc_commit(0);
    }
    return hwc_tail_list;
}
/* `via`: 1 through ls_hwc_r1pre, 2 past the CNT look */
static void hwc_rend(const hwc_prog_t *P, uint32_t next, uint32_t via) {
    hwc_c32(P, hwc_k(next), hwc_a(&ls_hwc_rs1));
    if (via == 1u) {
        hwc_c32(P, hwc_a(&ls_hwc_r1pre), hwc_a(&dma_hw->ch[P->ld].read_addr));
    } else if (via == 2u) {
        hwc_via(P, hwc_bc_go);
    } else {
        hwc_via(P, hwc_tail_go);
    }
}
static struct {
    uint32_t key, addr;
} hwc_cmemo[16];
static uint32_t hwc_cmemo_n;
static uint32_t hwc_chk(const hwc_prog_t *P, uint32_t kind, uint32_t t, uint32_t next, uint32_t gate) {
    const uint32_t i = kind == LS_HWC_LOADCHK ? 1u : (kind == LS_HWC_OSCHK ? 2u : 3u);
    const uint32_t key = i | t << 2 | gate << 3 | next << 4;
    for (uint32_t k = 0u; k < hwc_cmemo_n; k++) {
        if (hwc_cmemo[k].key == key) {
            return hwc_cmemo[k].addr;
        }
    }
    ls_hwc_seq_t q;
    q.n = 0u;
    ls_hwc_add(&q, LS_HWC_BUSY_CLR, 0u);
    hwc_tmp_n = 0u;
    if (i == 3u) {
        hwc_ops(P, t, &q);
    }
    hwc_rend(P, next, gate != 0u ? 2u : 0u);
    const uint32_t none = hwc_commit(0);
    if (i == 1u) {
        const uint32_t ins = LS_HWC_I_MOV_X_NULL;
        hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, true), hwc_kn(&ins, 1u), hwc_a(&pio1->sm[t].instr), 1u);
    } else {
        const uint32_t ins[3] = {LS_HWC_I_MOV_X_Y, LS_HWC_I_MOV_ISR_X, LS_HWC_I_PUT0};
        hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, true), hwc_kn(ins, 3u), hwc_a(&pio1->sm[t].instr), 3u);
        if (i == 3u) {
            q.n = 0u;
            ls_hwc_add(&q, LS_HWC_RND_STOP, 0u);
            ls_hwc_add(&q, LS_HWC_WATCH_OFF, 0u);
            ls_hwc_add(&q, LS_HWC_BUSY_CLR, 0u);
            hwc_ops(P, t, &q);
        }
    }
    hwc_rend(P, next, gate != 0u ? 2u : 0u);
    const uint32_t act = hwc_commit(0);
    const uint32_t ch[2] = {i != 1u ? act : none, i != 1u ? none : act};
    const uint32_t a = hwc_decide(P, t, hwc_a(&pio1->ints1), ch);
    if (hwc_cmemo_n < 16u) {
        hwc_cmemo[hwc_cmemo_n].key = key;
        hwc_cmemo[hwc_cmemo_n].addr = a;
        hwc_cmemo_n++;
    } else {
        hwc_failed = 1u;
    }
    return a;
}
static uint32_t hwc_busychk_list;
static uint32_t hwc_busychk(void) {
    const hwc_prog_t *const P = &hwc_r;
    if (hwc_busychk_list == 0u) {
        (void) hwc_tail();
        hwc_tmp_n = 0u;
        hwc_c32(P, hwc_a(&pio1->irq), hwc_a(&ls_sh.hwc_cnta[1]));
        hwc_term(P);
        hwc_bc_go[1] = hwc_commit(0);
        hwc_bc_go[0] = hwc_bc_go[1];
        hwc_c32(P, hwc_k(ls_busy_bits()), hwc_a(&io_bank0_hw->io[LS_HWB_MSD].ctrl) + REG_ALIAS_CLR_BITS);
        hwc_c32(P, hwc_k(ls_hwc_r_idle), hwc_a(&ls_hwc_rs1));
        hwc_via(P, hwc_tail_go);
        hwc_busychk_list = hwc_commit(0);
    }
    return hwc_busychk_list;
}
static uint32_t HWC_RND_TEXT hwc_gate(const hwc_prog_t *P, uint32_t i, const uint32_t *go) {
    hwc_gate_look(P, i, hwc_rsv(4u * 4u));
    hwc_via(P, go);
    return hwc_commit(0);
}
static uint32_t hwc_rlist(uint32_t t, const ls_hwc_seq_t *q, uint32_t next, uint32_t via_r1pre) {
    const hwc_prog_t *const P = &hwc_r;
    if (next == 0u) {
        next = hwc_busychk();
    }
    (void) hwc_tail();
    uint32_t chk = 0u, gate = 0u;
    for (uint32_t k = 0u; k < q->n; k++) {
        const uint32_t kd = LS_HWC_KIND(q->op[k]);
        if (kd == LS_HWC_LOADCHK || kd == LS_HWC_OSCHK || kd == LS_HWC_RND_OSCHK) {
            chk = kd;
        }
        gate |= q->op[k] == LS_HWC_OP(LS_HWC_RND_ON, 3u) ? 1u : 0u;
    }
    const uint32_t c = chk != 0u ? hwc_chk(P, chk, t, next, gate) : 0u;
    for (uint32_t pass = 0u; pass <= gate; pass++) {
        if (pass != 0u) {
            (void) hwc_rsv(hwc_tmp_n);
        }
        hwc_tmp_n = 0u;
        hwc_ops(P, t, q);
        if (c != 0u) {
            if (hwc_tmp_n == 0u) {
                return c;
            }
            hwc_jump(P, c);
        } else if (gate != 0u) {
            hwc_c32(P, hwc_k(next), hwc_a(&ls_hwc_rs1));
            hwc_via(P, hwc_bc_go);
        } else {
            hwc_rend(P, next, via_r1pre);
        }
    }
    return hwc_commit(gate == 0u);
}
static uint32_t hwc_leaf(uint32_t t, const ls_hwc_plan_t *pl) {
    const uint32_t r2 = pl->r2.n != 0u ? hwc_rlist(t, &pl->r2, 0u, 0u) : 0u;
    return hwc_rlist(t, &pl->r1, r2, ls_hwc_nopre(pl) != 0u || pl->r1pre.n == 0u ? 0u : 1u);
}
static uint32_t hwc_post(uint32_t t, const ls_hwc_seq_t *q) {
    const hwc_prog_t *const P = &hwc_r;
    (void) hwc_tail();
    if (q->n == 0u) {
        return hwc_tail();
    }
    hwc_tmp_n = 0u;
    hwc_ops(P, t, q);
    hwc_via(P, hwc_tail_go);
    return hwc_commit(1);
}
static struct {
    uint32_t key, addr;
} hwc_dmemo[64];
static uint32_t hwc_dmemo_n;
static uint32_t hwc_dec_memo(uint32_t key, uint32_t addr) {
    if (addr != 0u && hwc_dmemo_n < 64u) {
        hwc_dmemo[hwc_dmemo_n].key = key;
        hwc_dmemo[hwc_dmemo_n].addr = addr;
        hwc_dmemo_n++;
    }
    return addr;
}
static uint32_t hwc_dec_find(uint32_t key) {
    for (uint32_t i = 0u; i < hwc_dmemo_n; i++) {
        if (hwc_dmemo[i].key == key) {
            return hwc_dmemo[i].addr;
        }
    }
    return 0u;
}
static ls_hwc_plan_t hwc_pl1;
static ls_hwc_seq_t hwc_pre1, hwc_busy1;
static void HWC_RND_TEXT hwc_rnd_tail(void) {
    ls_hwc_seq_t q;
    q.n = 0u;
    ls_hwc_add(&q, LS_HWC_PULSE_OFF, 0u);
    ls_hwc_add(&q, LS_HWC_WATCH_OFF, 0u);
    for (uint32_t i = 0u; i < 2u; i++) {
        hwc_tmp_n = 0u;
        hwc_c32(&hwc_w, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_lastw));
        if (i != 0u) {
            hwc_ops(&hwc_w, 1u, &q);
            hwc_c32(&hwc_w, hwc_a(&hwc_rnd_end[0]), hwc_a(&hwc_rnd_end[2]));
        }
        hwc_term(&hwc_w);
        hwc_rnd_end[i] = hwc_commit(0);
    }
    hwc_rnd_end[2] = hwc_rnd_end[0];
}
/* The wrap skips `set pindirs, 1`, to see Timer A's event. */
static void HWC_RND_TEXT hwc_rnd_boot(void) {
    hwc_eb_exec[0] = pio1->sm[1].execctrl;
    hwc_eb_exec[1] =
        (pio1->sm[1].execctrl & ~(uint32_t) (PIO_SM0_EXECCTRL_WRAP_TOP_BITS | PIO_SM0_EXECCTRL_WRAP_BOTTOM_BITS |
                                             PIO_SM0_EXECCTRL_STATUS_N_BITS)) |
        (LS_HWC_RND_WTOP << PIO_SM0_EXECCTRL_WRAP_TOP_LSB) | (LS_HWC_RND_WBOT << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB);
    hwc_ea_exec[0] = pio1->sm[0].execctrl;
    hwc_ea_exec[1] =
        (hwc_ea_exec[0] & ~(uint32_t) PIO_SM0_EXECCTRL_STATUS_N_BITS) | (3u << PIO_SM0_EXECCTRL_STATUS_N_LSB);
    hwc_eb_exec[2] = hwc_eb_exec[1] | (3u << PIO_SM0_EXECCTRL_STATUS_N_LSB);
    hwc_lk[HWC_LK_GATE + 128u] = hwc_eb_exec[1];
    /* STATUS as "TX level below 0" is never true, so the dispatch holds */
    hwc_lk[HWC_LK_GATE] =
        hwc_eb_exec[1] & ~(uint32_t) (PIO_SM0_EXECCTRL_STATUS_SEL_BITS | PIO_SM0_EXECCTRL_STATUS_N_BITS);
}
static void HWC_RND_TEXT hwc_hist(const hwc_prog_t *P) {
    hwc_tb(hwc_ctrl_n(P->ex, P->ld), hwc_a(&ls_sh.hwc_cnta[1]), hwc_a(&ls_sh.hwc_cnta[0]), 6u);
    hwc_c32(P, hwc_a(&pio1->irq), hwc_a(&ls_sh.hwc_cnta[1]));
}
static void HWC_RND_TEXT hwc_idle_boot(void) {
    const hwc_prog_t *const P = &hwc_r;
    hwc_tmp_n = 0u;
    hwc_hist(P);
    hwc_via(P, hwc_idle_end);
    memcpy(hwc_idle, hwc_tmp, 48u);
    hwc_tmp_n = 0u;
    hwc_term(P);
    hwc_ser.end = hwc_commit(0);
    hwc_idle_end[0] = hwc_ser.end;
    hwc_idle_end[2] = hwc_ser.end;
    ls_hwc_r_idle = hwc_a(hwc_idle);
    hwc_idle_l = hwc_a(&hwc_idle[8]);
}
/* Stops engine B after a one-shot's underflow, before Timer A's next event. */
static void HWC_RND_TEXT hwc_rnd_watch(void) {
    ls_sh.hwc_cnt[0] = HWC_CNT_HIGH;
    (void) hwc_tail();
    const hwc_prog_t *const P = &hwc_r;
    uint32_t ch[2];
    hwc_tmp_n = 0u;
    hwc_via(P, hwc_idle_end);
    memcpy(hwc_rnd_idle[0], hwc_tmp, sizeof hwc_rnd_idle[0]);
    ls_hwc_seq_t q;
    q.n = 0u;
    ls_hwc_add(&q, LS_HWC_RND_STOP, 0u);
    /* Timer A's next event may have been counted: the latch goes back, unpublished. */
    ls_hwc_exec(&q, LS_HWC_I_MOV_X_Y);
    ls_hwc_add(&q, LS_HWC_WATCH_OFF, 0u);
    hwc_tmp_n = 0u;
    hwc_ops(P, 1u, &q);
    hwc_via(P, hwc_idle_end);
    ch[0] = hwc_commit(0);
    hwc_tmp_n = 0u;
    hwc_via(P, hwc_idle_end);
    ch[1] = hwc_commit(1);
    uint32_t w[4];
    w[1] = hwc_decide(P, 1u, hwc_a(&pio1->ints1), ch);
    hwc_gate_go[0] = hwc_gate(P, 1u, hwc_bc_go);
    hwc_gate_go[1] = hwc_gate_go[2] = hwc_gate_go[0];
    w[2] = hwc_gate(P, 0u, hwc_idle_end);
    memcpy(hwc_rnd_idle[2], (const void *) HWC_P(w[2]), sizeof hwc_rnd_idle[2]);
    memcpy(&hwc_idle[12], (const void *) HWC_P(w[2] + 16u), 48u);
    hwc_rnd_idle[2][2] = hwc_a(&hwc_idle[13]) + 1u;
    ch[1] = w[2];
    w[3] = hwc_decide(P, 1u, hwc_a(&pio1->ints1), ch);
    q.n = 0u;
    ls_hwc_add(&q, LS_HWC_RND_STOP, 0u);
    ls_hwc_exec(&q, LS_HWC_I_MOV_X_Y);
    ls_hwc_add(&q, LS_HWC_WATCH_OFF, 0u);
    hwc_tmp_n = 0u;
    hwc_ops(P, 0u, &q);
    hwc_jump(P, hwc_a(&hwc_idle[8]));
    ch[0] = hwc_commit(0);
    ch[1] = hwc_a(&hwc_idle[8]);
    hwc_idle_os = hwc_decide(P, 0u, hwc_a(&pio1->ints1), ch);
    hwc_tmp_n = 0u;
    hwc_hist(P);
    hwc_via(P, &hwc_idle_l);
    hwc_idle_j = hwc_commit(0);
    for (uint32_t i = 1u; i < 4u; i += 2u) {
        hwc_tmp_n = 0u;
        hwc_jump(P, w[i]);
        memcpy(hwc_rnd_idle[i], hwc_tmp, sizeof hwc_rnd_idle[i]);
    }
    hwc_tmp_n = 0u;
}
#define HWC_LCH_N 16u
static uint32_t hwc_lch(uint32_t t, uint32_t irq, uint32_t q) {
    return 2u * ((irq >> (LS_HWC_RUN_FLAG + t)) & 1u) + q;
}
static uint32_t hwc_decide_latch(const hwc_prog_t *P, uint32_t t, uint32_t src, const uint32_t *child) {
    if (hwc_jt_n >= HWC_JT_N || hwc_blk_n + 16u + 4u > hwc_k_lo) {
        hwc_failed = 1u;
        return child[0];
    }
    uint32_t *const jt = hwc_jt[hwc_jt_n++];
    for (uint32_t i = 0u; i < HWC_LCH_N; i++) {
        jt[i] = child[t == 0u ? i % 4u : i / 4u];
    }
    const uint32_t base = hwc_rsv(16u);
    hwc_c8(P, HWC_RX(t) + 3u, base + 16u * 2u + 5u);
    hwc_c8(P, src, base + 16u * 2u + 4u);
    hwc_c8(P, hwc_win, base + 16u * 3u + 4u);
    hwc_c32(P, hwc_a(jt), hwc_a(&dma_hw->ch[P->ld].read_addr));
    return hwc_commit(0);
}
/* After an underflow in this fall or the one before, the reload takes the new latch (`plain`), else the old. */
static uint32_t hwc_rnd_r1[4];
static uint32_t HWC_RND_TEXT hwc_rnd_latch(const hwc_prog_t *P, uint32_t reg, uint32_t d, uint32_t plain) {
    ls_hwc_planx(reg, d, 2u, 0u, &hwc_pl1);
    ls_hwc_rnd_latch(&hwc_pl1);
    const uint32_t t = (reg >> 1) & 1u, ch[4] = {hwc_leaf(t, &hwc_pl1), plain, plain, plain};
    return hwc_decide_latch(P, t, hwc_a(&pio1->rxf_putget[t][0]) + 3u, ch);
}
static uint32_t __attribute__((noinline)) HWC_SECTION(".ls_pt_text") hwc_r1head(uint32_t reg, uint32_t d) {
    const hwc_prog_t *const P = &hwc_r;
    ls_hwc_planx(reg, d, 1u, 0u, &hwc_pl1);
    const uint32_t t = hwc_pl1.t, live = hwc_pl1.live;
    if (hwc_pl1.snap == 2u) {
        const uint32_t key = 0x100u | (reg << 1);
        const uint32_t dec = hwc_dec_find(key);
        if (dec != 0u) {
            return dec;
        }
        uint32_t ch[4];
        for (uint32_t i = 0u; i < 4u; i++) {
            ls_hwc_planx(reg, d, 1u + (i >> 1), i & 1u, &hwc_pl1);
            ch[i] = hwc_leaf(t, &hwc_pl1);
        }
        hwc_rnd_r1[reg & 3u] = hwc_rnd_latch(P, reg, d, ch[2]);
        return hwc_dec_memo(key, hwc_decide_latch(P, t, hwc_a(&hwc_snap_irq) + 1u, ch));
    }
    const uint32_t inm = t == 0u ? (d >> 5) & 1u : (d >> 5) & 3u;
    const uint32_t rc = ls_hwc_render_cap(reg, d), pb = ((d >> 1) & 1u) != 0u ? (d >> 1) & 3u : 0u;
    const uint32_t key = 0x200u | (t << 4) | ((d & 1u) << 1) | (((d >> 4) & 1u) << 2) | (inm << 5) | (rc << 10) |
                         (rc * ((t == 1u ? pb : 0u) | (((d >> 3) & 1u) << 2)) << 11);
    const uint32_t dec = hwc_dec_find(key);
    if (dec != 0u) {
        return dec;
    }
    uint32_t ch[2];
    for (uint32_t c = 0u; c < 2u; c++) {
        ls_hwc_planx(reg, d, 1u + c, 0u, &hwc_pl1);
        ch[c] = hwc_leaf(t, &hwc_pl1);
    }
    /* rendering, the copied flags: a one-shot stopping now stays stopped */
    const uint32_t src = live != 0u ? hwc_a(&pio1->ints1) : hwc_a(&hwc_snap_irq);
    return hwc_dec_memo(key, hwc_decide(P, t, src, ch));
}

static uint32_t hwc_pg_build(void) {
    const uint32_t lo = hwc_a(hwc_pool);
    hwc_win = (lo + 0xFFFFu) & ~0xFFFFu;
    hwc_lk = (uint32_t *) HWC_P(hwc_win + 0x10000u);
    if (hwc_win < lo || hwc_win + 0x10000u + 4u * HWC_LK_N > HWC_PT_BASE) {
        hwc_win = 0u;
        for (uint32_t p = 0u; p < HWC_PG_N; p++) {
            hwc_pg_w[p] = HWC_POOL_WORDS;
        }
        return 0u;
    }
    for (uint32_t p = 0u; p < HWC_PG_N; p++) {
        hwc_pg_w[p] = (hwc_win - lo + ((uint32_t) hwc_pg_b3[p] << 8)) / 4u;
        uint8_t *const pg = (uint8_t *) &hwc_pool[hwc_pg_w[p]];
        const uint32_t q = (uint32_t) hwc_pg_b3[p] >> 7;
        for (uint32_t i = 0u; i < 256u; i++) {
            pg[i] = (uint8_t) (4u * (hwc_lch(0u, i, q) + 4u * hwc_lch(1u, i, q)));
        }
    }
    return 1u;
}
static uint32_t hwc_pg_check(void) {
    static const uint32_t pub[] = {0u, 1u, 0xFFFFu, 0x10000u, ~0u, ~0xFFFFu, ~0x10000u};
    for (uint32_t k = 0u; k < sizeof pub / sizeof pub[0]; k++) {
        uint32_t p = 0u;
        while (p < HWC_PG_N && hwc_pg_b3[p] != (pub[k] >> 24)) {
            p++;
        }
        if (p == HWC_PG_N || ((uint32_t) hwc_pg_b3[p] >> 7) != (pub[k] >> 31)) {
            return 0u;
        }
    }
    if (hwc_win == 0u || (hwc_win & 0xFFFFu) != 0u) {
        return 0u;
    }
    for (uint32_t p = 0u; p < HWC_PG_N; p++) {
        const uint8_t *const pg = (const uint8_t *) &hwc_pool[hwc_pg_w[p]];
        const uint32_t q = (uint32_t) hwc_pg_b3[p] >> 7;
        if (hwc_a(pg) != hwc_win + ((uint32_t) hwc_pg_b3[p] << 8)) {
            return 0u;
        }
        for (uint32_t i = 0u; i < 256u; i++) {
            if (pg[i] != 4u * (hwc_lch(0u, i, q) + 4u * hwc_lch(1u, i, q))) {
                return 0u;
            }
        }
    }
    return 1u;
}
/* Open drain: OUTOVER holds the output low and only the enable moves. */
_Static_assert(PIN_PB0 == PIN_PA0 + 8, "PA0-7 and PB0-7 are 16 consecutive pads");
#define LS_PT_TEXT HWC_SECTION(".ls_pt_text") __attribute__((noinline))
#define LS_HWC_PCTL_EN                                                                              \
    ((uint32_t) GPIO_FUNC_SIO | ((uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB) | \
     ((uint32_t) GPIO_OVERRIDE_HIGH << IO_BANK0_GPIO0_CTRL_OEOVER_LSB))
#define LS_HWC_PCTL_DIS                                                                             \
    ((uint32_t) GPIO_FUNC_SIO | ((uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB) | \
     ((uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OEOVER_LSB))
#define HWC_PT_OD  ((uint32_t) PADS_BANK0_GPIO0_OD_BITS)
#define HWC_PT_ISO ((uint32_t) PADS_BANK0_GPIO0_ISO_BITS)
static inline uint32_t hwc_pt_pgn(uint32_t n) {
    return ((hwc_a(hwc_pt_dat) >> 8) & 0xFFu) + (n & 15u);
}
static LS_PT_TEXT void hwc_pt_enc(uint32_t pra, uint32_t prb, uint32_t ddrb, uint32_t *w) {
    w[0] = hwc_a(&hwc_pt_dat[15u][pra & 15u][0]);
    w[1] = hwc_a(&hwc_pt_dat[15u][(pra >> 4) & 15u][0]);
    w[2] = hwc_a(&hwc_pt_dat[ddrb & 15u][prb & 15u][0]);
    w[3] = hwc_a(&hwc_pt_dat[(ddrb >> 4) & 15u][(prb >> 4) & 15u][0]);
    w[4] = hwc_a(&hwc_pt_c[(prb >> 6) & 3u][(ddrb >> 6) & 3u][0]);
}
/* At the write table's offset mod 64 KB: one address indexes both. */
static LS_PT_TEXT uint32_t hwc_pt_place(const uint32_t *tbl) {
    const uint32_t lo = hwc_a(hwc_pool), hi = hwc_a(&hwc_pool[HWC_POOL_WORDS]);
    for (uint32_t a = (lo & ~0xFFFFu) + (hwc_a(tbl) & 0xFFFFu); a + 4u * HWC_PT_L_N <= hi; a += 0x10000u) {
        if (a < lo) {
            continue;
        }
        const uint32_t w = (a - lo) / 4u;
        uint32_t clash = w + HWC_PT_L_N > HWC_PT_SW || (w < HWC_LK_W + HWC_LK_N && HWC_LK_W < w + HWC_PT_L_N) ? 1u : 0u;
        for (uint32_t p = 0u; p < HWC_PG_N; p++) {
            clash |= w < hwc_pg_w[p] + 64u && hwc_pg_w[p] < w + HWC_PT_L_N ? 1u : 0u;
        }
        if (clash == 0u) {
            HWC_PT->lw = w;
            return 1u;
        }
    }
    HWC_PT->lw = HWC_POOL_WORDS;
    return 0u;
}
static LS_PT_TEXT uint32_t hwc_pt_tables(void) {
    ls_hwc_pt_mis = 0u;
    hwc_pt_pad = pads_bank0_hw->io[PIN_PA0] & ~(HWC_PT_OD | HWC_PT_ISO);
    for (uint32_t i = 0u; i < 16u; i++) {
        ls_hwc_pt_mis |= (pads_bank0_hw->io[PIN_PA0 + i] & ~(HWC_PT_OD | HWC_PT_ISO)) != hwc_pt_pad ? 1u << i : 0u;
    }
    for (uint32_t n = 0u; n < 16u; n++) {
        for (uint32_t m = 0u; m < 16u; m++) {
            for (uint32_t b = 0u; b < 4u; b++) {
                const uint32_t low = ((n >> b) & 1u) != 0u && ((m >> b) & 1u) == 0u ? 1u : 0u;
                hwc_pt_dat[n][m][b] = hwc_pt_pad | (low != 0u ? 0u : HWC_PT_OD);
            }
        }
    }
    memset(HWC_PT->c, 0, sizeof HWC_PT->c);
    for (uint32_t pr = 0u; pr < 4u; pr++) {
        for (uint32_t k = 0u; k < 4u; k++) {
            hwc_pt_c[pr][k][0] = (k & 1u) != 0u && (pr & 1u) == 0u ? LS_HWC_PCTL_EN : LS_HWC_PCTL_DIS;
            hwc_pt_c[pr][k][1] = (k & 2u) != 0u && (pr & 2u) == 0u ? LS_HWC_PCTL_EN : LS_HWC_PCTL_DIS;
        }
    }
    const uint32_t ctl_pg = (hwc_a(ls_hwc_ctl2) >> 8) & 0xFFu;
    for (uint32_t i = 0u; i < 256u; i++) {
        hwc_pt_pg[i] = (uint8_t) (ctl_pg + ((i >> 1) & 1u));
    }
    for (uint32_t t = 0u; t < 64u; t++) {
        ls_hwc_ctl2[1][t] = (uint32_t) GPIO_FUNC_PIO1;
    }
    const uint32_t cpg = (hwc_a(hwc_pt_c) >> 8) & 0xFFu;
    uint32_t *const L = &hwc_pool[HWC_PT->lw];
    for (uint32_t d = 0u; d < 256u; d++) {
        const uint32_t po = ((d & 15u) << 4) | ((d & 0xF0u) << 8), pg = hwc_pt_pgn(d) | (hwc_pt_pgn(d >> 4) << 8);
        L[1u << 8 | d] = po | ((cpg + (d >> 6)) << 16);
        L[3u << 8 | d] = pg | (((d >> 6) << 4) << 16) | d << 24;
    }
    return ls_hwc_pt_mis == 0u && HWC_PT->lw < HWC_POOL_WORDS ? 1u : 0u;
}
static LS_PT_TEXT void hwc_pt_head(uint32_t base) {
    const hwc_prog_t *const P = &hwc_w;
    hwc_c32(P, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_lastw));
    hwc_c32(P, hwc_a(&dma_hw->ch[LS_HWC_T_CH].read_addr), hwc_a(&hwc_pt_tw));
    hwc_tb(hwc_ctrl(P->ex, P->ld, DMA_SIZE_16, false), hwc_a(&hwc_pt_tw), base + 16u * 3u + 4u, 1u);
    hwc_c32(P, hwc_a(&hwc_pool[HWC_PT->lw]), hwc_a(&hwc_pt_s));
}
static LS_PT_TEXT void hwc_pt_grp(uint32_t pin, uint32_t n, uint32_t rd) {
    hwc_tb(hwc_ctrl_n(hwc_w.ex, hwc_w.ld), rd, hwc_a(&pads_bank0_hw->io[pin]), n);
}
static LS_PT_TEXT uint32_t hwc_pt_lists(void) {
    const hwc_prog_t *const P = &hwc_w;
    uint32_t w0[5];
    hwc_pt_enc(0u, 0u, 0u, w0);
    const uint32_t s = hwc_a(&hwc_pt_s);
    uint32_t b = hwc_rsv(4u * 17u);
    hwc_pt_head(b);
    hwc_c8(P, s + 2u, b + 16u * 7u + 5u);
    hwc_c8(P, s + 0u, b + 16u * 14u + 4u);
    hwc_c8(P, s + 1u, b + 16u * 15u + 4u);
    hwc_tb(hwc_ctrl_n(P->ex, P->ld), w0[4], hwc_a(ls_hwc_ctl2[0]), 2u);
    for (uint32_t t = 0u; t < 2u; t++) {
        const uint32_t pb = b + 16u * (8u + 3u * t);
        hwc_c8(P, hwc_a(&ls_sh.hwc_cr) + t, pb + 16u + 4u);
        hwc_c8(P, hwc_a(hwc_pt_pg), pb + 32u + 5u);
        hwc_c32(P, hwc_a(&ls_hwc_ctl2[0][t]), hwc_a(&io_bank0_hw->io[PIN_PB0 + 6u + t].ctrl));
    }
    hwc_pt_grp(PIN_PB0, 4u, w0[2]);
    hwc_pt_grp(PIN_PB0 + 4u, 2u, w0[3]);
    hwc_term(P);
    hwc_pt_list[1] = hwc_commit(0);
    hwc_pt_blk[4] = b + 16u * 7u;
    hwc_pt_blk[2] = b + 16u * 14u;
    hwc_pt_blk[3] = b + 16u * 15u;
    b = hwc_rsv(4u * 9u);
    hwc_pt_head(b);
    hwc_c8(P, s + 0u, hwc_pt_blk[2] + 5u);
    hwc_c8(P, s + 1u, hwc_pt_blk[3] + 5u);
    hwc_c8(P, s + 2u, hwc_pt_blk[4] + 4u);
    hwc_c8(P, s + 3u, hwc_a(&ls_sh) + 3u);
    hwc_jump(P, hwc_pt_blk[4]);
    hwc_pt_list[3] = hwc_commit(0);
    return hwc_failed == 0u ? 1u : 0u;
}
static void hwc_pa_ctl(uint32_t ddra);
/* With no write program in flight.  Inputs' CTRL, OD, then outputs' CTRL, or a released pin would be pulled low. */
LS_PT_TEXT void ls_hwc_ports_set(uint32_t pra, uint32_t ddra, uint32_t prb, uint32_t ddrb, uint32_t pbon) {
    if (hwc_pt_blk[4] == 0u) {
        return;
    }
    uint32_t w[5];
    hwc_pt_enc(pra, prb, ddrb, w);
    for (uint32_t i = 2u; i < 5u; i++) {
        *(volatile uint32_t *) HWC_P(hwc_pt_blk[i] + 4u) = w[i];
    }
    const uint32_t *const e = &hwc_pt_c[(prb >> 6) & 3u][(ddrb >> 6) & 3u][0];
    ((volatile uint32_t *) ls_hwc_ctl2[0])[0] = e[0];
    ((volatile uint32_t *) ls_hwc_ctl2[0])[1] = e[1];
    for (uint32_t i = 0u; i < 16u; i++) {
        const uint32_t pr = i < 8u ? pra : prb, ddr = i < 8u ? 0xFFu : ddrb, b = i & 7u;
        const uint32_t low = ((ddr >> b) & 1u) != 0u && ((pr >> b) & 1u) == 0u ? 1u : 0u;
        if (i < 8u && ((ddra >> b) & 1u) == 0u) {
            io_bank0_hw->io[PIN_PA0 + i].ctrl = LS_HWC_PCTL_DIS;
        }
        pads_bank0_hw->io[PIN_PA0 + i] = hwc_pt_pad | (low != 0u || i >= 14u ? 0u : HWC_PT_OD);
    }
    hwc_pa_ctl(ddra);
    for (uint32_t i = 8u; i < 14u; i++) {
        io_bank0_hw->io[PIN_PA0 + i].ctrl = LS_HWC_PCTL_EN;
    }
    io_bank0_hw->io[PIN_PB0 + 6u].ctrl = (pbon & 1u) != 0u ? (uint32_t) GPIO_FUNC_PIO1 : e[0];
    io_bank0_hw->io[PIN_PB0 + 7u].ctrl = (pbon & 2u) != 0u ? (uint32_t) GPIO_FUNC_PIO1 : e[1];
}
static LS_PT_TEXT void hwc_pt_handover(void) {
    const uint8_t *const img = (const uint8_t *) LS_STEP_IMG(&ls_sh.s);
    ls_hwc_ports_set(img[0], img[2], img[1], img[3], ((uint32_t) (img[14] >> 1) & 1u) | ((uint32_t) img[15] & 2u));
}
#define HWC_RB_TEXT HWC_SECTION(".ls_rb_text") HWC_NOIPA
static void HWC_RB_TEXT hwc_rb_res_wait(uint64_t us) {
    ls_f4_res_wait(us);
    ((volatile uint8_t *) &ls_sh.hwc_rb)[LS_HWC_RB_BYTE] = 0u;
}
static void HWC_RND_TEXT hwc_rnd_res_wait(uint64_t us) {
    /* first: the watch and the gate then turn themselves off */
    ((volatile uint8_t *) &ls_sh.hwc_cr)[1] = 0u;
    ls_sh.hwc_cnt[0] = HWC_CNT_HIGH;
    pio1->irq = 1u << (LS_HWC_RUN_FLAG + 1u);
    hwc_rb_res_wait(us);
    pio1->sm[1].execctrl = hwc_eb_exec[0];
    pio1->sm[0].execctrl = hwc_ea_exec[0];
    ((volatile uint8_t *) &ls_sh.hwc_rb)[LS_HWC_RB_BYTE + 1u] = 0u;
}
LS_PT_TEXT void ls_hwc_res_wait(uint64_t us) {
    hwc_rnd_res_wait(us);
    ls_hwc_ports_set(0u, 0u, 0u, 0u, 0u);
}
/* The pads come first: they must move within about 128 ns of the write's phi2 fall. */
static uint32_t HWC_SECTION(".ls_pa_text") __attribute__((noinline)) hwc_pa_list(uint32_t rs, uint32_t d) {
    const hwc_prog_t *const P = &hwc_w;
    hwc_tmp_n = 0u;
    for (uint32_t h = 0u; h < 2u; h++) {
        const uint32_t n = (d >> (4u * h)) & 15u;
        if (rs == 0u) {
            hwc_tb(hwc_ctrl_n(P->ex, P->ld), hwc_a(&hwc_pt_dat[15u][n][0]), hwc_a(&pads_bank0_hw->io[PIN_PA0 + 4u * h]),
                   4u);
        } else {
            uint32_t v[8];
            for (uint32_t j = 0u; j < 4u; j++) {
                v[2u * j] = 0u;
                v[2u * j + 1u] = ((n >> j) & 1u) != 0u ? LS_HWC_PCTL_EN : LS_HWC_PCTL_DIS;
            }
            hwc_tb(hwc_ctrl_n(P->ex, P->ld), hwc_kn(v, 8u), hwc_a(&io_bank0_hw->io[PIN_PA0 + 4u * h]), 8u);
        }
    }
    if (rs == 2u) {
        hwc_c8(P, hwc_a(&hwc_k8[d]), hwc_a(&ls_sh) + 2u);
    }
    hwc_c32(P, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_lastw));
    hwc_term(P);
    return hwc_commit(0);
}
static void HWC_SECTION(".ls_pa_text") __attribute__((noinline)) hwc_pa_ctl(uint32_t ddra) {
    for (uint32_t i = 0u; i < 8u; i++) {
        io_bank0_hw->io[PIN_PA0 + i].ctrl = ((ddra >> i) & 1u) != 0u ? LS_HWC_PCTL_EN : LS_HWC_PCTL_DIS;
    }
}
#define HWC_SER_TEXT HWC_SECTION(".ls_pa_text") __attribute__((noinline))
typedef struct {
    uint32_t nbc[4], jmp[4];
    uint32_t nb[2];
    uint32_t pad[2];
} hwc_ser_sdr_t;
static hwc_ser_sdr_t hwc_ser_sdr[256];
static uint32_t __attribute__((aligned(256))) hwc_ser_pairs[6];
static uint32_t hwc_ser_b[4];
#define hwc_ser_nb (&hwc_ser_b[0]) /* next byte */
#define hwc_ser_cb (&hwc_ser_b[2])
/* CNT and SP move 3 cycles after Timer A's underflow (measured on two 6526s): the level's `set pindirs` runs a rise
 * later. */
static uint32_t hwc_ser_irq;
#define hwc_ser_sh ls_sh.hwc_sh
#define hwc_ser_lv (&hwc_ser_sh[2])
/* bit 17, no use to an EXEC: CNT high */
#define HWC_SER_SET(cnt, sp) (0x2E080u | ((cnt) == 0u ? 1u : 0u) | ((sp) == 0u ? 2u : 0u)) /* 1 drives low */
static uint32_t hwc_ser_rel[4];
static uint32_t hwc_ser_pins[2][4], hwc_ser_ch1[4], hwc_ser_ch2[2][4], hwc_ser_tr[2];
static uint32_t __attribute__((aligned(8))) hwc_ser_nbw[2];
#define HWC_SER_RW(i) hwc_a(&hwc_ser_row[i])
static HWC_SER_TEXT void hwc_ser_cn(const hwc_prog_t *P, uint32_t rd, uint32_t wr, uint32_t n) {
    hwc_tb(hwc_ctrl_n(P->ex, P->ld), rd, wr, n);
}
volatile uint32_t *ls_hwc_stamp_wr;
/* As a write leaves output mode: hwc_ser_sh's levels not yet on the pin, hwc_ser_row's [1] to [3]. */
volatile uint32_t ls_hwc_left[6];
/* The list after each fall and rise of a byte, by half bits. */
uint32_t ls_hwc_half[17], ls_hwc_more;
static HWC_SER_TEXT uint32_t hwc_ser_fall(uint32_t k, uint32_t next) {
    const hwc_prog_t *const P = &hwc_r;
    const uint32_t stamp = k == 7u ? 1u : 0u;
    const uint32_t first = (k & 7u) == 0u ? 1u : 0u;
    const uint32_t base = hwc_rsv(4u * ((k == 0u ? 6u : 4u) + 3u + stamp + first)) + 16u * stamp;
    if (stamp != 0u) {
        hwc_c32(P, hwc_a(&dma_hw->sniff_data), hwc_a(&ls_sh.rs_due_sp));
        ls_hwc_stamp_wr = (volatile uint32_t *) HWC_P(base - 16u + 8u);
    }
    hwc_c8(P, (k == 0u ? hwc_a(hwc_ser_nb) : hwc_a(hwc_ser_cb)) + (k & 7u), base + 16u + 4u);
    hwc_ser_cn(P, hwc_a(hwc_ser_pairs), hwc_a(hwc_ser_lv), 2u);
    if (k == 0u) {
        hwc_ser_cn(P, hwc_a(hwc_ser_nb), hwc_a(hwc_ser_cb), 2u);
        hwc_ser.begun[0] = hwc_ser.fast;
        hwc_ser.begun[1] = hwc_ser.fast;
        hwc_ser_cn(P, hwc_a(hwc_ser.begun), HWC_SER_RW(1), 3u);
    } else {
        const uint32_t go = first != 0u ? hwc_ser.fast : next;
        hwc_ser_cn(P, hwc_k2(go, go), HWC_SER_RW(1), 2u);
    }
    if (first != 0u) {
        hwc_c32(P, hwc_a(&hwc_ser.gap), hwc_a(&hwc_lk[0]));
    }
    hwc_term(P);
    return hwc_commit(0);
}
/* `fast`: an underflow a cycle after the first fall, so latch 0: a byte is one pulse (measured on two 6526s). */
static HWC_SER_TEXT void hwc_ser_first(uint32_t next) {
    const hwc_prog_t *const P = &hwc_r;
    hwc_tmp_n = 0u;
    hwc_c32(P, hwc_a(&hwc_ser_lv[1]), hwc_a(&hwc_ser_lv[0]));
    hwc_c32(P, hwc_a(&hwc_ser.end), hwc_a(&hwc_lk[0]));
    hwc_via(P, &hwc_ser_row[3]);
    hwc_ser.fast = hwc_commit(0);
    hwc_ser_cn(P, hwc_k2(next, next), HWC_SER_RW(1), 2u);
    hwc_c32(P, hwc_a(&hwc_ser.end), hwc_a(&hwc_lk[0]));
    hwc_term(P);
    hwc_ser.gap = hwc_commit(0);
}
static HWC_SER_TEXT uint32_t hwc_ser_rise(uint32_t next) {
    const hwc_prog_t *const P = &hwc_r;
    hwc_tmp_n = 0u;
    hwc_c32(P, hwc_a(&hwc_ser_lv[1]), hwc_a(&hwc_ser_lv[0]));
    hwc_ser_cn(P, hwc_k2(next, next), HWC_SER_RW(1), 2u);
    hwc_term(P);
    return hwc_commit(0);
}
static HWC_SER_TEXT uint32_t hwc_ser_copy(uint32_t rd, uint32_t n) {
    hwc_tmp_n = 0u;
    hwc_ser_cn(&hwc_r, rd, HWC_SER_RW(1), n);
    hwc_term(&hwc_r);
    return hwc_commit(0);
}
static HWC_SER_TEXT uint32_t hwc_ser_rise8(void) {
    const hwc_prog_t *const P = &hwc_r;
    const uint32_t none = hwc_ser_copy(hwc_a(hwc_ser.armed), 4u);
    hwc_ser.armed[2] = none;
    hwc_ser.off[2] = none;
    hwc_ser.queued[2] = none;
    hwc_ser.ended[2] = none;
    hwc_ser.begun[2] = none;
    hwc_ser.full[0] = hwc_ser_copy(hwc_a(hwc_ser.ended), 3u);
    hwc_tmp_n = 0u;
    hwc_c32(P, hwc_a(&hwc_ser_lv[1]), hwc_a(&hwc_ser_lv[0]));
    hwc_via(P, &hwc_ser_row[3]);
    return hwc_commit(0);
}
static HWC_SER_TEXT uint32_t hwc_ser_look(uint32_t shift) {
    const hwc_prog_t *const P = &hwc_r;
    const uint32_t base = hwc_rsv(4u * (2u + shift)) + 16u * shift;
    if (shift != 0u) {
        hwc_ser_cn(P, hwc_a(&hwc_ser_sh[1]), hwc_a(&hwc_ser_sh[0]), 2u);
    }
    hwc_c8(P, hwc_a(&hwc_ser_irq) + 1u, base + 16u + 5u);
    hwc_via(P, hwc_lk);
    return hwc_commit(0);
}
static HWC_SER_TEXT uint32_t hwc_ser_queue(uint32_t waits) {
    const hwc_prog_t *const P = &hwc_r;
    hwc_tmp_n = 0u;
    if (waits == 0u) {
        hwc_tb(hwc_ctrl_n(P->ex, P->ld) | (3u << DMA_CH0_CTRL_TRIG_RING_SIZE_LSB), hwc_a(hwc_ser_nbw), hwc_a(hwc_ser_b),
               4u);
        hwc_ser_cn(P, hwc_a(hwc_ser.queued), HWC_SER_RW(1), 4u);
    } else {
        hwc_ser_cn(P, hwc_a(hwc_ser_nbw), hwc_a(hwc_ser_nb), 2u);
        hwc_ser_cn(P, hwc_a(hwc_ser.full), HWC_SER_RW(3), 2u);
    }
    hwc_via(P, hwc_idle_end);
    return hwc_commit(0);
}
static HWC_SER_TEXT void hwc_ser_rlists(void) {
    const hwc_prog_t *const P = &hwc_r;
    hwc_ser.kidle = hwc_k(ls_hwc_r_idle);
    for (uint32_t sp = 0u; sp < 2u; sp++) {
        hwc_ser_pairs[2u * sp] = HWC_SER_SET(0u, sp);
        hwc_ser_pairs[2u * sp + 1u] = HWC_SER_SET(1u, sp);
    }
    hwc_tmp_n = 0u;
    hwc_term(P);
    const uint32_t dead = hwc_commit(0);
    const uint32_t fin = hwc_ser_look(0u);
    hwc_ser_go = hwc_ser_look(1u);
    hwc_bc_go[2] = hwc_ser_go;
    /* A byte starts at the first underflow 2 or more cycles after the $0C write's (measured on two 6526s). */
    const uint32_t empty = hwc_ser_queue(0u), full = hwc_ser_queue(1u);
    hwc_tmp_n = 0u;
    hwc_ser_cn(P, HWC_SER_RW(7), HWC_SER_RW(5), 2u);
    hwc_via(P, &hwc_ser_q);
    const uint32_t queue = hwc_commit(0);
    /* $0C written twice in a row: both bytes queue now, with the second's value (measured on two 6526s) */
    hwc_c32(P, hwc_k(queue), HWC_SER_RW(5));
    hwc_via(P, &hwc_ser_q);
    const uint32_t two = hwc_commit(0);
    hwc_tmp_n = 0u;
    hwc_ser_cn(P, hwc_k2(queue, two), HWC_SER_RW(5), 2u);
    hwc_via(P, &hwc_ser_row[7]);
    const uint32_t one = hwc_commit(0);
    uint32_t next = hwc_ser_rise8();
    ls_hwc_half[15] = next;
    for (uint32_t k = 7u; k >= 1u; k--) {
        next = hwc_ser_fall(k, next);
        ls_hwc_half[2u * k] = next;
        next = hwc_ser_rise(next);
        ls_hwc_half[2u * k - 1u] = next;
    }
    hwc_ser_first(next);
    ls_hwc_half[0] = hwc_ser.fast;
    ls_hwc_more = hwc_ser.full[0];
    const uint32_t armw = hwc_ser_fall(8u, next);
    const uint32_t arm = hwc_ser_fall(0u, next);
    ls_hwc_half[16] = arm;
    hwc_ser.armed[0] = dead;
    hwc_ser.armed[1] = arm;
    hwc_ser.armed[3] = empty;
    hwc_ser.armed[4] = fin;
    hwc_ser.armed[5] = one;
    hwc_ser.armed[6] = fin;
    hwc_ser.armed[7] = one;
    hwc_ser.off[0] = dead;
    hwc_ser.off[1] = dead;
    hwc_ser.off[3] = empty;
    hwc_ser.off[4] = hwc_ser.end;
    hwc_ser.off[5] = one;
    hwc_ser.off[6] = hwc_ser.end;
    hwc_ser.off[7] = one;
    hwc_ser.queued[0] = armw;
    hwc_ser.queued[1] = armw;
    hwc_ser.queued[3] = full;
    hwc_ser.full[1] = full;
    hwc_ser.ended[0] = arm;
    hwc_ser.ended[1] = arm;
    hwc_lk[0] = hwc_ser.end;
    memcpy(&hwc_ser_row[1], hwc_ser.off, sizeof hwc_ser.off);
}
static HWC_SER_TEXT uint32_t hwc_ser_cfg(uint32_t ch, uint32_t chain, uint32_t dreq, bool high) {
    dma_channel_config c = dma_channel_get_default_config(ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, false);
    channel_config_set_chain_to(&c, chain);
    channel_config_set_dreq(&c, dreq);
    channel_config_set_irq_quiet(&c, true);
    channel_config_set_high_priority(&c, high);
    return channel_config_get_ctrl_value(&c);
}
static HWC_SER_TEXT void hwc_ser_consts(void) {
    const uint32_t low = (uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB;
    const uint32_t off = low | ((uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OEOVER_LSB);
    hwc_ser_pins[0][1] = (uint32_t) GPIO_FUNC_PWM | off;
    hwc_ser_pins[0][3] = (uint32_t) GPIO_FUNC_SIO | off;
    hwc_ser_pins[1][1] = (uint32_t) GPIO_FUNC_PIO0 | low;
    hwc_ser_pins[1][3] = (uint32_t) GPIO_FUNC_PIO0 | low;
    for (uint32_t i = 0u; i < 4u; i++) {
        hwc_ser_rel[i] = HWC_SER_SET(1u, 1u);
        hwc_ser_sh[i] = hwc_ser_rel[i];
    }
    hwc_ser_ch1[0] = hwc_ser_cfg(LS_HWC_DL_CH, LS_CNTS_CH, DREQ_FORCE, true);
    hwc_ser_ch1[1] = hwc_a(hwc_ser_sh);
    hwc_ser_ch1[2] = hwc_a(&pio0->sm[LS_HWC_CNTW_SM].instr);
    hwc_ser_ch2[1][0] = hwc_ser_cfg(LS_CNTS_CH, LS_CNTS_CH, DREQ_FORCE, true);
    pio1->inte0 = PIO_IRQ0_INTE_SM0_BITS;
    hwc_ser_ch2[1][1] = hwc_a(&pio1->ints0);
    hwc_ser_ch2[1][2] = hwc_a(&hwc_ser_irq);
    hwc_ser_ch2[1][3] = 1u;
    hwc_ser_ch2[0][0] = hwc_ser_cfg(LS_CNTS_CH, LS_CNTS_CH, pwm_get_dreq(LS_CNTS_SLICE), false);
    hwc_ser_ch2[0][1] = (uint32_t) (uintptr_t) ls_sh.rs_tcp;
    hwc_ser_ch2[0][2] = hwc_a(&ls_sh.rs_due_sp);
    hwc_ser_ch2[0][3] = dma_encode_endless_transfer_count();
    for (uint32_t v = 0u; v < 2u; v++) {
        dma_channel_config c = dma_channel_get_default_config(LS_HWC_TR_CH);
        channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
        channel_config_set_read_increment(&c, false);
        channel_config_set_chain_to(&c, v != 0u ? LS_HWC_DL_CH : LS_HWC_TR_CH);
        channel_config_set_irq_quiet(&c, true);
        channel_config_set_high_priority(&c, true);
        hwc_ser_tr[v] = channel_config_get_ctrl_value(&c);
    }
}
static HWC_SER_TEXT void hwc_ser_hooks(const hwc_prog_t *P, uint32_t v) {
    hwc_c32(P, hwc_a(&hwc_bc_go[1u + v]), hwc_a(hwc_bc_go));
    hwc_c32(P, hwc_a(&hwc_tail_go[1u + v]), hwc_a(hwc_tail_go));
}
/* A channel's enable goes off before its abort (RP2350-E5). */
static HWC_SER_TEXT void hwc_ser_drive(const hwc_prog_t *P) {
    dma_channel_hw_t *const c2 = &dma_hw->ch[LS_CNTS_CH];
    hwc_c32(P, hwc_a(&hwc_zero), hwc_a(&c2->al1_ctrl));
    hwc_c32(P, hwc_k(1u << LS_CNTS_CH), hwc_a(&dma_hw->abort));
    hwc_ser_cn(P, hwc_a(hwc_ser_ch1), hwc_a(&dma_hw->ch[LS_HWC_DL_CH].al1_ctrl), 3u);
    hwc_ser_cn(P, hwc_a(hwc_ser_ch2[1]), hwc_a(&c2->al1_ctrl), 3u);
    hwc_c32(P, hwc_a(&hwc_ser_ch2[1][3]), hwc_a(&c2->transfer_count));
    hwc_ser_cn(P, hwc_a(hwc_ser_pins[1]), hwc_a(&io_bank0_hw->io[PIN_CNT]), 4u);
    hwc_c32(P, hwc_a(&hwc_ser_tr[1]), hwc_a(&dma_hw->ch[LS_HWC_TR_CH].al1_ctrl));
}
static HWC_SER_TEXT void hwc_ser_release(const hwc_prog_t *P) {
    hwc_c32(P, hwc_a(&hwc_ser_tr[0]), hwc_a(&dma_hw->ch[LS_HWC_TR_CH].al1_ctrl));
    hwc_ser_cn(P, hwc_a(hwc_ser_pins[0]), hwc_a(&io_bank0_hw->io[PIN_CNT]), 4u);
    hwc_ser_cn(P, hwc_a(hwc_ser_rel), hwc_a(hwc_ser_sh), 4u);
    hwc_c32(P, hwc_a(&hwc_ser_rel[0]), hwc_a(&pio0->sm[LS_HWC_CNTW_SM].instr));
    hwc_ser_cn(P, hwc_a(hwc_ser_ch2[0]), hwc_a(&dma_hw->ch[LS_CNTS_CH].al1_ctrl), 4u);
}
static HWC_SER_TEXT void hwc_ser_wlists(void) {
    const hwc_prog_t *const P = &hwc_w;
    hwc_ser_consts();
    (void) hwc_busychk();
    hwc_c32(P, HWC_SER_RW(6), HWC_SER_RW(5));
    hwc_c32(P, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_lastw));
    hwc_term(P);
    hwc_ser.tail = hwc_commit(0);
    hwc_tmp_n = 0u;
    hwc_ser_cn(P, hwc_a(hwc_ser_sh), hwc_a(ls_hwc_left), 3u);
    hwc_ser_cn(P, HWC_SER_RW(1), hwc_a(&ls_hwc_left[3]), 3u);
    hwc_ser_cn(P, hwc_a(hwc_ser.off), HWC_SER_RW(1), 8u);
    hwc_ser_hooks(P, 0u);
    hwc_ser_release(P);
    hwc_ser_cn(P, hwc_a(hwc_ser.in), hwc_a(hwc_ser.next), 3u);
    hwc_term(P);
    hwc_ser.out[0] = hwc_commit(0);
    hwc_tmp_n = 0u;
    hwc_term(P);
    hwc_ser.in[0] = hwc_ser.in[2] = hwc_ser.out[1] = hwc_ser.out[2] = hwc_commit(0);
    hwc_tmp_n = 0u;
    hwc_ser_drive(P);
    /* not before this write's first rise */
    hwc_ser_hooks(P, 1u);
    hwc_ser_cn(P, hwc_a(hwc_ser.armed), HWC_SER_RW(1), 8u);
    hwc_c32(P, hwc_a(&hwc_ser.end), hwc_a(&hwc_lk[0]));
    hwc_ser_cn(P, hwc_a(hwc_ser.out), hwc_a(hwc_ser.next), 3u);
    hwc_term(P);
    hwc_ser.in[1] = hwc_commit(0);
    memcpy(hwc_ser.next, hwc_ser.in, sizeof hwc_ser.next);
}
static HWC_SER_TEXT uint32_t hwc_ser_sdr_list(uint32_t d) {
    const hwc_prog_t *const P = &hwc_w;
    hwc_ser_sdr_t *const r = &hwc_ser_sdr[d];
    for (uint32_t k = 0u; k < 8u; k++) {
        ((uint8_t *) r->nb)[k] = ((d >> (7u - k)) & 1u) != 0u ? 8u : 0u;
    }
    r->nbc[0] = hwc_ctrl_n(P->ex, P->ld);
    r->nbc[1] = hwc_a(r->nb);
    r->nbc[2] = hwc_a(hwc_ser_nbw);
    r->nbc[3] = 2u;
    r->jmp[0] = hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, false);
    r->jmp[1] = hwc_k(hwc_ser.tail);
    r->jmp[2] = hwc_a(&dma_hw->ch[P->ld].read_addr);
    r->jmp[3] = 1u;
    return hwc_a(r->nbc);
}
static uint32_t hwc_rt_class(uint32_t rs, uint32_t d);
static uint32_t hwc_rt_ix(uint32_t rs);
static HWC_SER_TEXT void hwc_ser_cra(void) {
    const hwc_prog_t *const P = &hwc_w;
    for (uint32_t d = 0u; d < 256u; d++) {
        uint32_t pc = hwc_rt_prog[hwc_rt_ix(0x0Eu)][hwc_rt_class(0x0Eu, d)];
        for (uint32_t i = 0u; i < 64u; i++, pc += 16u) {
            volatile uint32_t *const b = (volatile uint32_t *) HWC_P(pc);
            if (b[2] == hwc_a(&dma_hw->ch[P->ld].read_addr)) {
                break;
            }
            if (((b[0] & DMA_CH0_CTRL_TRIG_CHAIN_TO_BITS) >> DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB) == P->paced) {
                b[0] = hwc_ctrl(P->ex, P->ld, DMA_SIZE_32, false);
                b[1] = hwc_a(&hwc_ser.next[(d >> 6) & 1u]);
                b[2] = hwc_a(&dma_hw->ch[P->ld].read_addr);
                b[3] = 1u;
                break;
            }
        }
    }
}
/* CNT and SP are held low, never high. */
void HWC_SER_TEXT ls_hwc_ser_pads(void) {
    io_bank0_hw->io[PIN_CNT].ctrl = hwc_ser_pins[0][1];
    io_bank0_hw->io[PIN_SP].ctrl = hwc_ser_pins[0][3];
    pads_bank0_hw->io[PIN_CNT] &= ~(HWC_PT_OD | HWC_PT_ISO);
    pads_bank0_hw->io[PIN_SP] &= ~(HWC_PT_OD | HWC_PT_ISO);
}
void HWC_SER_TEXT ls_hwc_ser_reset(void) {
    if (hwc_ser.kidle == 0u) {
        return;
    }
    *(volatile uint32_t *) HWC_P(hwc_ser.kidle) = ls_hwc_r_idle;
    *(volatile uint32_t *) &hwc_idle_l = hwc_a(&hwc_idle[8]);
    for (uint32_t i = 0u; i < 8u; i++) {
        ((volatile uint32_t *) hwc_ser_row)[1u + i] = hwc_ser.off[i];
    }
    *(volatile uint32_t *) hwc_lk = hwc_ser.end;
    for (uint32_t i = 0u; i < 3u; i++) {
        ((volatile uint32_t *) hwc_ser.next)[i] = hwc_ser.in[i];
    }
    *(volatile uint32_t *) hwc_bc_go = hwc_bc_go[1];
    *(volatile uint32_t *) hwc_tail_go = hwc_tail_go[1];
    dma_hw->ch[LS_HWC_TR_CH].al1_ctrl = hwc_ser_tr[0];
    io_bank0_hw->io[PIN_CNT].ctrl = hwc_ser_pins[0][1];
    io_bank0_hw->io[PIN_SP].ctrl = hwc_ser_pins[0][3];
    for (uint32_t i = 0u; i < 4u; i++) {
        hwc_ser_sh[i] = hwc_ser_rel[i];
    }
    pio0->sm[LS_HWC_CNTW_SM].instr = hwc_ser_rel[0];
    if (dma_hw->ch[LS_CNTS_CH].write_addr != hwc_ser_ch2[0][2]) {
        for (uint32_t i = 0u; i < 4u; i++) {
            (&dma_hw->ch[LS_CNTS_CH].al1_ctrl)[i] = hwc_ser_ch2[0][i];
        }
    }
}
static uint32_t hwc_wprog(uint32_t rs, uint32_t d) {
    ls_hwc_plan_t *const plp = &hwc_pl1;
    ls_hwc_plan(rs, d, plp);
    const uint32_t pt = plp->t;
    uint32_t r1 = 0u, post = 0u;
    if (pt < 2u) {
        r1 = hwc_r1head(rs, d);
        ls_hwc_plan(rs, d, plp);
        post = hwc_post(pt, &plp->r1pre);
        ls_hwc_plan(rs, d, plp);
    }
    hwc_tmp_n = 0u;
    uint32_t pick = 0u;
    {
        ls_hwc_seq_t *const pre = &hwc_pre1, *const busy = &hwc_busy1;
        *pre = plp->pre;
        busy->n = 0u;
        uint32_t k0 = pre->n;
        while (k0 != 0u &&
               (LS_HWC_KIND(pre->op[k0 - 1u]) == LS_HWC_BUSY_SET || LS_HWC_KIND(pre->op[k0 - 1u]) == LS_HWC_TXF_LAT ||
                LS_HWC_KIND(pre->op[k0 - 1u]) == LS_HWC_RND_OFF || LS_HWC_KIND(pre->op[k0 - 1u]) == LS_HWC_RND_MAP)) {
            k0--;
        }
        for (uint32_t i = k0; i < pre->n; i++) {
            busy->op[busy->n++] = pre->op[i];
        }
        pre->n = k0;
        if (rs == 0x0Du) {
            /* first: it holds the asserters */
            hwc_c32(&hwc_w, hwc_k(1u << LS_W0D_FLAG), hwc_a(&pio2->irq_force));
        }
        if (rs < 0x0Eu) {
            hwc_ops(&hwc_w, pt < 2u ? pt : 0u, pre);
        } else if (pre->n > 1u) {
            hwc_failed = 1u;
        }
        if (r1 != 0u && rs >= 4u && rs <= 7u && hwc_jt_n < HWC_JT_N) {
            uint32_t *const row = hwc_jt[hwc_jt_n++];
            row[0] = r1;
            row[LS_HWC_RB_ON / 4u] = hwc_rnd_r1[rs & 3u];
            row[LS_HWC_RB_STOP / 4u] = r1;
            row[(LS_HWC_RB_ON | LS_HWC_RB_CNT) / 4u] = row[LS_HWC_RB_ON / 4u];
            row[(LS_HWC_RB_ON | LS_HWC_RB_CNT) / 4u + 1u] = post;
            row[1] = row[LS_HWC_RB_ON / 4u + 1u] = row[LS_HWC_RB_STOP / 4u + 1u] = post;
            pick = hwc_tmp_n / 4u + 1u;
            hwc_c8(&hwc_w, HWC_RBA((rs >> 1) & 1u), 0u);
            hwc_tb(hwc_ctrl_n(hwc_w.ex, hwc_w.ld), hwc_a(row), hwc_a(&ls_hwc_rsl[0]), 2u);
        } else if (r1 != 0u && hwc_rt != 0u && rs >= 0x0Eu) {
            hwc_rt_rsl[rs & 1u][hwc_rt_class(rs, d)] = hwc_k2(r1, post);
        } else if (r1 != 0u) {
            hwc_failed |= rs >= 4u && rs <= 7u ? 1u : 0u;
            hwc_tb(hwc_ctrl_n(hwc_w.ex, hwc_w.ld), hwc_k2(r1, post), hwc_a(&ls_hwc_rsl[0]), 2u);
        }
        hwc_ops(&hwc_w, pt < 2u ? pt : 0u, busy);
    }
    const uint32_t rend = pt == 1u && plp->wpost.n != 0u && LS_HWC_KIND(plp->wpost.op[0]) == LS_HWC_RND_TAIL ? 1u : 0u;
    if (rend == 0u) {
        hwc_c32(&hwc_w, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_lastw));
    }
    if (rs - 8u < 4u) {
        hwc_c32(&hwc_w, (uint32_t) (uintptr_t) ls_sh.rs_tcp, hwc_a(&ls_sh.rs_todw[rs & 3u][0]));
    }
    if (pt < 2u) {
        hwc_ops(&hwc_w, pt, &plp->wpost);
    }
    if (rs == 0x0Du && (d & 3u) != 0u) {
        hwc_c8(&hwc_w, hwc_a(&hwc_k8[(d & 3u) << 2]),
               hwc_a(&pwm_hw->slice[LS_HWB_MASK_SLICE].csr) +
                   ((d & 0x80u) != 0u ? REG_ALIAS_CLR_BITS : REG_ALIAS_SET_BITS));
    }
    if (rs == 0x0Du && (d & 0x10u) != 0u) {
        hwc_c32(&hwc_w, hwc_k(1u << 16),
                hwc_a(&io_bank0_hw->io[LS_F4_MASK].ctrl) +
                    ((d & 0x80u) != 0u ? REG_ALIAS_CLR_BITS : REG_ALIAS_SET_BITS));
    }
    const uint32_t sp_wd = (rs == 0x04u || rs == 0x05u) ? 1u : 0u;
    if (rend != 0u) {
        hwc_via(&hwc_w, &hwc_rnd_end[2]);
    } else if (sp_wd != 0u) {
        hwc_c32(&hwc_w, hwc_a(&hwc_ser.next[2]), hwc_a(&dma_hw->ch[hwc_w.ld].read_addr));
    } else if (rs == 0x0Du && (d & 0x13u) != 0u) {
        hwc_w5_end(d);
    } else {
        if (rs == 0x0Du) {
            hwc_w5_free();
        }
        (hwc_rt != 0u && rs == 0x0Eu ? hwc_end : hwc_term)(&hwc_w);
    }
    if (pick != 0u) {
        hwc_tmp[4u * (pick - 1u) + 2u] = hwc_a(&hwc_pool[hwc_place(hwc_tmp_n)]) + 16u * pick + 4u;
        return hwc_commit(0);
    }
    return hwc_commit(hwc_rt != 0u && rs == 0x0Eu ? 0 : 1);
}
#define HWC_RT_NONE 0xFFFFFFFFu
static uint32_t hwc_rt_class(uint32_t rs, uint32_t d) {
    if (rs >= 4u && rs <= 7u) {
        return 0u;
    }
    if (rs == 0x0Eu || rs == 0x0Fu) {
        return d & 0x7Fu;
    }
    return HWC_RT_NONE;
}
static uint32_t hwc_rt_ix(uint32_t rs) {
    return rs <= 7u ? rs - 4u : rs - 0x0Eu + 4u;
}
static uint32_t hwc_rt_stub(uint32_t rs, uint32_t d, uint32_t prog) {
    hwc_tmp_n = 0u;
    if (rs >= 0x0Eu) {
        /* both at once: CNT has the write's level, and an INC's second write needs the pointer by the next rise */
        if (rs == 0x0Fu && (d & 0x61u) == 0x61u) {
            hwc_c32(&hwc_w, hwc_a(&io_bank0_hw->io[PIN_CNT].status), hwc_a(&ls_sh.hwc_cnt[1]));
        }
        hwc_tb(hwc_ctrl_n(hwc_w.ex, hwc_w.ld), hwc_rt_rsl[rs & 1u][hwc_rt_class(rs, d)], hwc_a(&ls_hwc_rsl[0]), 2u);
        if ((d & 8u) != 0u) {
            hwc_c32(&hwc_w, hwc_k(LS_HWB_A_INV << (rs & 1u)),
                    hwc_a(&pwm_hw->slice[LS_HWB_SLICE].csr) + REG_ALIAS_CLR_BITS);
        }
        hwc_c8(&hwc_w, hwc_a(&hwc_k8[d]), hwc_a(&ls_sh.hwc_cr) + (rs & 1u));
    } else {
        hwc_c8(&hwc_w, hwc_a(&hwc_k8[d]), hwc_a(&ls_sh.hwc_lat32[(rs >> 1) & 1u]) + (rs & 1u));
    }
    hwc_jump(&hwc_w, prog);
    return hwc_commit(0);
}
static uint32_t ls_hwc_build(uint32_t *tbl) {
    memset(hwc_pool, 0, sizeof hwc_pool);
    hwc_blk_n = 0u;
    hwc_k_lo = HWC_POOL_WORDS;
    hwc_jt_n = 0u;
    hwc_rt = 0u;
    memset(hwc_rt_prog, 0, sizeof hwc_rt_prog);
    hwc_memo_n = 0u;
    hwc_dmemo_n = 0u;
    hwc_failed = 0u;
    hwc_cmemo_n = 0u;
    hwc_busychk_list = 0u;
    hwc_tail_list = 0u;
    hwc_rsv_a = 0u;
    if (hwc_pg_build() == 0u) {
        hwc_failed = 1u;
    }
    if (hwc_pt_place(tbl) == 0u || hwc_pt_tables() == 0u) {
        hwc_failed = 1u;
    }
    for (uint32_t i = 0u; i < 256u; i++) {
        hwc_k8[i] = (uint8_t) i;
    }
    ls_sh.hwc_lat32[0] = 0xFFFFu;
    ls_sh.hwc_lat32[1] = 0xFFFFu;
    hwc_r.ld = LS_HWC_LDR_CH;
    hwc_r.ex = LS_HWC_EXR_CH;
    hwc_r.paced = LS_HWC_RQ_CH;
    hwc_idle_boot();
    ls_hwc_rs1 = ls_hwc_r_idle;
    ls_hwc_r1pre = hwc_tail();
    hwc_w.ld = LS_HWC_LDW_CH;
    hwc_w.ex = LS_HWC_EXW_CH;
    hwc_w.paced = LS_HWC_P_CH;
    (void) hwc_pt_lists();
    hwc_rnd_boot();
    hwc_rnd_watch();
    hwc_rnd_tail();
    hwc_ser_rlists();
    hwc_ser_wlists();
    hwc_w5_lists();
    for (uint32_t rs = 0u; rs < 16u; rs++) {
        for (uint32_t d = 0u; d < 256u; d++) {
            if (rs < 4u) {
                tbl[rs << 8 | d] = (rs & 1u) == 0u ? hwc_pa_list(rs, d) : hwc_pt_list[rs];
                continue;
            }
            if (rs == 0x0Cu) {
                tbl[rs << 8 | d] = hwc_ser_sdr_list(d);
                continue;
            }
            const uint32_t rc = hwc_rt_class(rs, d);
            if (rc != HWC_RT_NONE) {
                uint32_t *const cp = &hwc_rt_prog[hwc_rt_ix(rs)][rc];
                if (*cp == 0u) {
                    hwc_rt = 1u;
                    *cp = hwc_wprog(rs, d);
                    hwc_rt = 0u;
                }
                tbl[rs << 8 | d] = hwc_rt_stub(rs, d, *cp);
                continue;
            }
            tbl[rs << 8 | d] = hwc_wprog(rs, d);
        }
    }
    memcpy(hwc_tail_go, hwc_bc_go, sizeof hwc_tail_go);
    hwc_ser_cra();
    if (hwc_pg_check() == 0u) {
        hwc_failed = 1u;
    }
    if (hwc_failed == 0u) {
        hwc_pt_handover();
    }
    return hwc_failed == 0u ? 1u : 0u;
}
static void hwc_loader(uint32_t ld, uint32_t ex, uint32_t first) {
    dma_channel_claim(ld);
    dma_channel_config c = dma_channel_get_default_config(ld);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, true);
    channel_config_set_ring(&c, true, 4u);
    channel_config_set_irq_quiet(&c, true);
    channel_config_set_high_priority(&c, true);
    dma_channel_configure(ld, &c, (void *) &dma_hw->ch[ex].al1_ctrl, (const void *) (uintptr_t) first, 4u, false);
    dma_channel_claim(ex);
    dma_channel_config e = dma_channel_get_default_config(ex);
    channel_config_set_transfer_data_size(&e, DMA_SIZE_32);
    channel_config_set_read_increment(&e, false);
    channel_config_set_write_increment(&e, false);
    channel_config_set_irq_quiet(&e, true);
    dma_channel_configure(ex, &e, (void *) &hwc_sink, (const void *) &hwc_zero, 0u, false);
}
static void hwc_chan(uint32_t ch, uint32_t chain, volatile void *wr, const volatile void *rd, uint32_t n, bool inc) {
    dma_channel_claim(ch);
    dma_channel_config c = dma_channel_get_default_config(ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, inc);
    channel_config_set_write_increment(&c, inc);
    channel_config_set_chain_to(&c, chain);
    channel_config_set_irq_quiet(&c, true);
    channel_config_set_high_priority(&c, true);
    dma_channel_configure(ch, &c, wr, rd, n, false);
}
static void ls_hwc_start(uint32_t tbl0_list) {
    hwc_loader(LS_HWC_LDW_CH, LS_HWC_EXW_CH, tbl0_list);
    hwc_loader(LS_HWC_LDR_CH, LS_HWC_EXR_CH, ls_hwc_r_idle);
    hwc_chan(LS_HWC_SN2_CH, LS_HWC_SN2_CH, &hwc_snap_irq, &pio1->ints1, 1u, false);
    pio1->inte1 = 3u << (8u + LS_HWC_RUN_FLAG);
    hwc_chan(LS_HWC_SN1B_CH, LS_HWC_SN2_CH, &hwc_snap5[4], &pio1->rxf_putget[1][0], 1u, false);
    hwc_chan(LS_HWC_SN1_CH, LS_HWC_SN1B_CH, &hwc_snap5[0], &pio1->rxf_putget[0][0], 1u, false);
    hwc_chan(LS_HWC_T_CH, LS_HWC_SN1_CH, &dma_hw->ch[LS_HWC_LDW_CH].al3_read_addr_trig, &hwc_zero, 1u, false);
    dma_channel_claim(LS_HWC_P_CH);
    {
        dma_channel_config p = dma_channel_get_default_config(LS_HWC_P_CH);
        channel_config_set_transfer_data_size(&p, DMA_SIZE_32);
        channel_config_set_read_increment(&p, false);
        channel_config_set_write_increment(&p, false);
        channel_config_set_dreq(&p, pio_get_dreq(pio0, LS_WCNT_SM, false));
        channel_config_set_irq_quiet(&p, true);
        channel_config_set_high_priority(&p, true);
        dma_channel_configure(LS_HWC_P_CH, &p, (void *) &dma_hw->ch[LS_HWC_T_CH].al3_read_addr_trig,
                              (const void *) &pio0->rxf[LS_WCNT_SM], 1u, true);
    }
    hwc_chan(LS_HWC_TR_CH, LS_HWC_TR_CH, &dma_hw->ch[LS_HWC_LDR_CH].al3_read_addr_trig, &ls_hwc_rs1, 1u, false);
    dma_channel_claim(LS_HWC_RQ_CH);
    {
        dma_channel_config r = dma_channel_get_default_config(LS_HWC_RQ_CH);
        channel_config_set_transfer_data_size(&r, DMA_SIZE_32);
        channel_config_set_read_increment(&r, false);
        channel_config_set_write_increment(&r, false);
        channel_config_set_dreq(&r, pio_get_dreq(pio1, LS_HWC_RISE_SM, false));
        channel_config_set_chain_to(&r, LS_HWC_TR_CH);
        channel_config_set_irq_quiet(&r, true);
        channel_config_set_sniff_enable(&r, true);
        dma_sniffer_enable(LS_HWC_RQ_CH, DMA_SNIFF_CTRL_CALC_VALUE_SUM, true);
        channel_config_set_high_priority(&r, true);
        dma_channel_configure(LS_HWC_RQ_CH, &r, (void *) &hwc_sink, (const void *) &pio1->rxf[LS_HWC_RISE_SM], 1u,
                              true);
    }
}
static void HWC_OS HWC_SECTION(".scratch_x.hwc_w5") __attribute__((noinline)) hwc_w5_free(void) {
    hwc_c32(&hwc_w, hwc_k(1u << LS_W0D_FLAG), hwc_a(&pio2->irq));
    hwc_c32(&hwc_w, hwc_a(&hwc_zero), hwc_a(&ls_w5_rel));
}
/* A mask counts a fall after its write: the asserters decide first.  A clear straight after another $0D write counts
 * a cycle sooner: ls_w5_rel is 0 (both measured on two 6526s). */
static void __attribute__((noinline, used)) HWC_OS HWC_SECTION(".scratch_x.hwc_w5") hwc_w5_lists(void) {
    ls_w5_f4n = 0u;
    for (uint32_t i = 0u; i < 16u; i++) {
        const uint32_t m = i & 7u, al = (i & 8u) != 0u ? REG_ALIAS_CLR_BITS : REG_ALIAS_SET_BITS;
        hwc_w5_list[i] = 0u;
        if (m == 0u) {
            continue;
        }
        hwc_tmp_n = 0u;
        uint32_t f = 0u;
        hwc_c32(&hwc_w, (i & 8u) != 0u ? hwc_k(1u << LS_W0D_FLAG) : hwc_a(&ls_w5_rel), hwc_a(&pio2->irq));
        for (uint32_t b = 0u; b < 3u; b++) {
            if ((m & (1u << b)) != 0u) {
                const uint32_t sm = b == 0u ? LS_ASS_SM_A : b == 1u ? LS_ASS_SM_B : LS_ASS_SM_C;
                if (b == 2u) {
                    f = hwc_tmp_n + 2u;
                }
                hwc_c32(&hwc_w, hwc_k(LS_ASS_SINK), hwc_a(&pio2->sm[sm].pinctrl) + al);
            }
        }
        hwc_w5_free();
        hwc_term(&hwc_w);
        hwc_w5_list[i] = hwc_commit(0);
        if ((m & 4u) != 0u && ls_w5_f4n < 8u) {
            ls_w5_f4dst[ls_w5_f4n++] = (hwc_w5_list[i] + 4u * f) | ((i & 8u) != 0u ? 1u : 0u);
        }
    }
}
static void __attribute__((noinline, used)) HWC_OS HWC_SECTION(".scratch_x.hwc_w5") hwc_w5_end(uint32_t d) {
    hwc_jump(&hwc_w, hwc_w5_list[((d & 0x80u) != 0u ? 8u : 0u) | (d & 3u) | ((d >> 2) & 4u)]);
}

#endif
