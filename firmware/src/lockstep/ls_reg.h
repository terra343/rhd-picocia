/* PicoCIA: Core 0's hardware register accesses, which a host build (LS_HOST) replaces.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_REG_H
#define TRL_LS_REG_H

#include <stdint.h>

#ifndef LS_HOST
#define LS_RD(r)          (r)
#define LS_WR(r, v)       ((r) = (v))
#define LS_SET_BITS(r, m) hw_set_bits(&(r), (m))
#define LS_CLR_BITS(r, m) hw_clear_bits(&(r), (m))
#define LS_CYCCNT()       (m33_hw->dwt_cyccnt)
#define LS_DMB()          __asm__ volatile("dmb" ::: "memory")
#define LS_PTR32(a)       ((volatile uint32_t *) (a))
#define LS_ADDR32(p)      ((uint32_t) (p))
#else
uint32_t ls_host_rd(const volatile uint32_t *r);
void ls_host_wr(volatile uint32_t *r, uint32_t v);
void ls_host_set_bits(volatile uint32_t *r, uint32_t m);
void ls_host_clr_bits(volatile uint32_t *r, uint32_t m);
uint32_t ls_host_cyccnt(void);
#define LS_RD(r)          ls_host_rd(&(r))
#define LS_WR(r, v)       ls_host_wr(&(r), (v))
#define LS_SET_BITS(r, m) ls_host_set_bits(&(r), (m))
#define LS_CLR_BITS(r, m) ls_host_clr_bits(&(r), (m))
#define LS_CYCCNT()       ls_host_cyccnt()
#define LS_DMB()          __atomic_thread_fence(__ATOMIC_SEQ_CST)
volatile uint32_t *ls_host_ptr32(uint32_t a);
#define LS_PTR32(a)       ls_host_ptr32(a)
#define LS_ADDR32(p)      ((uint32_t) (uintptr_t) (p))
#endif

#endif
