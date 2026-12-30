/* PicoCIA: the CIA model Core 0 steps.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef LS4_CIA_H
#define LS4_CIA_H

#include <stdint.h>

#define S_MASK_SHIFT 16
#define S_PEND       (1u << 24) /* the last step decided an interrupt */
#define S_LATE       (1u << 26) /* the late chip: IR rises with its flag */
#define S_SOFT       (1u << 25) /* the alarm or the serial port did */

/* 3 to 5 in step with step4()'s shifts */
#define P_CNT      (1u << 0)
#define P_PULSE    (1u << 2)
#define P_SP       (1u << 3)
#define P_FLAG     (1u << 4)
#define P_FLAGPREV (1u << 5)
#define P_TOD      (1u << 6)
#define P_TODRISE  (1u << 7)
#define P_DIRTY    (1u << 8)

#define R_IN_COUNT 16
#define R_READY    (1u << 28) /* output: the ready signal was high when Timer A stopped */

#define T_DIV     0x07u
#define T_HALTED  (1u << 3)
#define T_LATCHED (1u << 4) /* img.w[2] holds the latched time while `tod` runs on */
#define T_PREOK   (1u << 5)

#define PF_DIV   0x07u
#define PF_TICK  0x08u
#define PF_ALARM 0x40u

#define LS4_DUE_EDGE  0x100u
#define LS4_DUE_ALARM 0x04u

/* Bus cycles from the TOD pin's counted rise to its tick. */
#define LS3_TOD_DELAY 14u
#define LS3_TOD_NONE  0xFFFFFFFFu

typedef struct ls3 {
    /* w[2]: the time, hours high.  w[3]: SDR, ICR, CRA, CRB. */
    union {
        uint8_t b[16];
        uint32_t w[4];
    } img;
    uint32_t latch; /* Timer A's */
    uint32_t st;
    uint32_t pin;
    uint32_t ser;
    uint32_t tpipe;
    uint32_t tbase;
    uint32_t tdue;
    uint32_t todst;
    uint32_t tod;
    uint32_t alarm;
    uint32_t pre;
    uint32_t pref;
} ls3_t;

void ls4_init(ls3_t *s);

#endif
