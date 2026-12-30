/* PicoCIA: Core 1's longer read routes, and the interrupt masks for Core 0.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */

#include <stddef.h>

#include <hardware/pio.h>
#include <hardware/structs/io_bank0.h>
#include <hardware/structs/pio.h>

#include "ls_ass10.pio.h"
#include "ls_board.h"
#include "ls_hwc.h"
#include "ls_shared.h"
#include "ls_reg.h"
#include "ls_sp_due.h"

_Static_assert(offsetof(ls_shared_t, rs_adj_c) == offsetof(ls_shared_t, rs_adj) + 4u &&
                   offsetof(ls_shared_t, rs_adj) <= 1020u && (offsetof(ls_shared_t, rs_adj) & 3u) == 0u,
               "ls_ra_f4_adj: rs_adj and rs_adj_c a doubleword within STRD's offset");
_Static_assert(LS_HWB_MASK_B == LS_HWB_MASK_A + 1u, "ls_ra_f4_tail: MASK_A and MASK_B in bits 0 and 1 after the shift");

/* In: r1 = the stamp, r3 = &ls_sh, r12 = the answer. */
void ls_ra_f4_adj(void);
#ifndef LS_HOST
void __attribute__((naked, used, section(".scratch_x.ls_adj"))) ls_ra_f4_adj(void) {
    __asm__ volatile(
        /* a 6526 still shows IR in the cycle after a $0D read (measured on a 6526) */
        "  ldr.w r2, [r3, %[tcp]]\n"
        "  ldr   r2, [r2]\n"
        "  ldr.w r0, [r3, %[adjc]]\n"
        "  subs  r0, r0, r2\n"
        "  cmp   r0, #1\n"
        "  bne   1f\n"
        "  ldr.w r0, [r3, %[adj]]\n"
        "  .global ls_late_p5\n"
        "  .thumb_func\n"
        "ls_late_p5:\n"
        "  orr.w r12, r12, r0\n"
        "  it    ne\n"
        "  orrne r12, r12, #0x80\n" /* the late chip's only */
        "1:\n"
        "  cbz   r1, 3f\n"
        "  subs  r1, r1, r2\n"
        "  lsls  r1, r1, %[lap]\n"
        "  cmp   r1, %[due]\n"
        "  blo   3f\n"
        "  orr   r12, r12, #8\n"
        "  .global ls_late_p1\n"
        "  .thumb_func\n"
        "ls_late_p1:\n"
        "  beq   3f\n"
        "  ldrb.w r1, [r3, %[msk]]\n"
        "  and   r1, r1, #8\n"
        "  orr   r12, r12, r1, lsl #4\n"
        "3:\n"
        "  ldr.w r2, [r3, %[txf]]\n"
        "  str   r12, [r2]\n"
        /* a lost Timer B flag's interrupt: SM3 skips `set pins` */
        "  ldr   r1, 5f\n"
        "  ldr   r1, [r1]\n"
        "  ldr   r2, 6f\n"
        "  ldr   r2, [r2]\n"
        "  subs  r1, r1, r2\n"
        "  subs  r1, %[kill]\n"
        "  cmp   r1, #3\n" /* kill's three waits */
        "  .global ls_late_p2\n"
        "  .thumb_func\n"
        "ls_late_p2:\n"
        "  bhs   2f\n"
        "  adds  r2, %[out]\n"
        "  ldr   r1, 7f\n"
        "  str   r2, [r1]\n"
        "2:\n"
        "  .global ls_ra_f4_tail\n"
        "  .thumb_func\n"
        "ls_ra_f4_tail:\n"
        "  .global ls_late_p3\n"
        "  .thumb_func\n"
        "ls_late_p3:\n"
        "  b.w   ls_tbk\n"
        "  .global ls_ra_f4_tail_body\n"
        "  .thumb_func\n"
        "ls_ra_f4_tail_body:\n"
        "  mov.w r1, #0xd0000000\n"
        "  ldr   r1, [r1, #8]\n"
        "  ldrb.w r0, [r3, %[msk]]\n"
        "  mvn.w r1, r1, lsr %[ma]\n"
        "  bfi   r0, r1, #0, #2\n"
        "  .global ls_late_p6\n"
        "  .thumb_func\n"
        "ls_late_p6:\n"
        "  and.w r1, r0, r12\n"
        "  tst   r1, #0x1F\n"
        "  ite   ne\n"
        "  orrne r1, r12, #0x80\n"
        "  moveq r1, r12\n"
        "  and   r1, r1, #0x80\n" /* IR only */
        "  .global ls_late_p4\n"
        "  .thumb_func\n"
        "ls_late_p4:\n"
        "  ldr.w r2, [r3, %[tcp]]\n"
        "  ldr   r2, [r2]\n"
        "  strd  r1, r2, [r3, %[adj]]\n"
        "  tst   r12, #0x1C\n"
        "  beq.w ls_rs_tail_l\n"
        "  mov   r1, r2\n"
        "  mov   r2, r12\n"
        "  b.w   ls_sp_tail_l\n"
        "  .balign 4\n"
        "5: .word %c[addr]\n"
        "6: .word ls_f4\n"
        "7: .word %c[instr]\n"
        :
        : [txf] "i"(offsetof(ls_shared_t, txf)), [tcp] "i"(offsetof(ls_shared_t, rs_tcp)), [lap] "i"(LS_SP_LAP_SHL),
          [due] "i"(LS_SP_DUE_M << LS_SP_LAP_SHL), [adj] "i"(offsetof(ls_shared_t, rs_adj)),
          [adjc] "i"(offsetof(ls_shared_t, rs_adj_c)), [msk] "i"(offsetof(ls_shared_t, s.st) + 2u),
          [ma] "i"(LS_HWB_MASK_A - 32u), [kill] "i"(ls_ass10_offset_kill), [out] "i"(ls_ass10_offset_out_),
          [addr] "i"(PIO2_BASE + offsetof(pio_hw_t, sm) + 3u * sizeof(pio_sm_hw_t) + offsetof(pio_sm_hw_t, addr)),
          [instr] "i"(PIO2_BASE + offsetof(pio_hw_t, sm) + 3u * sizeof(pio_sm_hw_t) + offsetof(pio_sm_hw_t, instr)));
}
#endif

/* The 6526 loses Timer B's flag, but not its interrupt, to a $0D read in the cycle it is set (measured on a 6526).  The
 * JMP must go in before phi2 falls. */
_Static_assert(LS_HWC_RUN_FLAG == 4u && LS_HWB_MASK_B - 32u == 13u && LS_HWB_MSD - 32u == 8u,
               "ls_tbk: RUN_B pio1 flag 5; MASK_B GPIO_HI_IN bit 13, BUSY bit 8");
_Static_assert(PIN_PHI2 == 20u, "ls_tbk: phi2 GPIO_IN bit 20");
#ifndef LS_HOST
extern struct {
    uint32_t off;
} ls_f4;
#endif
void ls_tbk(void);
#ifndef LS_HOST
void __attribute__((naked, used, section(".scratch_x.ls_tbk"))) ls_tbk(void) {
    __asm__ volatile(
        "  mov.w r1, #0xd0000000\n"
        "  ldr   r1, [r1, #8]\n" /* GPIO_HI_IN */
        "  tst   r1, %[busy]\n"  /* BUSY */
        "  bne   9f\n"
        "  ldr   r2, 5f\n"
        "  ldr   r2, [r2]\n"  /* pio1 IRQ */
        "  tst   r2, #0x20\n" /* RUN_B */
        "  beq   9f\n"
        "  ldr   r1, 1f\n"
        "  ldr   r1, [r1]\n" /* engine B's published word */
        "  cbnz  r1, 7f\n"
        "  ldrh.w r1, [r3, %[latb]]\n" /* at 0 it underflows next only with latch 0, which gives -1 */
        "  mvns  r1, r1\n"
        "7:\n"
        "  muls  r1, r1, r1\n"
        "  cmp   r1, #1\n"
        "  bne   9f\n"
        "  ldr   r1, 4f\n"
        "  ldrb  r1, [r1]\n" /* engine B counts Timer A's underflows */
        "  cmp   r1, #0\n"
        "  beq   0f\n"
        "  ands  r1, r1, #8\n"
        "  it    eq\n"
        "  moveq r1, #1\n" /* Timer A's event */
        "  tst   r2, r1\n"
        "  beq   9f\n"
        "0:\n"
        "  ldr   r1, 2f\n"
        "  ldr   r1, [r1]\n"
        "  adds  r1, %[kill]\n" /* JMP kill */
        "  mov.w r2, #0xd0000000\n"
        "  ldr   r2, [r2, #4]\n" /* phi2 must still be high */
        "  tst   r2, %[phi2]\n"
        "  beq   9f\n"
        "  ldr   r2, 3f\n"
        "  str   r1, [r2]\n" /* pio2 SM3 INSTR */
        "9:\n"
        "  b.w   ls_ra_f4_tail_body\n"
        "  .balign 4\n"
        "1: .word %c[pub]\n"
        "2: .word ls_f4\n"
        "3: .word %c[instr]\n"
        "5: .word %c[irq]\n"
        "4: .word ls_sh + %c[rbo]\n"
        :
        : [busy] "i"(1u << 8), [kill] "i"(ls_ass10_offset_kill), [phi2] "i"(1u << 20),
          [irq] "i"(PIO1_BASE + offsetof(pio_hw_t, irq)), [pub] "i"(PIO1_BASE + offsetof(pio_hw_t, rxf_putget) + 16u),
          [rbo] "i"(offsetof(ls_shared_t, hwc_rb) + LS_HWC_RB_BYTE), [latb] "i"(offsetof(ls_shared_t, hwc_lat32) + 4u),
          [instr] "i"(PIO2_BASE + offsetof(pio_hw_t, sm) + 3u * sizeof(pio_sm_hw_t) + offsetof(pio_sm_hw_t, instr)));
}
#endif

static uint32_t ls_w5_dummy;
#define LS_W5_TEXT __attribute__((noinline, used, optimize("Os"), section(".scratch_y.ls_w5")))
/* SM1 must be stopped.  A loaded DMA block can still store once. */
void LS_W5_TEXT ls_w5_sm1(uint32_t mode, uint32_t pin) {
    volatile uint32_t *const pc = &pio2->sm[LS_ASS_SM_C].pinctrl;
    for (uint32_t i = 0u; i < ls_w5_f4n; i++) {
        const uint32_t e = ls_w5_f4dst[i];
        *LS_PTR32(e & ~1u) = mode != 0u ? LS_ADDR32(&ls_w5_dummy)
                                        : LS_ADDR32(pc) + ((e & 1u) != 0u ? REG_ALIAS_CLR_BITS : REG_ALIAS_SET_BITS);
    }
    LS_DMB();
    for (uint32_t i = 0u; i < 16u; i++) {
        const uint32_t out = (LS_RD(io_bank0_hw->io[LS_F4_MASK].ctrl) >> IO_BANK0_GPIO0_CTRL_INOVER_LSB) & 1u;
        const uint32_t want = (mode == 0u && out != 0u) ? (pin | LS_ASS_SINK) : (pin & ~LS_ASS_SINK);
        if (LS_RD(*pc) != want) {
            LS_WR(*pc, want);
        }
    }
}
/* In force mode SM1's SET_BASE must stay at the gate. */
void LS_W5_TEXT ls_w5_res(uint32_t force) {
    LS_SET_BITS(pio2->sm[LS_ASS_SM_A].pinctrl, LS_ASS_SINK);
    LS_SET_BITS(pio2->sm[LS_ASS_SM_B].pinctrl, LS_ASS_SINK);
    if (force == 0u) {
        LS_SET_BITS(pio2->sm[LS_ASS_SM_C].pinctrl, LS_ASS_SINK);
    }
}
void LS_W5_TEXT ls_w5_res_gate(void) {
    volatile uint32_t *const pc = &pio2->sm[LS_ASS_SM_A].pinctrl;
    const uint32_t was = LS_RD(*pc);
    LS_WR(*pc, was & ~LS_ASS_SINK);
    LS_WR(pio2->sm[LS_ASS_SM_A].instr, pio_encode_set(pio_pins, 0u));
    LS_WR(*pc, was);
}

#define LS_TODF_BIT(pin) ((uint32_t) (pin) - (uint32_t) CAP_IN_BASE)
extern uint32_t cap_ring[LS_RING_WORDS];
/* A write Core 0 has not stepped yet is in the ring, unless CRB's ALARM bit is set. */
void __attribute__((noinline, used, optimize("Os"), section(".scratch_x.ls_todl"))) ls_tod_latch(uint32_t hours) {
    uint32_t snap = (ls_sh.s.todst & T_LATCHED) != 0u ? ls_sh.s.tod : ((const volatile uint32_t *) &ls_sh)[2];
    snap = (snap & 0x00FFFFFFu) | (hours << 24);
    if ((((const volatile uint8_t *) &ls_sh.hwc_cr)[1] & 0x80u) == 0u) {
        for (uint32_t r = 0u; r < 3u; r++) {
            const uint32_t lw = ls_sh.rs_todw[r][0];
            if (lw != ls_sh.rs_todw[r][1]) {
                const uint32_t b =
                    (cap_ring[~lw & (LS_RING_WORDS - 1u)] >> LS_TODF_BIT(PIN_D0)) & (r == 0u ? 0x0Fu : 0x7Fu);
                snap = (snap & ~(0xFFu << (8u * r))) | (b << (8u * r));
            }
        }
    }
    ls_sh.rs_c1snap = snap;
    ls_sh.rs_c1lat = 1u;
}
#ifndef LS_HOST
void __attribute__((naked, used, section(".scratch_x.ls_tod"))) ls_ra_tod(void) {
    __asm__ volatile(
        "  mov   r0, r1\n"
        "  ldr.w r2, [r3, %[c1lat]]\n"
        "  cbnz  r2, 40f\n"
        /* not latched */
        "  and   r1, r0, #3\n"
        "  add.w r1, r3, r1, lsl #3\n"
        "  ldrd  r1, r12, [r1, %[todw]]\n"
        "  cmp   r1, r12\n"
        "  bne   70f\n"
        "80:\n"
        "  ldr.w r12, [r3, %[todst]]\n"
        "  lsls  r12, r12, %[tlsh]\n"
        "  add   r1, r3, r0\n"
        "  ite   mi\n"
        /* Core 0 has not stepped the release: its running clock */
        "  ldrbmi r2, [r1, %[todm8]]\n"
        "  ldrbpl r2, [r1]\n"
        "90:\n"
        "  ldr.w r1, [r3, %[txf]]\n"
        "  str   r2, [r1]\n"
        "  cmp   r0, #11\n"
        "  bne   99f\n"
        "  mov   r0, r2\n"
        "  b.w   ls_tod_latch\n"
        "99:\n"
        "  bx    lr\n"
        "40:\n"
        "  add   r1, r3, r0\n"
        "  ldrb  r2, [r1, %[snapm8]]\n"
        "  ldr.w r1, [r3, %[txf]]\n"
        "  str   r2, [r1]\n"
        "  cmp   r0, #8\n"
        "  bne   99b\n"
        "  movs  r1, #0\n"
        "  str.w r1, [r3, %[c1lat]]\n"
        "  bx    lr\n"
        /* not stepped yet (r1 = its count): its byte is in ring slot ~count */
        "70:\n"
        "  ldrb  r12, [r3, %[crb]]\n"
        "  lsls  r12, r12, #24\n"
        "  bmi   80b\n"
        "  mvns  r1, r1\n"
        "  ubfx  r1, r1, #0, %[rbits]\n"
        "  ldr   r12, 1f\n"
        "  ldr.w r1, [r12, r1, lsl #2]\n"
        "  ubfx  r1, r1, %[db], #8\n"
        "  cmp   r0, #11\n"
        "  beq   75f\n"
        "  adr   r12, 2f\n"
        "  ldrb  r12, [r12, r0]\n"
        "  and.w r2, r1, r12\n"
        "  b     90b\n"
        /* Hours: 12 reads back with PM flipped (measured on a 6526) */
        "75:\n"
        "  adr   r12, 5f\n"
        "  ldrb  r2, [r12, r1]\n"
        "  b     90b\n"
        "  .balign 4\n"
        "1: .word cap_ring\n"
        /* each register's bits */
        "2: .byte 0, 0, 0, 0, 0, 0, 0, 0, 0x0F, 0x7F, 0x7F, 0x9F, 0, 0, 0, 0\n"
        /* Hours, as each byte written reads back */
        "5:\n"
        "  .byte 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F\n"
        "  .byte 0x10, 0x11, 0x92, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F\n"
        "  .byte 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F\n"
        "  .byte 0x10, 0x11, 0x92, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F\n"
        "  .byte 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F\n"
        "  .byte 0x10, 0x11, 0x92, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F\n"
        "  .byte 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F\n"
        "  .byte 0x10, 0x11, 0x92, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F\n"
        "  .byte 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F\n"
        "  .byte 0x90, 0x91, 0x12, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F\n"
        "  .byte 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F\n"
        "  .byte 0x90, 0x91, 0x12, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F\n"
        "  .byte 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F\n"
        "  .byte 0x90, 0x91, 0x12, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F\n"
        "  .byte 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F\n"
        "  .byte 0x90, 0x91, 0x12, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F\n"
        :
        : [crb] "i"(offsetof(ls_shared_t, hwc_cr) + 1u), [todst] "i"(offsetof(ls_shared_t, s.todst)),
          [todm8] "i"(offsetof(ls_shared_t, s.tod) - 8u), [snapm8] "i"(offsetof(ls_shared_t, rs_c1snap) - 8u),
          [c1lat] "i"(offsetof(ls_shared_t, rs_c1lat)), [todw] "i"(offsetof(ls_shared_t, rs_todw)),
          [tlsh] "i"(31u - 4u), [rbits] "i"(LS_RING_BITS), [db] "i"(LS_TODF_BIT(PIN_D0)),
          [txf] "i"(offsetof(ls_shared_t, txf)));
}
#endif /* !LS_HOST */
_Static_assert(T_LATCHED == (1u << 4), "ls_ra_tod: the TOD latch in todst bit 4");
