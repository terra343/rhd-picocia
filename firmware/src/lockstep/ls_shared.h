/* PicoCIA: what the two cores share.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_SHARED_H
#define TRL_LS_SHARED_H

#include <stddef.h>
#include <stdint.h>

#include "bus_pins.h"
#include "ls_console.h"
#include "ls_step_port.h"
#include "ls_tod_q.h"
#include "ls_sp_due.h"
#define LS_HWB_AGE 32u

/* Core 1's assembly addresses the fields by offset, so none may move.  Each image byte is one aligned store, so no
 * barrier is needed. */
typedef struct ls_shared {
    ls_step_t s;
    const volatile uint32_t *rxf;
    volatile uint32_t *txf;
    const volatile uint32_t *rs_tcp;
    uint32_t rs_oidx;
    uint32_t rs_tag[16];
    uint32_t rs_lcnt;
    volatile uint32_t rs_lastw;
    volatile uint32_t rs_due_al;
    uint32_t rs_cnt_sio;
    volatile uint32_t hwt_tod;
    /* Non-zero after /RES: the image adds to the lines. */
    volatile uint32_t hwc_taint;
    /* Bytes 0 and 1: CRA and CRB as written. */
    volatile uint32_t hwc_cr;
    volatile uint32_t hwc_rb;
    /* [0] by DMA, [1] by Core 0's step: they differ while the write is ahead of Core 0. */
    volatile uint32_t rs_todw[4][2];
    volatile uint32_t rs_c1lat;
    volatile uint32_t rs_c1snap;
    volatile uint32_t rs_due_sp;
    /* A $0D read in the cycle after another still sees IR (measured on a 6526).  Adjacent, for LDRD and STRD. */
    volatile uint32_t rs_adj, rs_adj_c;
    /* Each rise a DMA step moves these down a word: the engines' flags, CNT's pad (bit 17), serial output's level. */
    volatile uint32_t hwc_cnta[2];
    volatile uint32_t hwc_cnt[2];
    volatile uint32_t hwc_sh[4];
    volatile uint32_t hwc_lat32[2];
} ls_shared_t;

_Static_assert(offsetof(ls_shared_t, s) == 0u, "the image is at displacement 0 of the block");
_Static_assert(offsetof(ls_step_t, img) == 0u, "the step's image is at offset 0 of its state");

typedef struct ls_loop {
    uint32_t prev_main;
    uint32_t prev_lv;
    uint32_t prev_aux;
    uint32_t now;
    LS_CON(uint32_t sample_faults;)
    uint32_t sp_hold;
    uint32_t icr_hist;
    uint32_t wskew;
    uint32_t o_ahead;
    uint32_t o_last_tc;
    uint32_t o_idx;
    uint32_t hwt_live;
    uint32_t hwt_tod_seen, hwt_tod_lv;
    uint32_t hwb_icr_seen;
    uint32_t hwb_owed;
    uint32_t hwb_skip;
} ls_loop_t;
extern ls_tod_t ls_tod_q;

extern ls_shared_t ls_sh;

typedef struct {
    uint8_t b[16];
} ls_ddrg_t;
extern ls_ddrg_t ls_ddrg;

#endif
