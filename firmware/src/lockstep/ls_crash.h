/* PicoCIA: the last reset's cause, and the guard against a boot loop.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_CRASH_H
#define TRL_LS_CRASH_H
#include <stdint.h>

#define LS_FAULT_MAGIC 0xFA170000u
#define LS_FAULT_FRESH 0x00008000u
/* In uninitialised RAM. */
#define LS_BOOT_WIN        0xB007B007u
#define LS_WD_ENABLE_MAGIC 0x6ab73121u

enum { LS_RST_POWER = 0, LS_RST_FAULT = 1, LS_RST_WD_HANG = 2, LS_RST_REQUESTED = 3 };

static inline uint32_t ls_crash_reset_kind(uint32_t reason, uint32_t s0, uint32_t s4) {
    if (reason == 0u) {
        return LS_RST_POWER;
    }
    if ((s0 & 0xFFFF0000u) == LS_FAULT_MAGIC && (s0 & LS_FAULT_FRESH) != 0u) {
        return LS_RST_FAULT;
    }
    if (s4 == LS_WD_ENABLE_MAGIC) {
        return LS_RST_WD_HANG;
    }
    return LS_RST_REQUESTED;
}

/* Only while /RES is held and no read has been served. */
static inline uint32_t ls_crash_stop_here(uint32_t win) {
    return win == LS_BOOT_WIN ? 1u : 0u;
}

static inline uint32_t ls_crash_boot_died(uint32_t reason, uint32_t s0, uint32_t s4, uint32_t win) {
    const uint32_t k = ls_crash_reset_kind(reason, s0, s4);
    return win == LS_BOOT_WIN && (k == LS_RST_FAULT || k == LS_RST_WD_HANG) ? 1u : 0u;
}

#endif
