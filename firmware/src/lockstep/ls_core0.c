/* PicoCIA: Core 0: starts the board, then steps the CIA model once a bus cycle.  No interrupts, and never prints.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */

#include <stdbool.h>
#include <stdint.h>

#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/gpio.h>
#include <hardware/pio.h>
#include <hardware/structs/busctrl.h>
#include <hardware/structs/m33.h>
#include <hardware/structs/nvic.h>
#include <hardware/structs/sio.h>
#include <hardware/sync.h>
#include <hardware/timer.h>
#include <hardware/vreg.h>
#include <pico/multicore.h>
#include <pico/platform.h>

#include "ls_console.h"
#include "bus_pins.h"

#include <hardware/structs/io_bank0.h>
struct ls_loop;
static void ls_hwt_cmd_hw(struct ls_loop *L, uint32_t t);
#define LS_HWT_CMD(L, t) ls_hwt_cmd_hw((L), (t))
#include <hardware/pwm.h>
#include <hardware/structs/pwm.h>
static void ls_hwb_write_hw(struct ls_loop *L);
static void ls_hwb_tick_hw(struct ls_loop *L);
static void ls_hwb_clr_all_hw(struct ls_loop *L);
#define LS_HWT_CLEAN_SET(L)  ls_hwb_write_hw(L)
#define LS_HWB_CLEAN_TICK(L) ls_hwb_tick_hw(L)
#define LS_HWT_CLEAN_CLR(L)  ls_hwb_clr_all_hw(L)
#define LS_TOD_LEVEL()       ((LS_RD(sio_hw->gpio_in) >> PIN_TOD) & 1u)
#define LS_TOD_WATCH(hi)                                                                                       \
    hw_write_masked(&pwm_hw->slice[LS_HWT_TOD_SLICE].csr,                                                      \
                    (uint32_t) ((hi) != 0u ? PWM_DIV_B_FALLING : PWM_DIV_B_RISING) << PWM_CH0_CSR_DIVMODE_LSB, \
                    PWM_CH0_CSR_DIVMODE_BITS)
#define LS_HWB_OWE_RC       (1u << 3)
#define LS_HWB_OWE_LAP      (1u << 24)
#define LS_O_REFRESH(L)     (((const uint8_t *) &(L)->hwb_owed)[3])
#define LS_O_REFRESH_SET(L) (((uint8_t *) &(L)->hwb_owed)[3] = 1u)
typedef struct {
    uint32_t off, force;
    uint32_t ex[2], pin[2];
} ls_f4_t;
extern ls_f4_t ls_f4;
static uint32_t ls_f4_onset(struct ls_loop *L, uint32_t n);
static uint32_t ls_f4_low(void);
static void ls_f4_take(void);
static void ls_f4_pull(uint32_t t1);
static void ls_f4_front(uint32_t sm, uint32_t label);
static void ls_hwb_icr_move(struct ls_loop *L);
static void ls_fl_icr(struct ls_loop *L);
static void ls_f4_icr(struct ls_loop *L);
#define LS_HWB_ICR_TURN(L)  ls_f4_icr(L)
#define LS_HWB_OWE_TNT      (1u << 6)
#define LS_HW_HI_OE_SET(m)  LS_WR(sio_hw->gpio_hi_oe_set, (m))
#define LS_HW_HI_OE_CLR(m)  LS_WR(sio_hw->gpio_hi_oe_clr, (m))
#define LS_HW_HI_OUT_CLR(m) LS_WR(sio_hw->gpio_hi_clr, (m))
static inline uint32_t ls_out_landed_hw(const struct ls_loop *L);
static uint32_t ls_out_rel_ahead_hw(const struct ls_loop *L, uint32_t n);

#include "ls_board.h"
#include "ls_sw_boot.h"
#include "ls_reg.h"
#include "ls_turn.h"
#include "ls_csqa.pio.h"
#include "ls_eng_h.pio.h"
#include "ls_dec10.pio.h"
#include "ls_pcd.pio.h"
_Static_assert(ls_dec10_LS_PC_FLAG == LS_PC_FLAG && ls_pcd_LS_PC_FLAG == LS_PC_FLAG,
               "ls_board.h's /PC flag is the programs'");
#define LS_PC_PROGRAM ls_pcd_program
#include "ls_ass10.pio.h"
#include "ls_ass10n.pio.h"
_Static_assert(ls_ass10n_offset_top == ls_ass10_offset_top && ls_ass10n_offset_ffe == ls_ass10_offset_ffe &&
                   ls_ass10n_wrap_target == 8 && ls_ass10_wrap_target == 4,
               "the two asserters start alike");
_Static_assert(ls_ass10_LS_W0D_FLAG == LS_W0D_FLAG, "ls_board.h's $0D-write flag is the asserters'");
#define LS_ASS_PROGRAM    ls_ass10_program
#define LS_ASS_DEFAULT(o) ls_ass10_program_get_default_config(o)
#define LS_ASS_OFF_TOP    ls_ass10_offset_top
#define LS_ASS_OFF_FFE    ls_ass10_offset_ffe
#include "ls_hwc.h"
#define LS_ENG_PROGRAM    ls_eng_h_program
#define LS_ENG_OFFSET_TOP ls_eng_h_offset_top
#define LS_ENG_DEFAULT(o) ls_eng_h_program_get_default_config(o)
_Static_assert(ls_eng_h_offset_st == LS_HWC_ENG_ST && ls_eng_h_offset_w0 == LS_HWC_ENG_W0 &&
                   ls_eng_h_offset_top == LS_HWC_ENG_TOP && ls_eng_h_offset_rise == LS_HWC_ENG_RISE &&
                   ls_eng_h_offset_held == LS_HWC_ENG_HELD,
               "ls_hwc.h's engine addresses are ls_eng_h.pio's");
#define LS_DEC_PROGRAM    ls_dec10_program
#define LS_DEC_OFFSET_TOP ls_dec10_offset_top
#define LS_DEC_DEFAULT(o) ls_dec10_program_get_default_config(o)
#define LS_PIO1_GPIO_BASE LS_HWB_PIO1_BASE

ls_shared_t __scratch_y("ls_shared") __attribute__((aligned(32))) ls_sh;
ls_loop_t __scratch_y("ls_loop") ls_loop;
ls_tod_t ls_tod_q;

volatile uint32_t ls_loop_us;
LS_CON(volatile ls_con_t ls_con;)
volatile uint32_t ls_ready;
volatile uint32_t ls_isr_armed;

uint32_t __attribute__((aligned(LS_RING_WORDS * 4u))) __not_in_flash("cap_ring") cap_ring[LS_RING_WORDS];
_Static_assert(LS_CAP_XFERS % LS_RING_WORDS == 0u, "run length is a whole number of rings");
_Static_assert(LS_SP_LAP_LEN == LS_CAP_XFERS, "ls_sp_due.h's copy of the capture's run length");

_Static_assert(LS_RING_WORDS == 4096u, "the progress checks number ring slots mod 4096");

typedef struct {
    PIO pio;
    uint sm;
    int ch;
    int ch_restart;
    uint32_t *ring;
    volatile uint32_t *base_addr;
} cap_window_t;

static volatile uint32_t cap_ring_base_addr;
static cap_window_t cap_win;

#define ALIGN_MAX_ATTEMPTS 16u
#define ALIGN_SETTLE_US    5

static void boot_stop0(void) {
    __dmb();
    while (true) {
        tight_loop_contents();
    }
}
#define boot_fatal(msg)               \
    do {                              \
        LS_CON(ls_con.fatal = (msg);) \
        boot_stop0();                 \
    } while (0)

#ifndef LS_HOST
/* Output value 0, so no open-drain line can be driven high.  /IRQ's gate starts low (released). */
static void pads_init(void) {
    static const uint8_t bus_pins[] = {
        PIN_TOD,     PIN_PA0,    PIN_PA0 + 1, PIN_PA0 + 2, PIN_PA0 + 3, PIN_PA0 + 4, PIN_PA0 + 5, PIN_PA0 + 6,
        PIN_PA0 + 7, PIN_PB0,    PIN_PB0 + 1, PIN_PB0 + 2, PIN_PB0 + 3, PIN_PB0 + 4, PIN_PB0 + 5, PIN_PB0 + 6,
        PIN_PB0 + 7, PIN_PC,     PIN_PHI2,    PIN_D0,      PIN_D0 + 1,  PIN_D0 + 2,  PIN_D0 + 3,  PIN_D0 + 4,
        PIN_D0 + 5,  PIN_D0 + 6, PIN_D0 + 7,  PIN_RW,      PIN_RS0,     PIN_RS0 + 1, PIN_RS0 + 2, PIN_RS0 + 3,
        PIN_CS,      PIN_CNT,    PIN_SP,      PIN_FLAG,    PIN_RES,
    };
    for (size_t i = 0u; i < sizeof bus_pins / sizeof bus_pins[0]; i++) {
        const uint pin = bus_pins[i];
        gpio_init(pin);
        gpio_put(pin, false);
        gpio_set_dir(pin, GPIO_IN);
    }
    gpio_init(PIN_IRQ);
    gpio_put(PIN_IRQ, false);
    gpio_set_dir(PIN_IRQ, GPIO_OUT);
}
#endif

#ifndef LS_HOST
static void ports_to_sio(void) {
    for (uint i = 0u; i < 8u; i++) {
        gpio_set_function(PIN_PA0 + i, GPIO_FUNC_SIO);
        gpio_put(PIN_PA0 + i, false);
        gpio_set_dir(PIN_PA0 + i, GPIO_IN);
        gpio_set_function(PIN_PB0 + i, GPIO_FUNC_SIO);
        gpio_put(PIN_PB0 + i, false);
        gpio_set_dir(PIN_PB0 + i, GPIO_IN);
    }
}
#endif

#ifndef LS_HOST
static void capture_arm(const cap_window_t *w) {
    dma_channel_config c = dma_channel_get_default_config((uint) w->ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, true);
    channel_config_set_ring(&c, true, LS_RING_BITS + 2u);
    channel_config_set_dreq(&c, pio_get_dreq(w->pio, w->sm, false));
    channel_config_set_chain_to(&c, (uint) w->ch_restart);
    dma_channel_configure((uint) w->ch, &c, w->ring, &w->pio->rxf[w->sm], LS_CAP_XFERS, false);

    dma_channel_config r = dma_channel_get_default_config((uint) w->ch_restart);
    channel_config_set_transfer_data_size(&r, DMA_SIZE_32);
    channel_config_set_read_increment(&r, false);
    channel_config_set_write_increment(&r, false);
    dma_channel_configure((uint) w->ch_restart, &r, &dma_channel_hw_addr((uint) w->ch)->al2_write_addr_trig,
                          (const void *) w->base_addr, 1, false);

    dma_channel_start((uint) w->ch);
}
#endif

#ifndef LS_HOST
static void capture_disarm(const cap_window_t *w) {
    hw_clear_bits(&dma_hw->ch[(uint) w->ch].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    hw_clear_bits(&dma_hw->ch[(uint) w->ch_restart].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_channel_abort((uint) w->ch);
    dma_channel_abort((uint) w->ch_restart);
}
#endif

#define LS_CAP_RESTART_CH 1u
#define LS_CAP_CH         0u
#define LS_MAIN_TC        (&dma_hw->ch[LS_CAP_CH].transfer_count)
#ifndef LS_HOST
static void capture_claim(cap_window_t *w) {
    dma_channel_claim(LS_CAP_CH);
    dma_channel_claim(LS_CAP_RESTART_CH);
    w->ch = (int) LS_CAP_CH;
    w->ch_restart = (int) LS_CAP_RESTART_CH;
}
#endif

_Static_assert(LS_ENG_SM_A == 0u && LS_ENG_SM_B == 1u && LS_HWC_RISE_SM == 2u && LS_ENG_SM_P == 3u,
               "pio1: SM t is timer t's engine, SM2 the rise trigger, SM3 the end of PB7's pulse");
_Static_assert(PIN_PB0 + 7 < 48 && PIN_PHI2 == 20 && LS_HWB_CLEAN_A == 46u && LS_HWB_CLEAN_B == 47u &&
                   LS_HWB_MSD == 40u && LS_HWB_MASK_A == 44u && LS_HWB_MASK_B == 45u && LS_HWB_MASK_NONE == 19u &&
                   LS_HWB_FLAG_A == 40u && LS_HWB_FLAG_B == 41u && LS_HWB_SD == 42u && PIN_IRQ == 39 && PIN_PC == 18,
               "the internal lines, inside pio1's and pio2's window (base 16)");

static inline uint32_t ls_hwt_phi2(void) {
    return (LS_RD(sio_hw->gpio_in) >> PIN_PHI2) & 1u;
}

extern ls_sp_t ls_sp;
extern volatile uint32_t ls_sp_rc, ls_sp_due2;
#define LS_SP_FN         __attribute__((noinline, cold, section(".ls_pa_text")))
#define LS_SP_CTR()      (LS_RD(pwm_hw->slice[LS_CNTS_SLICE].ctr))
#define LS_SP_CTR_SET(v) LS_WR(pwm_hw->slice[LS_CNTS_SLICE].ctr, (v))
#define LS_SP_CNT_HI()   ((LS_RD(sio_hw->gpio_hi_in) >> (PIN_CNT - 32u)) & 1u)
#define LS_SP_WAIT_CLK   (8u * ((uint32_t) (PICOCIA_SYS_CLOCK_KHZ) / 980u))
#define LS_SP_PH_SCAN    64u

static inline __attribute__((always_inline)) void ls_sp_dmb(void) {
    LS_DMB();
}
static inline __attribute__((always_inline)) void ls_sp_settle(void) {
    const uint32_t t0 = LS_CYCCNT();
    while ((uint32_t) (LS_CYCCNT() - t0) < 16u) {
    }
}
static inline __attribute__((always_inline)) void ls_sp_slice_run(uint32_t sio) {
    if (ls_sp_slice_on(sio) != 0u) {
        LS_SET_BITS(pwm_hw->slice[LS_CNTS_SLICE].csr, PWM_CH0_CSR_EN_BITS);
    } else {
        LS_CLR_BITS(pwm_hw->slice[LS_CNTS_SLICE].csr, PWM_CH0_CSR_EN_BITS);
    }
    ls_sp_dmb();
}
/* CNT holds a level for two bus cycles or more (datasheet). */
static void LS_SP_FN ls_sp_phase(uint32_t base, uint32_t model, uint32_t set) {
    for (uint32_t tries = 0u; tries < 4u; tries++) {
        const uint32_t c0 = LS_SP_CTR() & 0xFFFFu;
        const uint32_t h1 = LS_SP_CNT_HI();
        ls_sp_settle();
        const uint32_t tc = *LS_MAIN_TC;
        const uint32_t n = ((0u - tc - 1u) - base) & (LS_RING_WORDS - 1u);
        if (n > (set != 0u ? LS_RING_WORDS - 64u : LS_SP_PH_SCAN)) {
            return;
        }
        uint32_t lv;
        const uint32_t rises = ls_sp_rises(cap_ring, LS_RING_WORDS - 1u, base, n, LS_CAP_CNT_BIT, &lv);
        const uint32_t want = ls_sp_phase_target(model, rises, h1, lv);
        const uint32_t c1 = LS_SP_CTR() & 0xFFFFu;
        if (c1 != c0 && (set == 0u || tries < 3u)) {
            continue;
        }
        const uint32_t wr = (set != 0u || c1 != want) ? 1u : 0u;
        if (wr != 0u) {
            LS_SP_CTR_SET(want);
            ls_sp_dmb();
        }
        const uint32_t h2 = LS_SP_CNT_HI();
        const uint32_t c2 = LS_SP_CTR() & 0xFFFFu;
        if (h1 == h2 && c2 == want) {
            return;
        }
    }
}
static uint32_t LS_SP_FN ls_sp_model(void) {
    return (ls_sh.s.ser >> R_IN_COUNT) & 7u;
}
static void LS_SP_FN ls_sp_fix8(uint32_t base) {
    if (ls_sp.setup == 0u) {
        return;
    }
    const uint32_t t0 = LS_CYCCNT();
    while ((((0u - *LS_MAIN_TC - 1u) - base) & (LS_RING_WORDS - 1u)) == 0u) {
        if ((uint32_t) (LS_CYCCNT() - t0) > 1000u) {
            return;
        }
    }
    ls_sp_dmb();
    const uint32_t rec = ls_sh.rs_due_sp;
    const uint32_t fixed = ls_sp_fix_value(rec, base, LS_RING_WORDS);
    if (fixed != 0u && ls_sh.rs_due_sp == rec) {
        ls_sh.rs_due_sp = fixed;
        ls_sp_dmb();
    }
}
extern volatile uint32_t *ls_hwc_stamp_wr;
static void LS_SP_FN ls_sp_stamp_to(volatile uint32_t *w) {
    if (ls_hwc_stamp_wr != NULL) {
        *ls_hwc_stamp_wr = (uint32_t) (uintptr_t) w;
        ls_sp_dmb();
    }
}
static void LS_SP_FN ls_sp_stamp_first(void) {
    ls_sp_stamp_to(&ls_sh.rs_due_sp);
    const uint32_t next = ls_sp_due2;
    if (next != 0u) {
        if (ls_sh.rs_due_sp == 0u) {
            ls_sh.rs_due_sp = next;
        }
        ls_sp_due2 = 0u;
        ls_sp_dmb();
    }
}
/* Done at boot: the board can miss the /RES of a C64 switched on with it. */
static void ls_sp_setup(void) {
    if (ls_sp.setup == 0u) {
        dma_channel_abort(LS_CNTS_CH);
        dma_channel_set_read_addr(LS_CNTS_CH, LS_MAIN_TC, false);
        dma_channel_set_write_addr(LS_CNTS_CH, &ls_sh.rs_due_sp, false);
        dma_channel_set_trans_count(LS_CNTS_CH, dma_encode_endless_transfer_count(), true);
        LS_SET_BITS(pwm_hw->slice[LS_CNTS_SLICE].csr, PWM_CH0_CSR_EN_BITS);
        ls_sp.setup = 1u;
    }
}
/* The sniffer's count steps later: a late stamp still reads its own cycle. */
static void LS_SP_FN ls_sp_count_sync(void) {
    const uint32_t k = *LS_MAIN_TC, t0 = LS_CYCCNT();
    uint32_t n = k;
    while (n == k) {
        if ((uint32_t) (LS_CYCCNT() - t0) > LS_SP_WAIT_CLK) {
            return;
        }
        n = *LS_MAIN_TC;
    }
    if (dma_hw->sniff_data != n + 1u) {
        dma_hw->sniff_data = n + 1u;
        ls_sp_dmb();
    }
}
static void LS_SP_FN ls_sp_res(void) {
    ls_sp_setup();
    ls_sp_count_sync();
    ls_sp_slice_run(0u);
    LS_SP_CTR_SET(0u);
    ls_sp_dmb();
    ls_sp_due2 = 0u;
    ls_sp_stamp_first();
    ls_sh.rs_due_sp = 0u;
    ls_sh.rs_due_al = 0u;
    ls_sp.sio_seen = 0u;
    ls_sp.pub_ok = 0u;
    ls_sp.note_ok = 0u;
}
/* Slice 9 counted during /RES. */
static void LS_SP_FN ls_sp_release(ls_loop_t *L) {
    if (ls_sp.setup == 0u) {
        return;
    }
    ls_sp_phase(L->now + L->wskew, ls_sp_model(), 1u);
    ls_sp_dmb();
    ls_sh.rs_due_sp = 0u;
    ls_sh.rs_due_al = 0u;
}
extern uint32_t ls_sp_rst_raised;
static uint32_t ls_sp_rst_seen;
static void LS_SP_FN ls_sp_cmd(ls_loop_t *L) {
    const uint32_t sio = ls_sh.rs_cnt_sio;
    if (sio == ls_sp.sio_seen || ls_sp.setup == 0u) {
        return;
    }
    ls_sp.sio_seen = sio;
    ls_sp.pub_ok = 0u;
    ls_sp_slice_run(sio);
    if (sio != 0u) {
        ls_sp_count_sync();
        LS_SP_CTR_SET(0u);
        ls_sp_dmb();
    } else {
        ls_sp_phase(L->now - 1u + L->wskew, ls_sp_model(), 1u);
    }
}
/* s: the stamp to replace, 0 for none. */
static void LS_SP_FN ls_sp_check(uint32_t wl, uint32_t s) {
    if (ls_sp.note_ok != 0u && (int32_t) (ls_sp.note - wl) > 0) {
        return;
    }
    const uint32_t rc0 = ls_sp_rc;
    ls_sp_dmb();
    if (ls_sh.rs_due_sp != s) {
        return;
    }
    ls_sp_dmb();
    const uint32_t k = *LS_MAIN_TC;
    const uint32_t t0 = LS_CYCCNT();
    while (ls_cnt_diff(*LS_MAIN_TC, k - 2u) > 0) {
        if ((uint32_t) (LS_CYCCNT() - t0) > LS_SP_WAIT_CLK) {
            return;
        }
    }
    const uint32_t n = ((0u - *LS_MAIN_TC - 1u) - wl) & (LS_RING_WORDS - 1u);
    if (n > LS_RING_WORDS - 64u) {
        return;
    }
    for (uint32_t j = 1u; j <= n; j++) {
        if (ls_sp_word_served3(cap_ring[(wl + j) & (LS_RING_WORDS - 1u)], LS_CAP_BIT(PIN_CS), LS_CAP_BIT(PIN_RW),
                               LS_CAP_RS_SHIFT, LS_CAP_D_SHIFT) != 0u) {
            ls_sp.note = wl + j;
            ls_sp.note_ok = 1u;
            return;
        }
    }
    ls_sp_dmb();
    const uint32_t s2 = ls_sh.rs_due_sp;
    const uint32_t rc2 = ls_sp_rc;
    if (s2 == s && rc2 == rc0) {
        ls_sh.rs_due_sp = ls_sp_publish_value(*LS_MAIN_TC);
    }
}
static void LS_SP_FN ls_sp_late(ls_loop_t *L) {
    /* in output mode the flag comes from the stamp */
    if ((LS_STEP_IMG(&ls_sh.s)[14] & 0x40u) != 0u || ls_sp_late_check(ls_sp.pub_ok, ls_sh.rs_due_sp) == 0u) {
        return;
    }
    ls_sp_check(L->now + L->wskew, 0u);
}
extern volatile uint32_t ls_sp_al_rcnt;
/* If a read clears the word meanwhile, its count moves, and what it cleared was served. */
static void LS_SP_FN ls_al_put(uint32_t bits) {
    const uint32_t rcnt = ls_sp_al_rcnt;
    ls_sp_settle();
    const uint32_t add = ls_al_due_word(bits, ls_sh.s.st >> S_MASK_SHIFT);
    ls_sh.rs_due_al |= add;
    ls_sp_dmb();
    if (ls_sp_al_rcnt != rcnt) {
        ls_sh.rs_due_al = add;
        ls_sp_dmb();
    }
}
/* k: the word in hand.  A later read may have shown them. */
static void LS_SP_FN ls_al_late(uint32_t k, uint32_t bits) {
    ls_sp_dmb();
    const uint32_t rec = ls_sh.rs_due_al;
    if ((rec & bits) != 0u) {
        return;
    }
    ls_sp_dmb();
    const uint32_t rcnt = ls_sp_al_rcnt;
    ls_sp_dmb();
    const uint32_t tc = *LS_MAIN_TC;
    const uint32_t n = ((0u - tc - 1u) - k) & (LS_RING_WORDS - 1u);
    if (n > LS_RING_WORDS - 64u) {
        return;
    }
    if (ls_al_republish(rec, bits, rcnt, tc, ls_cnt_of_word(tc, n)) != 0u) {
        ls_al_put(bits);
    }
}
static uint32_t LS_SP_FN ls_sp_held(ls_loop_t *L, uint32_t d, uint32_t want) {
    if ((d ^ want) != 0x08u) {
        return 0u;
    }
    ls_sp_dmb();
    const uint32_t rec = ls_sh.rs_due_sp;
    const uint32_t tc = *LS_MAIN_TC;
    const uint32_t n = ((0u - tc - 1u) - (L->now + L->wskew)) & (LS_RING_WORDS - 1u);
    return (rec != 0u && n <= LS_RING_WORDS - 64u && ls_sp_due(rec, ls_cnt_of_word(tc, n)) == 0u) ? 1u : 0u;
}
static uint32_t __attribute__((noinline, cold, section(".ls_fl_text"))) ls_sp_line(ls_loop_t *L, uint32_t d,
                                                                                   uint32_t want) {
    const uint32_t late = want & ~d & (0x0Cu | (ls_f4.force != 0u ? LS_FL_DUE_BIT : 0u));
    const uint32_t held = (late == 0x08u) ? ls_sp_held(L, d, want) : 0u;
    if (late == 0u) {
        return 1u;
    }
    guard4(&ls_sh.s, d | (want & 0x13u & ~late));
    if ((late & 0x14u) != 0u) {
        ls_al_late(L->now + L->wskew, late & 0x14u);
    }
    if (held != 0u) {
        return 0u;
    }
    if ((late & 0x08u) != 0u) {
        ls_sp_late(L);
    }
    return 0u;
}
static void LS_SP_FN ls_sp_guarded(ls_loop_t *L, uint32_t d, uint32_t want) {
    if ((want & ~d & 0x04u) != 0u) {
        ls_al_late(L->now + L->wskew, LS_AL_DUE_BIT);
    }
    if ((want & ~d & 0x08u) != 0u) {
        ls_sp_late(L);
    }
}
_Static_assert(LS_WR_AHEAD_MAX == LS_RING_WORDS, "a write is ahead of Core 0 by the ring at most");
static void LS_SP_FN ls_sp_rise(ls_loop_t *L, uint32_t m) {
    if (ls_sp.setup == 0u || ls_sh.rs_cnt_sio != 0u || (LS_STEP_IMG(&ls_sh.s)[14] & 0x40u) != 0u ||
        (m & (LS_CAP_CS | LS_CAP_RW)) == 0u) {
        return;
    }
    ls_sp_phase(L->now + L->wskew, ls_sp_model() + 1u, 0u);
}
/* A read that Core 1 has just served may have cleared the stamp. */
static void LS_SP_FN ls_sp_stamp_next(void) {
    ls_sp_stamp_to(&ls_sp_due2);
    if (ls_sh.rs_due_sp == 0u) {
        ls_sp_stamp_first();
    }
}
static void LS_SP_FN ls_sp_icr(ls_loop_t *L, uint32_t seen) {
    const uint32_t icr = LS_STEP_IMG(&ls_sh.s)[13];
    const uint32_t rise = icr & ~seen;
    if ((rise & LS_AL_DUE_BIT) != 0u && ls_sp.setup != 0u) {
        ls_al_put(LS_AL_DUE_BIT);
    }
    if ((rise & LS_FL_DUE_BIT) != 0u && ls_sp.setup != 0u && ls_f4_low() != 0u) {
        ls_al_late(L->now - 1u + L->wskew, LS_FL_DUE_BIT);
    }
    if ((seen & ~icr & 0x08u) != 0u) {
        ls_sp.pub_ok = 0u;
        ls_sp_stamp_first();
    }
    if ((icr & ~seen & 0x08u) == 0u || ls_sp.setup == 0u) {
        return;
    }
    const uint32_t rst = ls_sp_rst_raised != ls_sp_rst_seen ? 1u : 0u;
    ls_sp_rst_seen = ls_sp_rst_raised;
    if ((LS_STEP_IMG(&ls_sh.s)[14] & 0x40u) != 0u) {
        /* the DMA stamps no flag that a restart raises */
        if (rst == 0u) {
            ls_sp_stamp_next();
            return;
        }
        ls_sp_dmb();
        ls_sh.rs_due_sp = ls_sp_ahead_value(LS_RS_TC_NEXT(L) + 1u);
        ls_sp_dmb();
        ls_sp.pub_ok = 1u;
    } else {
        ls_sp.pub_ok = 0u;
        if (rst != 0u) {
            ls_sp_dmb();
            ls_sh.rs_due_sp = ls_sp_publish_value(*LS_MAIN_TC);
            ls_sp_dmb();
            ls_sp.pub_ok = 1u;
            return;
        }
        ls_sp_phase(L->now - 1u + L->wskew, ls_sp_model(), 0u);
    }
}
/* A stamp's age can only run to a lap. */
static void LS_SP_FN ls_sp_lap(ls_loop_t *L) {
    const uint32_t s = ls_sh.rs_due_sp;
    if (ls_sp_shown(ls_sp_due2, *LS_MAIN_TC) != 0u) {
        ls_sp_due2 = 0u;
    }
    if (ls_sp.setup == 0u || ls_sp_shown(s, *LS_MAIN_TC) == 0u) {
        return;
    }
    ls_sp.note_ok = 0u;
    ls_sp_check(L->now - 1u + L->wskew, s);
}
static void __attribute__((noinline)) ls_hwt_cmd_hw(ls_loop_t *L, uint32_t t) {
    L->hwb_owed |= LS_HWB_OWE_RC;
    if (t == 0u) {
        ls_sp_cmd(L);
    }
}

static uint32_t ls_hwb_dec_top;
static void __attribute__((noinline, cold, section(".ls_fa_text"))) ls_hwb_force_undo(void) {
    pio_set_sm_mask_enabled(pio2, 1u << LS_ASS_SM_C, false);
    pio_restart_sm_mask(pio2, 1u << LS_ASS_SM_C);
    ls_f4_front(LS_ASS_SM_C, LS_ASS_OFF_TOP);
    LS_WR(pio1->irq, 1u << LS_HWB_ONSET_FLAG);
    pio_set_sm_mask_enabled(pio2, 1u << LS_ASS_SM_C, true);
    __dsb();
}
#define LS_HWB_WIN (((uint32_t) (((uint64_t) PICOCIA_SYS_CLOCK_KHZ * 470u) / 1000000u)) - 10u)
_Static_assert(LS_HWB_WIN > 60u, "the force's window at this clock");
/* A phi2 fall meanwhile undoes it. */
static void __attribute__((noinline, section(".ls_fa_text"))) ls_hwb_force_win(ls_loop_t *L) {
    const uint32_t n = ls_out_landed_hw(L);
    if (n > LS_OUT_BEHIND || ls_out_rel_ahead_hw(L, n) != 0u) {
        return;
    }
    if (ls_f4_onset(L, n) == 0u) {
        return;
    }
    const uint32_t t0 = LS_CYCCNT();
    while ((ls_hwt_phi2() != 0u || LS_RD(pio2->sm[LS_OUT_DEC_SM].addr) != ls_hwb_dec_top) &&
           (uint32_t) (LS_CYCCNT() - t0) < 2u * LS_HWB_WIN) {
    }
    const uint32_t t1 = LS_CYCCNT();
    const uint32_t pc = LS_RD(pio2->sm[LS_OUT_DEC_SM].addr) - ls_hwb_dec_top;
    const uint32_t h1 = ls_hwt_phi2();
    const uint32_t n2 = ls_out_landed_hw(L);
    uint32_t bad =
        pc > 1u || (LS_RD(sio_hw->gpio_hi_in) & (1u << (LS_HWB_SD - 32u))) != 0u || n2 < n || n2 > LS_OUT_BEHIND ? 1u
                                                                                                                 : 0u;
    for (uint32_t k = n + 1u; k <= n2 && bad == 0u; k++) {
        bad = ls_out_releases(cap_ring[(L->o_idx + k) & (LS_RING_WORDS - 1u)]);
    }
    if (bad != 0u) {
        return;
    }
    if (ls_f4.force == 0u) {
        if (h1 == 0u) {
            ls_f4_pull(t1);
        }
        return;
    }
    LS_WR(pio1->irq_force, 1u << LS_HWB_ONSET_FLAG);
    __dsb();
    const uint32_t ts = LS_CYCCNT();
    while ((uint32_t) (LS_CYCCNT() - ts) < 8u) {
    }
    const uint32_t h2 = ls_hwt_phi2();
    const uint32_t dt = LS_CYCCNT() - t1;
    if (dt >= LS_HWB_WIN || (h1 != 0u && h2 == 0u)) {
        ls_hwb_force_undo();
        return;
    }
    L->hwb_owed &= ~LS_HWB_OWE_RC;
}
static void ls_hwb_reconcile(ls_loop_t *L) {
    if (ls_hwt_phi2() != 0u || LS_RD(pio2->sm[LS_OUT_DEC_SM].addr) != ls_hwb_dec_top) {
        return;
    }
    const uint32_t n = ls_out_landed_hw(L);
    if (n > LS_OUT_BEHIND || ls_out_rel_ahead_hw(L, n) != 0u) {
        return;
    }
    const uint32_t hi = LS_RD(sio_hw->gpio_hi_in);
    if ((hi & (1u << (LS_HWB_SD - 32u))) != 0u) {
        return;
    }
    const ls3_t *const s = &ls_sh.s;
    const uint32_t icr = s->img.b[13];
    if ((icr & 0x10u) != 0u) {
        ls_f4_take();
    }
    if ((icr & 0x1Cu) == 0x08u && ls_sp_early(ls_sh.rs_due_sp, *LS_MAIN_TC) != 0u) {
        return;
    }
    const uint32_t gate = (hi >> (PIN_IRQ - 32u)) & 1u;
    const uint32_t on = icr & (s->st >> S_MASK_SHIFT) & 0x1Cu;
    if (gate == 0u && ((on & 0x0Cu) != 0u || ((icr & 0x80u) != 0u && ((s->st & S_SOFT) != 0u || on != 0u)))) {
        ls_hwb_force_win(L);
    } else {
        L->hwb_owed &= ~LS_HWB_OWE_RC;
    }
}

void ls_hwc_res_wait(uint64_t us);
uint32_t ls_hwc_pinctrl[2][3];
static void ls_hwc_engine_reset(uint32_t sm) {
    pio_sm_set_enabled(pio1, sm, false);
    pio_sm_restart(pio1, sm);
    pio_sm_clear_fifos(pio1, sm);
    LS_WR(pio1->txf[sm], 0xFFFFu);
    pio_sm_exec(pio1, sm, pio_encode_pull(false, true));
    pio_sm_exec(pio1, sm, pio_encode_mov(pio_x, pio_osr));
    LS_WR(pio1->txf[sm], 0xFFFFu);
    pio_sm_exec(pio1, sm, pio_encode_pull(false, true));
    pio_sm_exec(pio1, sm, pio_encode_mov(pio_y, pio_osr));
    LS_WR(pio1->txf[sm], 1u);
    pio_sm_exec(pio1, sm, pio_encode_pull(false, true));
    pio_sm_exec(pio1, sm, pio_encode_mov(pio_isr, pio_x));
    pio_sm_exec(pio1, sm, LS_HWC_I_PUT0);
    pio_sm_exec(pio1, sm, pio_encode_jmp((uint) LS_ENG_OFFSET_TOP));
    LS_WR(pio1->sm[sm].pinctrl, ls_hwc_pinctrl[sm][0]);
    LS_WR(io_bank0_hw->io[PIN_PB0 + 6u + sm].ctrl, (uint32_t) GPIO_FUNC_SIO);
}
#if !defined(LS_HOST) || defined(LS_HOST_BOOT)
static void ls_hwt_boot(void) {
    {
        gpio_set_function(LS_HWB_CLEAN_A, GPIO_FUNC_PWM);
        gpio_set_function(LS_HWB_CLEAN_B, GPIO_FUNC_PWM);
        pwm_config pc = pwm_get_default_config();
        pwm_config_set_wrap(&pc, 0u);
        pwm_init(LS_HWB_SLICE, &pc, false);
        pwm_set_both_levels(LS_HWB_SLICE, 0u, 0u);
        pwm_set_output_polarity(LS_HWB_SLICE, true, true);
        pwm_set_enabled(LS_HWB_SLICE, true);
        volatile uint32_t *const csr = &pwm_hw->slice[LS_HWB_SLICE].csr;
        hw_set_bits(csr, LS_HWB_A_INV | LS_HWB_B_INV);
    }
    {
        gpio_set_function(LS_HWB_MASK_A, GPIO_FUNC_PWM);
        gpio_set_function(LS_HWB_MASK_B, GPIO_FUNC_PWM);
        gpio_set_input_enabled(LS_HWB_MASK_A, true);
        gpio_set_input_enabled(LS_HWB_MASK_B, true);
        pwm_config mc = pwm_get_default_config();
        pwm_config_set_wrap(&mc, 0u);
        pwm_init(LS_HWB_MASK_SLICE, &mc, false);
        pwm_set_both_levels(LS_HWB_MASK_SLICE, 0u, 0u);
        pwm_set_output_polarity(LS_HWB_MASK_SLICE, true, true);
        pwm_set_enabled(LS_HWB_MASK_SLICE, true);
        hw_set_bits(&pwm_hw->slice[LS_HWB_MASK_SLICE].csr, LS_HWB_A_INV | LS_HWB_B_INV);
        gpio_set_function(LS_HWB_MSD, GPIO_FUNC_PIO0);
    }
    /* No pull on PA, PB, TOD or phi2: it would feed a switched-off C64 from USB. */
    for (uint i = 0u; i < AUX_WIDTH; i++) {
        const uint pin = AUX_IN_BASE + i;
        gpio_set_input_hysteresis_enabled(pin, true);
        if ((pin >= (uint) PIN_PA0 && pin < (uint) PIN_PB0 + 8u) || pin == (uint) PIN_TOD || pin == (uint) PIN_PHI2) {
            gpio_disable_pulls(pin);
            continue;
        }
        gpio_pull_up(pin);
    }
    if (pio_add_program_at_offset(pio1, &LS_ENG_PROGRAM, 0u) != 0) {
        boot_fatal("the timer engines (ls_eng_h, 32 words) did not load at pio1 offset 0");
    }
    const uint32_t pbm = 3u << (PIN_PB0 + 6u);
    pio_sm_set_pins_with_mask(pio1, LS_ENG_SM_A, 0u, pbm);
    pio_sm_set_pindirs_with_mask(pio1, LS_ENG_SM_A, 0u, pbm);
    for (uint32_t sm = 0u; sm < 4u; sm++) {
        pio_sm_config c = LS_ENG_DEFAULT(0u);
        sm_config_set_clkdiv(&c, 1.0F);
        if (sm == LS_HWC_RISE_SM) {
            sm_config_set_wrap(&c, (uint) ls_eng_h_offset_rise, (uint) ls_eng_h_offset_rise + 2u);
            sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_NONE);
            sm_config_set_in_shift(&c, false, true, 32u);
            sm_config_set_clkdiv_int_frac(&c, 4u, 0u);
            pio_sm_init(pio1, sm, (uint) ls_eng_h_offset_rise, &c);
            pio_sm_exec(pio1, sm, pio_encode_mov_not(pio_x, pio_null));
            continue;
        }
        if (sm == LS_ENG_SM_P) {
            /* Engine B doesn't end PB7's pulse in a cascade. */
            sm_config_set_wrap(&c, (uint) LS_ENG_OFFSET_TOP, (uint) LS_ENG_OFFSET_TOP + 3u);
            sm_config_set_clkdiv(&c, 2.0F);
            sm_config_set_set_pins(&c, PIN_PB0 + 7u, 0u);
            sm_config_set_mov_status(&c, STATUS_IRQ_SET, LS_ENG_SM_B);
            pio_sm_init(pio1, sm, (uint) LS_ENG_OFFSET_TOP, &c);
            continue;
        }
        sm_config_set_mov_status(&c, STATUS_IRQ_SET, LS_HWB_FIRE_FLAG + sm);
        sm_config_set_jmp_pin(&c, sm == LS_ENG_SM_B ? LS_HWB_CLEAN_B : LS_HWB_CLEAN_A);
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TXPUT);
        const uint pin = PIN_PB0 + 6u + sm;
        sm_config_set_set_pins(&c, pin, 1u);
        sm_config_set_out_pins(&c, pin, 0u);
        (void) pio_sm_set_config(pio1, sm, &c);
        ls_hwc_pinctrl[sm][1] = pio1->sm[sm].pinctrl;
        sm_config_set_set_pins(&c, pin, 0u);
        sm_config_set_out_pins(&c, pin, 1u);
        (void) pio_sm_set_config(pio1, sm, &c);
        ls_hwc_pinctrl[sm][2] = pio1->sm[sm].pinctrl;
        sm_config_set_set_pins(&c, PIN_PB0 + 6u, 0u);
        sm_config_set_out_pins(&c, PIN_PB0 + 6u, 0u);
        pio_sm_init(pio1, sm, (uint) LS_ENG_OFFSET_TOP, &c);
        ls_hwc_pinctrl[sm][0] = pio1->sm[sm].pinctrl;
        ls_hwc_engine_reset(sm);
    }
    pio1->irq = 0xFFu;
    hw_set_bits(&pwm_hw->slice[LS_HWB_SLICE].csr, LS_HWB_A_INV | LS_HWB_B_INV);
    pio_set_sm_mask_enabled(pio1, 0xFu, true);
}
#endif

#if !defined(LS_HOST) || defined(LS_HOST_BOOT)
/* The late chip's $0D read: the early one's code in RAM, changed before Core 1 starts. */
void ls_late_p0(void);
void ls_late_p1(void);
void ls_late_p2(void);
void ls_late_p3(void);
void ls_late_p4(void);
void ls_late_p5(void);
void ls_late_p6(void);
#define LS_LATE_AT(f) ((volatile uint16_t *) ((uintptr_t) (f) & ~1u))
#define LS_LATE_NOP   0xBF00u
static void ls_late_boot(void) {
    if (ls_sw_late() == 0u) {
        return;
    }
    *LS_LATE_AT(ls_late_p0) = LS_LATE_NOP;
    *LS_LATE_AT(ls_late_p1) = LS_LATE_NOP;
    volatile uint16_t *p = LS_LATE_AT(ls_late_p2);
    *p = (uint16_t) (0xE000u | (*p & 0xFFu));
    p = LS_LATE_AT(ls_late_p3);
    p[0] = LS_LATE_NOP;
    p[1] = LS_LATE_NOP;
    /* tst.w r12, r0 here and the mask left below: bit 7 of a read in the next cycle */
    p = LS_LATE_AT(ls_late_p5);
    p[0] = 0xEA1Cu;
    p[1] = 0x0F00u;
    p = LS_LATE_AT(ls_late_p6);
    p[0] = 0xF000u;
    p[1] = 0x011Fu;
    p[2] = (uint16_t) (0xE000u | ((((uintptr_t) LS_LATE_AT(ls_late_p4) - (uintptr_t) &p[4]) >> 1) & 0x7FFu));
    __dsb();
    __isb();
}
/* The pads first, so that /IRQ cannot pulse. */
static void ls_hwb_pio2_boot(void) {
    const int dec_off = pio_add_program(pio2, &LS_DEC_PROGRAM);
    const uint32_t late = ls_sw_late();
    const int ass_off = pio_add_program(pio2, late != 0u ? &ls_ass10n_program : &LS_ASS_PROGRAM);
    if (dec_off < 0 || ass_off < 0) {
        boot_fatal("pio2's decoder and asserters (ls_dec10, ls_ass10) did not fit");
    }
    const uint64_t outs = (1ULL << PIN_IRQ) | (1ULL << LS_HWB_FLAG_A) | (1ULL << LS_HWB_FLAG_B) | (1ULL << LS_HWB_SD) |
                          (1ULL << LS_F4P_COPY) | (1ULL << LS_F4_LINE);
    {
        pio_sm_config c = LS_DEC_DEFAULT((uint) dec_off);
        sm_config_set_in_pins(&c, PIN_PHI2);
        sm_config_set_in_pin_count(&c, 20u);
        sm_config_set_in_shift(&c, false, true, 20u);
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
        _Static_assert(CAP_IN_BASE == PIN_PHI2 && PIN_FLAG == PIN_PHI2 + 17u && PIN_IRQ == PIN_PHI2 + 19u &&
                           LS_F4P_COPY == 43u && PIN_SP == PIN_FLAG - 1u && PIN_CNT == PIN_FLAG - 2u,
                       "the decoder's word is the capture's; CNT, SP skipped, /FLAG out onto GPIO43 (the copy)");
        sm_config_set_out_shift(&c, true, false, 32);
        sm_config_set_set_pins(&c, PIN_IRQ, 3u);
        sm_config_set_sideset_pins(&c, LS_HWB_SD);
        sm_config_set_out_pins(&c, LS_F4P_COPY, 1u);
        sm_config_set_clkdiv(&c, 1.0F);
        pio_sm_init(pio2, LS_OUT_DEC_SM, (uint) dec_off, &c);
        ls_hwb_dec_top = (uint32_t) dec_off + (uint32_t) LS_DEC_OFFSET_TOP;
    }
    const pio_sm_config ass_cfg =
        late != 0u ? ls_ass10n_program_get_default_config((uint) ass_off) : LS_ASS_DEFAULT((uint) ass_off);
    static const uint32_t ass_sm[3] = {LS_ASS_SM_C, LS_ASS_SM_A, LS_ASS_SM_B};
    static const uint32_t ass_flag[3] = {LS_HWB_ONSET_FLAG, 0u, 1u};
    static const uint32_t ass_side[3] = {LS_F4_SINK, LS_HWB_FLAG_A, LS_HWB_FLAG_B};
    static const uint32_t ass_jmp[3] = {PIN_IRQ, LS_HWB_MASK_A, LS_HWB_MASK_B};
    for (uint32_t i = 0u; i < 3u; i++) {
        pio_sm_config c = ass_cfg;
        sm_config_set_mov_status(&c, STATUS_IRQ_SET, PIO_SM0_EXECCTRL_STATUS_N_VALUE_IRQ_PREVPIO | ass_flag[i]);
        sm_config_set_in_pins(&c, LS_HWB_SD);
        sm_config_set_in_pin_count(&c, 1u);
        sm_config_set_jmp_pin(&c, ass_jmp[i]);
        sm_config_set_set_pins(&c, PIN_IRQ, 1u);
        sm_config_set_sideset_pins(&c, ass_side[i]);
        sm_config_set_clkdiv(&c, 2.0F);
        pio_sm_init(pio2, ass_sm[i], (uint) ass_off + (uint) LS_ASS_OFF_TOP, &c);
    }
    _Static_assert(PIO_SM0_PINCTRL_SET_BASE_LSB == 5u && PIN_IRQ - 16u == 23u &&
                       ((PIN_IRQ - 16u) | 8u) + 16u == LS_ASS_SINK_PIN && LS_ASS_SINK_PIN == LS_HWB_CLEAN_B &&
                       LS_ASS_SINK == 1u << 8,
                   "W5: SET_BASE bit 3 moves `set pins` between the gate and the sink, a PWM pad");
    hw_set_bits(&pio2->sm[LS_ASS_SM_A].pinctrl, LS_ASS_SINK);
    hw_set_bits(&pio2->sm[LS_ASS_SM_B].pinctrl, LS_ASS_SINK);
    {
        ls_f4.off = (uint32_t) ass_off;
        ls_f4.ex[1] = pio2->sm[LS_ASS_SM_C].execctrl;
        ls_f4.pin[1] = pio2->sm[LS_ASS_SM_C].pinctrl;
        pio_sm_config c = ass_cfg;
        sm_config_set_mov_status(&c, STATUS_TX_LESSTHAN, 1u);
        sm_config_set_in_pins(&c, LS_HWB_SD);
        sm_config_set_in_pin_count(&c, 1u);
        sm_config_set_jmp_pin(&c, LS_F4_MASK);
        sm_config_set_set_pins(&c, PIN_IRQ, 1u);
        sm_config_set_out_pins(&c, PIN_IRQ, 1u);
        sm_config_set_sideset_pins(&c, LS_F4_LINE);
        sm_config_set_clkdiv(&c, 2.0F);
        pio_sm_set_config(pio2, LS_ASS_SM_C, &c);
        ls_f4.ex[0] = pio2->sm[LS_ASS_SM_C].execctrl;
        ls_f4.pin[0] = pio2->sm[LS_ASS_SM_C].pinctrl;
        hw_set_bits(&pio2->sm[LS_ASS_SM_C].pinctrl, LS_ASS_SINK);
        ls_f4.force = 0u;
        ls_f4_front(LS_ASS_SM_C, LS_ASS_OFF_FFE);
        ls_f4_front(LS_ASS_SM_A, LS_ASS_OFF_TOP);
        ls_f4_front(LS_ASS_SM_B, LS_ASS_OFF_TOP);
    }
    pio_sm_set_pins_with_mask64(pio2, LS_OUT_DEC_SM, 0u, outs);
    pio_sm_set_pindirs_with_mask64(pio2, LS_OUT_DEC_SM, outs, outs);
    pio_gpio_init(pio2, PIN_IRQ);
    pio_gpio_init(pio2, LS_HWB_FLAG_B);
    pio_gpio_init(pio2, LS_HWB_SD);
    pio_gpio_init(pio2, LS_F4P_COPY);
    gpio_set_inover(LS_F4_MASK, GPIO_OVERRIDE_HIGH);
    _Static_assert(LS_F4P_COPY == 43u && LS_F4_LINE == LS_HWB_MASK_A && LS_F4_MASK == PIN_PC, "/FLAG's lines");
    pio_set_sm_mask_enabled(pio2, 0xEu, true);
}
#endif

#ifndef LS_HOST
static bool capture_start_aligned(void) {
    for (uint32_t attempt = 1u; attempt <= ALIGN_MAX_ATTEMPTS; attempt++) {
        pio_sm_clear_fifos(pio2, LS_OUT_DEC_SM);
        pio_sm_restart(pio2, LS_OUT_DEC_SM);
        pio_sm_exec(pio2, LS_OUT_DEC_SM, pio_encode_jmp(ls_hwb_dec_top));
        capture_arm(&cap_win);
        hard_assert(cap_win.pio == pio2 && (pio0->ctrl & (1u << LS_ACCESS_SM)) == 0u);
        const uint32_t irq = save_and_disable_interrupts();
        hw_set_bits(&pio2->ctrl, 1u << LS_OUT_DEC_SM);
        restore_interrupts(irq);
        busy_wait_us(ALIGN_SETTLE_US);
        const uint32_t m1 = dma_channel_hw_addr((uint) cap_win.ch)->transfer_count;
        const uint32_t m2 = dma_channel_hw_addr((uint) cap_win.ch)->transfer_count;
        if (m2 == m1) {
            return true;
        }
        pio_sm_set_enabled(cap_win.pio, cap_win.sm, false);
        capture_disarm(&cap_win);
    }
    return false;
}
#endif

#define LS_REL_SCAN 8u
static uint32_t __attribute__((noinline, cold)) __not_in_flash_func(ls_rel_ahead)(const uint32_t *ring, uint32_t idx,
                                                                                  uint32_t pending) {
    if (pending - 1u > LS_REL_SCAN) {
        return 1u;
    }
    for (uint32_t k = 1u; k < pending; k++) {
        if (ls_out_releases(ring[(idx + k) & (LS_RING_WORDS - 1u)])) {
            return 1u;
        }
    }
    return 0u;
}

static inline uint32_t ls_out_landed_hw(const struct ls_loop *L) {
    uint32_t d = L->o_last_tc - *LS_MAIN_TC;
    if ((int32_t) d < 0) {
        d += LS_CAP_XFERS;
    }
    return L->o_ahead + d;
}
static void ls_hwb_lap(struct ls_loop *L);
static void ls_f4_tntc(struct ls_loop *L);
static void __attribute__((noinline)) ls_hwb_tick_hw(struct ls_loop *L) {
    if (__builtin_expect(LS_O_REFRESH(L) != 0u, 0)) {
        ls_hwb_lap(L);
    }
    if ((L->hwb_owed & LS_HWB_OWE_RC) != 0u) {
        if (ls_wr_age(ls_sh.rs_lastw, LS_RS_TC_NEXT(L)) > 0) {
            ls_w5_rel = 1u << LS_W0D_FLAG;
        }
        ls_hwb_reconcile(L);
    }
    if ((L->hwb_owed & LS_HWB_OWE_TNT) != 0u) {
        ls_f4_tntc(L);
        if (ls_sh.hwc_taint == 0u) {
            L->hwb_owed &= ~LS_HWB_OWE_TNT;
        }
    }
}
static void __attribute__((noinline, section(".ls_lp_text"))) ls_hwb_lap(struct ls_loop *L) {
    L->hwb_owed &= ~LS_HWB_OWE_LAP;
    ls_sp_lap(L);
}
static void __attribute__((noinline)) ls_hwb_write_hw(struct ls_loop *L) {
    /* Core 1 may stop forwarding this TOD write, unless a newer one is ahead. */
    {
        const uint32_t rw = (L->prev_main >> LS_CAP_RS_SHIFT) & 0x0Fu;
        if (rw - 8u < 4u) {
            volatile uint32_t *const tw = ls_sh.rs_todw[rw & 3u];
            const uint32_t lw = tw[0];
            if (((~lw - (L->now - 1u + L->wskew)) & (LS_RING_WORDS - 1u)) == 0u) {
                LS_DMB();
                tw[1] = lw;
            }
        }
    }
    const uint32_t m = L->prev_main;
    if (((m >> LS_CAP_RS_SHIFT) & 0x0Fu) == 0x0Du) {
        L->hwb_owed |= LS_HWB_OWE_RC;
    }
    /* Never at a timer or mask write: a read may follow. */
    if (L->hwb_owed != 0u && L->o_ahead == 0u && ((0xE0F0u >> ((m >> LS_CAP_RS_SHIFT) & 0x0Fu)) & 1u) == 0u) {
        L->hwb_skip = 0u;
        ls_hwb_tick_hw(L);
    }
}
static void __attribute__((noinline)) ls_hwb_icr_move(struct ls_loop *L) {
    const uint32_t now = LS_STEP_IMG(&ls_sh.s)[13];
    const uint32_t rise = now & ~L->hwb_icr_seen;
    L->hwb_icr_seen = now;
    const uint32_t soft = 0x1Cu;
    if ((rise & soft) != 0u || ((rise & 0x80u) != 0u && (now & soft) != 0u)) {
        L->hwb_owed |= LS_HWB_OWE_RC;
    }
}
_Static_assert(PIN_IRQ == CAP_IN_BASE + CAP_WIDTH, "the gate is the pin after the capture group (capture bit 19)");
static void __attribute__((noinline, section(".ls_fl_text"))) ls_fl_icr(struct ls_loop *L) {
    ls_hwb_icr_move(L);
}
ls_f4_t ls_f4;
#define LS_F4_TEXT __attribute__((noinline, section(".ls_f4_text")))
static void LS_F4_TEXT ls_f4_front(uint32_t sm, uint32_t label) {
    const uint32_t a = ls_f4.off + label;
    pio_sm_exec(pio2, sm, pio_encode_set(pio_x, a));
    pio_sm_exec(pio2, sm, pio_encode_mov(pio_osr, pio_x));
    pio_sm_exec(pio2, sm, pio_encode_jmp(a));
}
static inline __attribute__((always_inline)) uint32_t ls_f4_idle(void) {
    const uint32_t pc = LS_RD(pio2->sm[LS_ASS_SM_C].addr) - ls_f4.off;
    if (ls_f4.force != 0u) {
        return pc - (uint32_t) LS_ASS_OFF_TOP <= 1u && (LS_RD(pio1->irq) & (1u << LS_HWB_ONSET_FLAG)) == 0u ? 1u : 0u;
    }
    return pc - (uint32_t) LS_ASS_OFF_FFE <= 1u ? 1u : 0u;
}
static uint32_t LS_F4_TEXT ls_f4_switch(uint32_t mode) {
    if (ls_f4_idle() == 0u) {
        return 0u;
    }
    LS_CLR_BITS(pio2->ctrl, 1u << LS_ASS_SM_C);
    if (ls_f4_idle() == 0u) {
        LS_SET_BITS(pio2->ctrl, 1u << LS_ASS_SM_C);
        return 0u;
    }
    LS_SET_BITS(pio2->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + LS_ASS_SM_C));
    LS_WR(pio2->sm[LS_ASS_SM_C].execctrl, ls_f4.ex[mode]);
    ls_w5_sm1(mode, ls_f4.pin[mode]);
    ls_f4_front(LS_ASS_SM_C, mode != 0u ? (uint32_t) LS_ASS_OFF_TOP : (uint32_t) LS_ASS_OFF_FFE);
    ls_f4.force = mode;
    LS_SET_BITS(pio2->ctrl, 1u << LS_ASS_SM_C);
    return 1u;
}
#define LS_F4_TEXT2 __attribute__((noinline, section(".ls_f4_text2")))
/* SM1 holds a masked-out /FLAG's flag: no force mode before a $0D read. */
static inline __attribute__((always_inline)) uint32_t ls_f4_held(void) {
    return ls_f4.force == 0u && ((LS_RD(pio2->dbg_padout) >> (LS_F4_LINE - 16u)) & 1u) != 0u &&
                   (LS_RD(pio2->sm[LS_ASS_SM_C].pinctrl) & LS_ASS_SINK) != 0u
               ? 1u
               : 0u;
}
/* Pulls /IRQ through SM1's OUT pin, which no mask moves. */
static void LS_F4_TEXT ls_f4_pull(uint32_t t1) {
    if (ls_f4_held() == 0u || LS_CYCCNT() - t1 >= LS_HWB_WIN) {
        return;
    }
    LS_CLR_BITS(pio2->ctrl, 1u << LS_ASS_SM_C);
    pio_sm_exec(pio2, LS_ASS_SM_C, pio_encode_mov_not(pio_pins, pio_null));
    LS_SET_BITS(pio2->ctrl, 1u << LS_ASS_SM_C);
}
/* FLAG4 can't show a /FLAG edge that SM1 met in force mode: only the model has it. */
static uint32_t LS_F4_TEXT ls_f4_low(void) {
    return ((LS_RD(pio2->dbg_padout) >> (LS_F4_LINE - 16u)) & 1u) == 0u && (ls_f4.force != 0u || ls_f4_idle() != 0u)
               ? 1u
               : 0u;
}
static void LS_F4_TEXT ls_f4_take(void) {
    const uint32_t hold = 1u << LS_ASS_SM_C;
    if (ls_f4.force != 0u || ls_f4_low() == 0u) {
        return;
    }
    LS_CLR_BITS(pio2->ctrl, hold);
    if (ls_f4_idle() != 0u) {
        pio_sm_exec(pio2, LS_ASS_SM_C, pio_encode_jmp(ls_f4.off + (uint32_t) LS_ASS_OFF_TOP));
    }
    LS_SET_BITS(pio2->ctrl, hold);
}
static void ls_fl_icr_t(struct ls_loop *L);
/* 1: the caller may pull /IRQ now. */
static uint32_t LS_F4_TEXT ls_f4_onset(struct ls_loop *L, uint32_t n) {
    if (ls_f4.force != 0u) {
        return 1u;
    }
    const uint32_t hw4 = (ls_sh.s.st & S_SOFT) == 0u ? 1u : 0u;
    if (ls_f4_idle() != 0u && (hw4 == 0u || n == 0u)) {
        if (ls_f4_switch(1u) != 0u && (LS_STEP_IMG(&ls_sh.s)[13] & LS_FL_DUE_BIT) != 0u) {
            ls_al_late(L->now - 1u + L->wskew, LS_FL_DUE_BIT);
        }
        return ls_f4.force;
    } else if (hw4 == 0u && ls_f4_held() != 0u) {
        return 1u;
    }
    return 0u;
}
#define LS_F4_BACK_WAIT ((uint32_t) (PICOCIA_SYS_CLOCK_KHZ) / 980u)
static void LS_F4_TEXT ls_f4_back(void) {
    const uint32_t t0 = LS_CYCCNT();
    while (ls_f4_switch(0u) == 0u) {
        if ((LS_RD(sio_hw->gpio_hi_in) & (1u << (PIN_IRQ - 32u))) != 0u ||
            (uint32_t) (LS_CYCCNT() - t0) >= LS_F4_BACK_WAIT) {
            return;
        }
    }
}
static void LS_F4_TEXT ls_f4_icr(struct ls_loop *L) {
    const uint32_t seen = L->hwb_icr_seen;
    ls_fl_icr_t(L);
    ls_sp_icr(L, seen);
    if (ls_f4.force != 0u && (seen & ~L->hwb_icr_seen) != 0u) {
        ls_f4_back();
    }
}
void ls_f4_res_wait(uint64_t us);
#ifndef LS_HOST
void LS_F4_TEXT ls_f4_res_wait(uint64_t us) {
    busy_wait_us(us);
    hw_set_bits(&io_bank0_hw->io[LS_F4_MASK].ctrl, 1u << IO_BANK0_GPIO0_CTRL_INOVER_LSB);
    ls_sp_res();
}
#endif
static void LS_F4_TEXT2 ls_f4_tntc(struct ls_loop *L) {
    const uint32_t hi = LS_RD(sio_hw->gpio_hi_in);
    const uint32_t pad = LS_RD(pio2->dbg_padout);
    const uint32_t f4 = (pad >> (LS_F4_LINE - 16u)) & 1u;
    const uint32_t fab = (pad >> (LS_HWB_FLAG_A - 16u)) & 3u;
    if ((hi & (1u << (LS_HWB_MSD - 32u))) != 0u) {
        return;
    }
    const uint32_t lines = fab | (f4 << 4) | (hi & (1u << (PIN_IRQ - 32u)));
    const uint32_t icr = LS_STEP_IMG(&ls_sh.s)[13];
    if (ls_hwc_tnt_clear_ok(ls_sh.hwc_taint, ls_wr_age(ls_sh.rs_lastw, LS_RS_TC_NEXT(L)), lines, icr) == 0u) {
        return;
    }
    ls_sh.hwc_taint = 0u;
}
static void LS_F4_TEXT2 ls_fl_icr_t(struct ls_loop *L) {
    ls_fl_icr(L);
    ls_f4_tntc(L);
}
static void __attribute__((noinline)) ls_hwb_clr_all_hw(struct ls_loop *L) {
    ls_hwc_rs1 = ls_hwc_r_idle;
    ls_hwc_res_wait(3u);
    pio_set_sm_mask_enabled(pio1, 3u, false);
    LS_WR(pio1->irq, 3u << LS_HWC_RUN_FLAG);
    ls_sh.hwc_lat32[0] = 0xFFFFu;
    ls_sh.hwc_lat32[1] = 0xFFFFu;
    ls_hwc_engine_reset(0u);
    ls_hwc_engine_reset(1u);
    LS_SET_BITS(pwm_hw->slice[LS_HWB_SLICE].csr, LS_HWB_A_INV | LS_HWB_B_INV);
    pio_set_sm_mask_enabled(pio1, 3u, true);
    ls_sh.hwc_taint = 1u;
    ls_sh.hwc_cr = 0u;
    ls_sh.hwc_rb = 0u;
    LS_CLR_BITS(io_bank0_hw->io[LS_HWB_MSD].ctrl, ls_busy_bits());
    LS_SET_BITS(pwm_hw->slice[LS_HWB_MASK_SLICE].csr, LS_HWB_A_INV | LS_HWB_B_INV);
    ls_w5_res(ls_f4.force);
    L->hwb_owed = LS_HWB_OWE_RC | LS_HWB_OWE_TNT;
}
static uint32_t __not_in_flash_func(ls_out_rel_ahead_hw)(const struct ls_loop *L, uint32_t n) {
    return ls_rel_ahead(cap_ring, L->o_idx, n + 1u);
}

static uint32_t __attribute__((noinline, cold)) ls_ring_skip(ls_loop_t *L, uint32_t pending) {
    LS_CON(ls_con.ring_lost++;)
    L->wskew += pending - 1u;
    return 1u;
}

#ifndef LS_HOST
static void __attribute__((noreturn, noinline)) __not_in_flash_func(ls_core0_loop)(void) {
    ls_loop_t *const L = &ls_loop;
    const uint32_t *const ring = cap_ring;
    const volatile uint32_t *const tcp = LS_MAIN_TC;

    uint32_t last_tc = *tcp;
    uint32_t pending = 0u;
    L->wskew = LS_CAP_XFERS - last_tc;
    ls_loop_us = time_us_32();

    for (;;) {
        if (__builtin_expect(pending == 0u, 1)) {
            uint32_t tc;
            do {
                tc = *tcp;
            } while (tc == last_tc);
            pending = last_tc - tc;
            if (__builtin_expect((int32_t) pending < 0, 0)) {
                pending += LS_CAP_XFERS;
                LS_O_REFRESH_SET(L);
            }
            last_tc = tc;
        }

        const uint32_t idx = (0u - last_tc - pending) & (LS_RING_WORDS - 1u);
        L->o_last_tc = last_tc;
        L->o_idx = idx;
        *(volatile uint32_t *) &ls_sh.rs_oidx = idx;
        ls_out_before(L, pending);
        ls_turn(L, ring[idx]);
        pending--;

        uint32_t tc_end = last_tc;
        if (pending == 0u || ((last_tc + pending) & 3u) == 0u) {
            tc_end = *tcp;
        }

        {
            const uint32_t tc = tc_end;
            if (tc != last_tc) {
                uint32_t d = last_tc - tc;
                if ((int32_t) d < 0) {
                    d += LS_CAP_XFERS;
                    LS_O_REFRESH_SET(L);
                }
                pending += d;
                last_tc = tc;
            }
        }
        if (__builtin_expect(pending > LS_RING_WORDS - 256u, 0)) {
            pending = ls_ring_skip(L, pending);
        }
    }
}
#endif

#ifndef LS_HOST
int main(void) {
    ls_res_hold();
    ls_sw_boot();

    vreg_set_voltage(PICOCIA_VREG);
    busy_wait_ms(10);
    if (!set_sys_clock_khz(PICOCIA_SYS_CLOCK_KHZ, false)) {
        boot_fatal("the system clock could not be set");
    }

    ls_late_boot();
    multicore_launch_core1(ls_core1_entry);

    pads_init();
    ls_res_hold();

    if (pio_set_gpio_base(pio0, BUS_PIO_GPIO_BASE) != PICO_OK) {
        boot_fatal("pio_set_gpio_base(pio0) failed");
    }
    if (pio_set_gpio_base(pio1, LS_PIO1_GPIO_BASE) != PICO_OK) {
        boot_fatal("pio_set_gpio_base(pio1) failed");
    }
    if (pio_set_gpio_base(pio2, BUS_PIO_GPIO_BASE) != PICO_OK) {
        boot_fatal("pio_set_gpio_base(pio2) failed");
    }

    cap_win.pio = pio0;
    cap_win.sm = LS_CAP_SM;
    cap_win.ring = cap_ring;
    cap_ring_base_addr = (uint32_t) (uintptr_t) cap_ring;
    cap_win.base_addr = &cap_ring_base_addr;
    const int cap_off = pio_add_program(pio0, &LS_PC_PROGRAM);
    if (cap_off < 0) {
        boot_fatal("/PC PIO program did not fit");
    }
    ls_pcd_program_init(pio0, LS_F4P_PC_SM, (uint) cap_off, LS_PC_FLAG);
    ls_res_hold();
    cap_win.pio = pio2;
    cap_win.sm = LS_OUT_DEC_SM;

    const int access_off = pio_add_program(pio0, &ls_csq_arm_program);
    if (access_off < 0) {
        boot_fatal("access PIO program did not fit");
    }
    ls_csq_arm_program_init(pio0, LS_ACCESS_SM, (uint) access_off);

    ls_hwt_boot();

    ls_hwb_pio2_boot();

    ls_loop_init(&ls_loop);

    capture_claim(&cap_win);
    if (!capture_start_aligned()) {
        boot_fatal("could not align the two capture windows in 16 attempts");
    }

    ports_to_sio();

    ls_sh.rxf = &pio0->rxf[LS_ACCESS_SM];
    ls_sh.txf = &pio0->txf[LS_ACCESS_SM];
    busctrl_hw->priority = LS_BUS_PRIORITY;
    m33_hw->demcr |= M33_DEMCR_TRCENA_BITS;
    m33_hw->dwt_cyccnt = 0u;
    m33_hw->dwt_ctrl |= M33_DWT_CTRL_CYCCNTENA_BITS;
    ls_sh.rs_tcp = LS_MAIN_TC;
    ls_loop.hwt_live = 1u;
    ls_loop.hwb_owed |= LS_HWB_OWE_RC | LS_HWB_OWE_TNT;
    __dmb();
    ls_ready = 1u;
    while (ls_isr_armed == 0u) {
        tight_loop_contents();
    }
    ls_sp_setup();

    nvic_hw->icer[0] = 0xFFFFFFFFu;
    nvic_hw->icer[1] = 0xFFFFFFFFu;
    __asm__ volatile("cpsid i" ::: "memory");

    ls_core0_loop();
}
#endif
