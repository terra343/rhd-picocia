/* PicoCIA: Core 1, which answers the CPU's reads and runs the console.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */

#include "ls_console.h"

#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/exception.h>
#include <hardware/structs/busctrl.h>
#include <hardware/structs/systick.h>
#include <hardware/sync.h>
#if LS_USB_CONSOLE || LS_USB_RESET
#include <pico/stdio_uart.h>
#include <pico/stdio_usb.h>
#endif
#include <pico/time.h>

#include "ls_board.h"
#include <hardware/pwm.h>
#include "ls_wcnt_rd.pio.h"
uint8_t __attribute__((aligned(LS_HWB_TBL4_BYTES))) ls_hwb_tbl4[LS_HWB_TBL4_BYTES];

ls_sp_t __attribute__((section(".scratch_y.ls_sp"))) ls_sp;
volatile uint32_t __attribute__((section(".scratch_y.ls_sp"))) ls_sp_rc;
volatile uint32_t __attribute__((section(".scratch_y.ls_sp"))) ls_sp_due2;
volatile uint32_t __attribute__((section(".scratch_y.ls_sp"))) ls_sp_al_rcnt;
#include "ls_hwc_dma.h"
#include "ls_cntw.pio.h"
#include "ls_prb_mask.h"
#include <hardware/structs/watchdog.h>
#include "ls_crash.h"
#include "ls_sw_boot.h"
static uint32_t __uninitialized_ram(ls_boot_win);
uint32_t __uninitialized_ram(ls_sw_keep)[3];
#define LS_BOOT_RETRY_MS 10000u
void __attribute__((noreturn)) ls_boot_stop(uint32_t retry_ms);
#define LS_BOOT_STOP(msg, retry_ms)   \
    do {                              \
        LS_CON(ls_con.fatal = (msg);) \
        ls_boot_stop(retry_ms);       \
    } while (0)
#define ls_boot_check(ok, msg)            \
    do {                                  \
        if (__builtin_expect(!(ok), 0)) { \
            LS_BOOT_STOP(msg, 0u);        \
        }                                 \
    } while (0)
static void __attribute__((noreturn)) ls_fault(void) {
    watchdog_hw->scratch[0] = LS_FAULT_MAGIC | LS_FAULT_FRESH;
    hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
    for (;;) {
    }
}
#if !defined(__ARM_ARCH_8M_MAIN__) || !PICO_RP2350
#error "TRL_LS_ACCESS_NMI: the NMI mask is the RP2350 Cortex-M33's EPPB (datasheet 3.7.5.1)"
#endif
#include <hardware/structs/m33_eppb.h>
_Static_assert(PIO0_IRQ_0 < 32, "PIO0_IRQ_0 is a bit of NMI_MASK0");
#include <hardware/watchdog.h>
#define LS_WD_MS 12000u

#define LS_C1_WAKE_US 5000000u

void ls_port_isr(uint32_t reg);
void __attribute__((used, noinline)) __not_in_flash_func(ls_port_isr)(uint32_t reg) {
    ls_shared_t *const sh = &ls_sh;
    (void) reg;
    *sh->txf = (sio_hw->gpio_in >> PIN_PA0) & 0xFFu;
}

/* In the routes r0 is the register word, r3 is &ls_sh, and only r0 to r3 and r12 are free. */
_Static_assert(offsetof(ls_shared_t, txf) < 4096u && offsetof(ls_shared_t, rs_lcnt) < 4096u &&
                   offsetof(ls_shared_t, s.st) + 2u < 4096u,
               "ldr.w's 12-bit offsets");
_Static_assert(S_MASK_SHIFT == 16, "the ICR mask is st's third byte (the $0D arm's ldrb)");
void __attribute__((used, noinline)) __not_in_flash_func(ls_rs_tail_l)(uint32_t w) {
    (void) w;
    const uint32_t cnt = *ls_sh.rs_tcp;
    ls_sh.rs_lcnt = cnt;
    const uint32_t widx = (0u - cnt) & 0xFFFu;
    ls_sh.rs_tag[widx & 15u] = widx | 0x4000u;
}
_Static_assert(PIN_PB0 < 24, "the PB arm's lsrs #PIN_PB0");
#define LS_PRB_ARM "rspb_isr"
#define LS_TL_F4   "ls_ra_f4"

_Static_assert(offsetof(ls_shared_t, hwc_cr) < 4096u, "ldrh's 12-bit offset");
_Static_assert(LS_HWB_PIO1_BASE == 16u && PIN_PB0 + 6u == 16u, "PB6 / PB7 are bits 0 / 1 of pio1's window");
/* PB6 and PB7 from the engines' drive: the pins rise slowly. */
void __attribute__((naked, used, noinline, section(".ls_po_text"))) ls_prb_fast(void) {
    __asm__ volatile("  ldrh.w r1, [r3, %[crs]]\n"
                     "  ands.w r1, r1, %[mand]\n"
                     "  beq   5f\n"
                     "  orr.w r1, r1, r1, lsr %[fold]\n"
                     "  ldr   r2, 17f\n"
                     "  ldr   r12, [r2]\n"
                     "  bic.w r12, r1, r12, lsl %[oeup]\n"
                     "  mov.w r2, #0xd0000000\n"
                     "  ldr   r2, [r2, #4]\n"
                     "  lsrs  r2, r2, %[pb0]\n"
                     "  bic.w r2, r2, r1, lsl %[up]\n"
                     "  orr.w r2, r2, r12, lsl %[up]\n"
                     "  ldr   r1, 19f\n"
                     "  str   r2, [r1]\n"
                     "  bx    lr\n"
                     "5:\n"
                     "  mov.w r2, #0xd0000000\n"
                     "  ldr   r2, [r2, #4]\n"
                     "  lsrs  r2, r2, %[pb0]\n"
                     "  ldr   r1, 19f\n"
                     "  str   r2, [r1]\n"
                     "  bx    lr\n"
                     "  .balign 4\n"
                     "17: .word %c[padoe]\n"
                     "19: .word %c[txf]\n"
                     :
                     : [crs] "i"(offsetof(ls_shared_t, hwc_cr)), [pb0] "i"(PIN_PB0),
                       [padoe] "i"(PIO1_BASE + offsetof(pio_hw_t, dbg_padoe)),
                       [txf] "i"(PIO0_BASE + offsetof(pio_hw_t, txf) + (4u * LS_ACCESS_SM)), [mand] "i"(LS_PRB_M_AND),
                       [fold] "i"(LS_PRB_M_FOLD), [up] "i"(LS_PRB_M_UP), [oeup] "i"(LS_PRB_OE_UP));
}
_Static_assert(offsetof(ls_shared_t, hwc_cr) < 4096u && LS_PRB_M_AND == 0x02020202u && LS_PRB_M_FOLD == 7u &&
                   LS_PRB_M_UP == 5u && LS_PRB_OE_UP == 1u,
               "PBON at bits 1 / 2 = PB6 / PB7 by lsl 5 (ls_prb_mask.h)");
_Static_assert(LS_HWB_PIO1_BASE == 16u && PIN_PB0 + 6u == 16u, "PB6 / PB7 are bits 0 / 1 of pio1's window");
void __attribute__((naked, used)) rspb_isr(void) {
    __asm__ volatile("  cbz   r0, 30f\n"
                     "  b.w   ls_prb_fast\n"
                     "30:\n"
                     "  b.w   ls_port_isr\n");
}
_Static_assert(LS_HWB_MSD == 40u, "the hot block's lsls #23: BUSY is SIO GPIO_HI_IN bit 8");
void ls_ra_f4(void);
_Static_assert((LS_SP_DUE_M << LS_SP_LAP_SHL) < 256, "ls_ra_f4's cmp: an 8-bit immediate");
_Static_assert(offsetof(ls_shared_t, rs_due_al) < 4096u, "ldr.w's 12-bit offsets");
void ls_sp_tail_l(uint32_t w, uint32_t cnt, uint32_t ans);
/* Tainted: the image adds its bits once Core 0 has stepped the last $0D read. */
void __attribute__((naked, used, section(".ls_f4_isr"))) ls_ra_f4(void) {
    __asm__ volatile(
        "  ldr   r2, 3f\n"
        "  ldr   r2, [r2]\n"
        "  mov.w r12, #0xd0000000\n"
        "  ldr.w r0, [r12, #8]\n" /* SD: the cycle before was a $0D read */
        "  ubfx  r12, r2, %[fa], #2\n"
        "  and   r1, r2, #0x800000\n"
        "  ubfx  r2, r2, %[f4], #1\n"
        "  orr   r12, r12, r1, lsr #16\n"
        "  orr   r12, r12, r2, lsl #4\n"
        "  ldr.w r2, [r3, %[taint]]\n"
        "  ldr.w r1, [r3, %[al]]\n"
        "  orr   r12, r12, r1\n"
        "  ldr   r1, [r3, %[duesp]]\n"
        "  cbnz  r2, 6f\n"
        "  tst.w r0, %[sd]\n"
        "  bne.w ls_ra_f4_adj\n"
        "  cbnz  r1, 60f\n"
        "62:\n"
        "  ldr.w r2, [r3, %[txf]]\n"
        "  str   r12, [r2]\n"
        "  b.w   ls_ra_f4_tail\n"
        "60:\n"
        "  ldr.w r2, [r3, %[tcp]]\n"
        "  ldrb.w r0, [r3, %[msk]]\n"
        "  ldr   r2, [r2]\n"
        "  and   r0, r0, #8\n"
        "  subs  r1, r1, r2\n"
        "  lsls  r1, r1, %[lap]\n"
        "  cmp   r1, %[due]\n"
        "  blo   62b\n"
        "  orr   r12, r12, #8\n"
        "  .global ls_late_p0\n"
        "  .thumb_func\n"
        "ls_late_p0:\n"
        "  beq   62b\n"
        "  ldr.w r2, [r3, %[txf]]\n"
        "  orr   r12, r12, r0, lsl #4\n"
        "  str   r12, [r2]\n"
        "  b.w   ls_ra_f4_tail\n"
        "6:\n"
        "  ldr.w r0, [r3, %[oidx]]\n"
        "  ldr.w r2, [r3, %[lcnt]]\n"
        "  add   r0, r0, r2\n"
        "  lsls  r0, r0, #20\n"
        "  beq   48f\n"
        "  bmi   48f\n"
        "  ldrb  r0, [r3, #13]\n"
        "  movs  r2, #0\n"
        "  and   r0, r0, #0x93\n"
        "  orr   r12, r12, r0\n"
        "  str.w r2, [r3, %[taint]]\n"
        "48:\n"
        "  cmp   r1, #0\n"
        "  bne   60b\n"
        "  b     62b\n"
        "  .balign 4\n"
        "3: .word %c[padout]\n"
        :
        : [duesp] "i"(offsetof(ls_shared_t, rs_due_sp)), [oidx] "i"(offsetof(ls_shared_t, rs_oidx)),
          [lcnt] "i"(offsetof(ls_shared_t, rs_lcnt)), [lap] "i"(LS_SP_LAP_SHL), [due] "i"(LS_SP_DUE_M << LS_SP_LAP_SHL),
          [taint] "i"(offsetof(ls_shared_t, hwc_taint)), [txf] "i"(offsetof(ls_shared_t, txf)),
          [tcp] "i"(offsetof(ls_shared_t, rs_tcp)), [al] "i"(offsetof(ls_shared_t, rs_due_al)),
          [sd] "i"(1u << (LS_HWB_SD - 32u)), [fa] "i"(LS_HWB_FLAG_A - 16u), [f4] "i"(LS_F4_LINE - 16u),
          [padout] "i"(PIO2_BASE + offsetof(pio_hw_t, dbg_padout)), [msk] "i"(offsetof(ls_shared_t, s.st) + 2u));
}
_Static_assert(PIN_IRQ - 32u == 7u && PIN_SP - 32u == 4u,
               "ls_ra_f4: the gate in GPIO_HI_IN bit 7, bit 4 SP's (FLAG4's here)");
_Static_assert(LS_HWB_MASK_B == LS_HWB_MASK_A + 1u && LS_HWB_SD - 32u < 12u,
               "ls_ra_f4: MASK_A and MASK_B adjacent (bits 0 and 1 after the shift); SD a TST immediate");
#define LS_SP_TEXT __attribute__((used, noinline, section(".ls_f4_text2")))
extern volatile uint32_t ls_sp_rc, ls_sp_due2, *ls_hwc_stamp_wr;
static inline __attribute__((always_inline)) void ls_due_retire(uint32_t cnt, uint32_t ans) {
    __asm__ volatile("dmb" ::: "memory");
    if (ls_al_retire_ok(ans) != 0u) {
        ls_sp_al_rcnt = cnt;
        __asm__ volatile("dmb" ::: "memory");
        ls_sh.rs_due_al = 0u;
    }
    if ((ans & 0x08u) != 0u && ls_sp_shown(ls_sh.rs_due_sp, cnt) != 0u) {
        ls_sp_rc = ls_sp_rc + 1u;
        __asm__ volatile("dmb" ::: "memory");
        if (ls_hwc_stamp_wr != NULL) {
            *ls_hwc_stamp_wr = (uint32_t) (uintptr_t) &ls_sh.rs_due_sp;
        }
        const uint32_t next = ls_sp_due2;
        ls_sh.rs_due_sp = (next != 0u && ls_sp_shown(next, cnt) == 0u) ? next : 0u;
        if (next != 0u) {
            ls_sp_due2 = 0u;
        }
    }
}
void LS_SP_TEXT ls_sp_tail_l(uint32_t w, uint32_t cnt, uint32_t ans) {
    (void) w;
    ls_due_retire(cnt, ans);
    ls_sh.rs_lcnt = cnt;
    const uint32_t widx = (0u - cnt) & 0xFFFu;
    ls_sh.rs_tag[widx & 15u] = widx | 0x4000u;
}
static void __attribute__((naked, used)) __not_in_flash_func(ls_access_isr)(void) {
    __asm__ volatile(
        "  ldr   r3, 9f\n"
        "  ldr.w r2, [r3, %[rxf]]\n"
        "  ldr   r0, [r2]\n"
        "  and   r1, r0, #15\n"
        "  sub   r2, r1, #4\n"
        "  cmp   r2, #3\n"
        "  bls   2f\n"
        "  cmp   r1, #2\n"
        "  blo   3f\n"
        "  cmp   r1, #13\n"
        "  bhs   7f\n"
        "  sub   r2, r1, #8\n"
        "  cmp   r2, #3\n"
        "  bls.w ls_ra_tod\n"
        "  ldr.w r2, [r3, %[txf]]\n"
        "  ldrb  r1, [r3, r1]\n"
        "  str   r1, [r2]\n"
        "  bx    lr\n"
        "2:\n"
        "  and   r12, r1, #2\n"
        "  ldr   r2, 20f\n"
        "  ldr.w r12, [r2, r12, lsl #3]\n"
        "  tst   r1, #2\n"
        "  bne   80f\n"
        "  ldrb.w r1, [r3, %[rbo] + 1]\n"
        "  tst   r1, #0x80\n"
        "  bne   87f\n"
        "22:\n"
        "  eor.w r12, r12, r12, asr #31\n"
        "84:\n"
        "  lsls  r1, r0, #31\n"
        "  it    ne\n"
        "  lsrne r12, r12, #8\n"
        "  ldr.w r1, [r3, %[txf]]\n"
        "  str.w r12, [r1]\n"
        "  bx    lr\n"
        /* In a cascade engine B's X is one too high.  Serve the latch for an underflow's word or X = 0, X while Timer A holds
         * after a counted underflow, else X - 1 (measured on a 6526). */
        "80:\n"
        "  .global ls_ra_tbr\n"
        "ls_ra_tbr:\n"
        "  ldrh.w r1, [r3, %[rbo]]\n"
        "  and   r1, r1, #0x88888888\n"
        "  cmp   r1, %[rbon]\n"
        "  bne   86f\n"
        "  cmp   r12, #0\n"
        "  blt   22b\n"
        "  beq   82f\n"
        "  ldr   r1, [r2, %[irqo]]\n"
        "  tst   r1, %[runa]\n"
        "  beq   83f\n"
        "  ldr   r1, [r2]\n"
        "  ldr.w r2, [r3, %[lat]]\n"
        "  cmp   r1, r2\n"
        "  it    ne\n"
        "  cmnne r1, #1\n" /* -1: latch 0, always a hold */
        "  bne   85f\n"
        "  ldrb.w r2, [r3, %[cnt]]\n" /* Timer A's hold: 2 if its underflow counted, 0 if INMODE 11 held it back */
        "  add.w r12, r12, r2, lsr #1\n"
        "85:\n"
        "  sub   r12, r12, #1\n"
        "  lsls  r1, r0, #31\n"
        "  it    ne\n"
        "  lsrne r12, r12, #8\n"
        "  ldr.w r1, [r3, %[txf]]\n"
        "  str   r12, [r1]\n"
        "  bx    lr\n"
        "83:\n"
        "  ldrb.w r1, [r3, %[cnta]]\n" /* a one-shot's underflow */
        "  ldrb.w r2, [r3, %[cnt]]\n"
        "  and   r1, r1, r2, lsr #1\n"
        "  add   r12, r12, r1\n"
        "  b     85b\n"
        "86:\n"
        "  tst   r1, %[rbon]\n"
        "  beq   22b\n" /* not rendering */
        "  cmp   r12, #0\n"
        "  blt   22b\n"
        "  beq   82f\n"
        "  tst   r1, %[rbcn]\n"
        "  beq   88f\n"
        "  ldrb.w r2, [r3, %[cnta]]\n"
        "  ubfx  r2, r2, #3, #1\n"
        "  add   r12, r12, r2\n"
        "  b     85b\n"
        "88:\n"
        "  ldrb.w r2, [r3, %[cnta]]\n"
        "  and   r2, r2, #1\n"
        "  add   r12, r12, r2\n"
        "  b     85b\n"
        "87:\n"
        "  cmp   r12, #0\n"
        "  blt   22b\n"
        "  it    eq\n"
        "  ldreq.w r12, [r3, %[lat]]\n"
        "  beq   84b\n"
        "  ldrb.w r2, [r3, %[cnta]]\n"
        "  ubfx  r2, r2, #3, #1\n"
        "  add   r12, r12, r2\n"
        "  b     85b\n"
        "82:\n"
        "  ldr.w r12, [r3, %[lat] + 4]\n"
        "  b     84b\n"
        "3:\n"
        "  mov   r0, r1\n"
        "  b.w   " LS_PRB_ARM "\n"
        "7:\n"
        "  cmp   r1, #13\n"
        "  beq.w " LS_TL_F4 "\n"
        "  ldr   r2, 25f\n"
        "  ldr   r2, [r2]\n"
        "  and   r12, r1, #1\n"
        "  lsr.w r2, r2, r12\n"
        "  add   r12, r3, r12\n"
        "  ldrb.w r12, [r12, %[cr]]\n"
        "  bic   r12, r12, #0x11\n"
        "  ubfx  r2, r2, %[runb], #1\n"
        "  orr   r12, r12, r2\n"
        "  ldr.w r2, [r3, %[txf]]\n"
        "  str   r12, [r2]\n"
        "  bx    lr\n"
        "  .balign 4\n"
        "9: .word ls_sh\n"
        "20: .word %c[eng]\n"
        "25: .word %c[p1irq]\n"
        :
        : [rxf] "i"(offsetof(ls_shared_t, rxf)), [txf] "i"(offsetof(ls_shared_t, txf)),
          [eng] "i"(PIO1_BASE + offsetof(pio_hw_t, rxf_putget)), [p1irq] "i"(PIO1_BASE + offsetof(pio_hw_t, irq)),
          [runb] "i"(LS_HWC_RUN_FLAG), [runa] "i"(1u << LS_HWC_RUN_FLAG),
          [irqo] "i"((int) offsetof(pio_hw_t, irq) - (int) offsetof(pio_hw_t, rxf_putget)),
          [cr] "i"(offsetof(ls_shared_t, hwc_cr)), [rbo] "i"(offsetof(ls_shared_t, hwc_rb) + LS_HWC_RB_BYTE),
          [rbon] "i"(LS_HWC_RB_ON), [rbcn] "i"(LS_HWC_RB_CNT), [cnt] "i"(offsetof(ls_shared_t, hwc_cnt) + 2u),
          [lat] "i"(offsetof(ls_shared_t, hwc_lat32)), [cnta] "i"(offsetof(ls_shared_t, hwc_cnta)));
}
#define LS_C1_TICK_CLK 3000000u
_Static_assert(LS_C1_TICK_CLK - 1u <= 0x00FFFFFFu, "SysTick's reload is 24 bits");
static void __scratch_x("ls_c1_idle") ls_c1_tick(void) {}
static void ls_c1_sleep_init(void) {
    exception_set_exclusive_handler(SYSTICK_EXCEPTION, ls_c1_tick);
    exception_set_priority(SYSTICK_EXCEPTION, 0xFFu);
    systick_hw->csr = 0u;
    systick_hw->rvr = LS_C1_TICK_CLK - 1u;
    systick_hw->cvr = 0u;
    systick_hw->csr = M33_SYST_CSR_ENABLE_BITS | M33_SYST_CSR_TICKINT_BITS | M33_SYST_CSR_CLKSOURCE_BITS;
}
static void __scratch_x("ls_c1_idle") __attribute__((noinline)) ls_c1_idle_until(uint32_t until_us) {
    while ((int32_t) (timer_hw->timerawl - until_us) < 0 && ls_sw.req == 0u) {
        __wfi();
    }
}

#if LS_USB_CONSOLE
static void print_banner(void) {
    printf("\n=== PicoCIA %s, board %s ===\n", LS_IMAGE_NAME, BUS_BOARD_NAME);
    printf("PICOCIA-LS VERDICT: %s | sample faults %lu, ring lost %lu\n",
           ls_loop.sample_faults == 0u && ls_con.ring_lost == 0u ? "CLEAN" : "FAULT",
           (unsigned long) ls_loop.sample_faults, (unsigned long) ls_con.ring_lost);
}
#endif

void ls_core1_entry(void) {
    /* Before anything can fault. */
    const uint32_t died =
        ls_crash_boot_died(watchdog_hw->reason, watchdog_hw->scratch[0], watchdog_hw->scratch[4], ls_boot_win);
    watchdog_hw->scratch[0] &= ~LS_FAULT_FRESH;
    ls_boot_win = LS_BOOT_WIN;
    (void) exception_set_exclusive_handler(HARDFAULT_EXCEPTION, ls_fault);

#if LS_USB_CONSOLE || LS_USB_RESET
    /* These interrupts must be Core 1's, never Core 0's. */
    alarm_pool_init_default();
    stdout_uart_init();
    (void) stdio_usb_init();
#endif
    if (died != 0u) {
        LS_BOOT_STOP("the boot before this one faulted or hung", LS_BOOT_RETRY_MS);
    }

    while (ls_ready == 0u) {
        LS_CON(if (ls_con.fatal != NULL) {
            printf("picocia: Core 0 stopped: %s\n", ls_con.fatal);
            busy_wait_ms(1000u);
        })
        tight_loop_contents();
    }
    __dmb();

    ls_c1_sleep_init();
    /* A fault in the NMI runs no handler: only the watchdog can reset the board. */
    watchdog_enable(LS_WD_MS, true);
    const uint access_irq = (uint) pio_get_irq_num(pio0, 0);
    (void) exception_set_exclusive_handler(NMI_EXCEPTION, ls_access_isr);
    irq_set_enabled(access_irq, false);
    pio_set_irqn_source_enabled(pio0, 0, pio_get_rx_fifo_not_empty_interrupt_source(LS_ACCESS_SM), true);
    ls_boot_check(access_irq == PIO0_IRQ_0, "the access SM's IRQ is not PIO0_IRQ_0");
    eppb_hw->nmi_mask[0] = 1u << PIO0_IRQ_0;
    ls_boot_check((pio0->ctrl & (1u << LS_ACCESS_SM)) == 0u, "the access SM was already running");
    pio_sm_set_enabled(pio0, LS_ACCESS_SM, true);
    ls_sh.rs_lastw = 0u;
    {
        const int woff = pio_add_program(pio0, &ls_wcnt_rd_program);
        ls_boot_check(woff >= 0, "the write push did not load");
        {
            const int coff = pio_add_program(pio0, &ls_cntw_program);
            ls_boot_check(coff + 4 == woff, "the CNT watcher is not next to the write push");
            const bool cok = ls_cntw_program_init(pio0, LS_HWC_CNTW_SM, (uint) coff, LS_HWB_MSD);
            ls_boot_check(cok, "the CNT watcher did not start");
            io_bank0_hw->io[LS_HWB_MSD].ctrl =
                ((uint32_t) GPIO_FUNC_PIO0 << IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB) |
                (ls_sw_led() != 0u ? (uint32_t) GPIO_OVERRIDE_INVERT << IO_BANK0_GPIO0_CTRL_INOVER_LSB
                                   : (uint32_t) GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB);
            pio_sm_set_enabled(pio0, LS_HWC_CNTW_SM, true);
            const uint32_t built = ls_hwc_build((uint32_t *) (uintptr_t) ls_hwb_tbl4);
            ls_boot_check(built != 0u, "the write programs' build failed");
        }
        const bool wok = ls_wcnt_rd_program_init(pio0, LS_WCNT_SM, (uint) woff, (uint32_t) (uintptr_t) ls_hwb_tbl4);
        ls_boot_check(wok, "the write push did not start");
        ls_sh.hwc_taint = 1u;
        ls_sh.hwc_cr = 0u;
        ls_sh.hwc_rb = 0u;
        ls_hwc_start(((const uint32_t *) (uintptr_t) ls_hwb_tbl4)[0]);
        pio_sm_set_enabled(pio0, LS_WCNT_SM, true);
        busy_wait_us(20);
        pio1->fdebug = 0xFFFFFFFFu;
    }
    {
        _Static_assert(PIN_CNT == 35, "the stamp's slice is GPIO35's: PWM 9B");
        ls_boot_check(pwm_gpio_to_slice_num(PIN_CNT) == LS_CNTS_SLICE && pwm_gpio_to_channel(PIN_CNT) == PWM_CHAN_B,
                      "CNT is not PWM slice 9's B input");
        ls_sh.rs_due_al = 0u;
        dma_channel_claim(LS_CNTS_CH);
        dma_channel_claim(LS_HWC_DL_CH);
        dma_channel_set_trans_count(LS_HWC_DL_CH, 1u, false);
        dma_channel_config d = dma_channel_get_default_config(LS_CNTS_CH);
        channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
        channel_config_set_read_increment(&d, false);
        channel_config_set_write_increment(&d, false);
        channel_config_set_dreq(&d, pwm_get_dreq(LS_CNTS_SLICE));
        dma_channel_configure(LS_CNTS_CH, &d, &ls_sh.rs_due_sp, ls_sh.rs_tcp, dma_encode_endless_transfer_count(),
                              false);
        pwm_config c = pwm_get_default_config();
        pwm_config_set_clkdiv_mode(&c, PWM_DIV_B_RISING);
        pwm_config_set_clkdiv_int(&c, 1u);
        pwm_config_set_wrap(&c, 7u);
        pwm_init(LS_CNTS_SLICE, &c, false); /* a running slice takes a new TOP a wrap late */
        gpio_set_function(PIN_CNT, GPIO_FUNC_PWM);
        ls_hwc_ser_pads();
    }
    {
        _Static_assert(PIN_TOD == 19 && LS_HWT_TOD_SLICE == 1u, "the TOD stamp's slice is GPIO19's (PWM 1B)");
        ls_boot_check(pwm_gpio_to_slice_num(PIN_TOD) == LS_HWT_TOD_SLICE && pwm_gpio_to_channel(PIN_TOD) == PWM_CHAN_B,
                      "TOD is not PWM slice 1's B input");
        ls_sh.hwt_tod = 0u;
        dma_channel_claim(LS_HWT_TOD_CH);
        dma_channel_config d = dma_channel_get_default_config(LS_HWT_TOD_CH);
        channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
        channel_config_set_read_increment(&d, false);
        channel_config_set_write_increment(&d, false);
        channel_config_set_dreq(&d, pwm_get_dreq(LS_HWT_TOD_SLICE));
        dma_channel_configure(LS_HWT_TOD_CH, &d, (void *) &ls_sh.hwt_tod, (const void *) ls_sh.rs_tcp,
                              dma_encode_endless_transfer_count(), true);
        pwm_config c = pwm_get_default_config();
        pwm_config_set_clkdiv_mode(&c, PWM_DIV_B_RISING);
        pwm_config_set_clkdiv_int(&c, 1u);
        pwm_config_set_wrap(&c, 0u);
        pwm_init(LS_HWT_TOD_SLICE, &c, false);
        gpio_set_function(PIN_TOD, GPIO_FUNC_PWM);
        pwm_set_enabled(LS_HWT_TOD_SLICE, true);
    }
    ls_isr_armed = 1u;
    ls_boot_win = 0u;
    /* Don't sleep yet: a C64 power switch would then fault the USB task. */
    uint32_t res_held = 1u;
    for (const uint32_t t0 = time_us_32(); time_us_32() - t0 < (uint32_t) LS_PRD_BOOTWAIT_MS * 1000u;) {
        if (res_held != 0u && ls_loop_us != 0u && time_us_32() - ls_loop_us >= LS_RES_HOLD_AFTER_US) {
            ls_res_release();
            res_held = 0u;
        }
        tight_loop_contents();
    }
    if (res_held != 0u) {
        ls_res_release();
    }

    uint32_t next_us = time_us_32();
    while (true) {
        next_us += LS_C1_WAKE_US;
        ls_c1_idle_until(next_us);
        watchdog_update();
        if (ls_sw.req != 0u) {
            ls_sw_restart();
        }
        LS_CON(print_banner(); watchdog_update();)
    }
}

#if LS_USB_CONSOLE
#define LS_BS_SECT
#else
#define LS_BS_SECT section(".scratch_x.ls_boot_stop")
#endif
void __attribute__((noreturn, noinline, used, LS_BS_SECT)) ls_boot_stop(uint32_t retry_ms) {
    if (ls_crash_stop_here(ls_boot_win) == 0u) {
        /* The read responder may be driving D0 to D7, so reset, don't stop. */
        __asm__ volatile("bkpt #0");
        for (;;) {
        }
    }
    if (get_core_num() == 0u) {
        __dmb();
        for (;;) {
            tight_loop_contents();
        }
    }
    pio_sm_set_enabled(pio0, LS_ACCESS_SM, false);
    eppb_hw->nmi_mask[0] = 0u;
    ls_boot_win = 0u;
    hw_clear_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
    const uint32_t t0 = time_us_32();
    for (;;) {
        LS_CON(printf("picocia " LS_IMAGE_NAME ": BOOT STOPPED: %s\n", ls_con.fatal); busy_wait_ms(1000u);)
        if (retry_ms != 0u && (time_us_32() - t0) / 1000u >= retry_ms) {
            watchdog_hw->scratch[4] = 0u;
            hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
        }
    }
}
void __attribute__((noreturn, used, section(".ls_pa_text"))) hard_assertion_failure(void) {
    LS_BOOT_STOP("a hard_assert failed", 0u);
}
void __attribute__((noreturn, used, section(".ls_pa_text"))) _exit(__unused int status) {
    LS_BOOT_STOP("exit or panic", 0u);
}
#if !LS_USB_CONSOLE && !LS_USB_RESET
/* The SDK's panic would bring in printf. */
void __attribute__((noreturn, used, section(".ls_pa_text"))) ls_panic(void) {
    ls_boot_stop(0u);
}
#endif
