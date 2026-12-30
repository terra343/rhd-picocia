/* PicoCIA: the board's PIO, DMA, PWM and GPIO allocation.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_BOARD_H
#define TRL_LS_BOARD_H

#include <stdint.h>

#include "ls_shared.h"
#include "ls_sw.h"

/* All three PIO blocks are at GPIO base 16. */
#define LS_CAP_SM     0u
#define LS_ACCESS_SM  1u
#define LS_OUT_DEC_SM 0u
#define LS_PC_FLAG    7u
#define LS_W0D_FLAG   4u
#define LS_F4P_PC_SM  0u
#define LS_WCNT_SM    2u

#define LS_ENG_SM_A       0u
#define LS_ENG_SM_B       1u
#define LS_ENG_SM_P       3u
#define LS_HWC_RISE_SM    2u
#define LS_HWB_ONSET_FLAG 2u
#define LS_HWB_FIRE_FLAG  4u
#define LS_HWC_RUN_FLAG   4u

#define LS_HWB_PIO1_BASE 16u

#define LS_ASS_SM_C 1u
#define LS_ASS_SM_A 2u
#define LS_ASS_SM_B 3u

#define LS_HWT_TOD_CH    2u
#define LS_HWT_TOD_SLICE 1u
#define LS_CNTS_CH       6u
#define LS_CNTS_SLICE    9u
#define LS_HWC_P_CH      4u
#define LS_HWC_LDW_CH    5u
#define LS_HWC_EXW_CH    3u
#define LS_HWC_RQ_CH     7u
#define LS_HWC_LDR_CH    8u
#define LS_HWC_EXR_CH    11u
#define LS_HWC_T_CH      12u
#define LS_HWC_SN1_CH    9u
#define LS_HWC_SN2_CH    10u
#define LS_HWC_TR_CH     13u
#define LS_HWC_DL_CH     14u
#define LS_HWC_SN1B_CH   15u

#define LS_HWB_SLICE      11u
#define LS_HWB_MASK_SLICE 10u
#define LS_HWB_CLEAN_A    46u
#define LS_HWB_CLEAN_B    47u
#define LS_HWB_A_INV      (1u << 2)
#define LS_HWB_B_INV      (1u << 3)
#define LS_HWB_FLAG_A     40u
#define LS_HWB_FLAG_B     41u
#define LS_HWB_SD         42u
#define LS_HWB_MSD        40u
#define LS_F4P_COPY       43u
#define LS_HWB_MASK_A     44u
#define LS_HWB_MASK_B     45u
#define LS_F4_LINE        44u
#define LS_F4_SINK        45u
#define LS_F4_MASK        18u
/* SET_BASE bit 3 moves `set pins` from /IRQ's gate (GPIO39) to a sink (GPIO47), whose pad is PWM's. */
#define LS_ASS_SINK_PIN 47u
#define LS_ASS_SINK     (1u << 8)
/* Bit 0 set: a store that unmasks.  In force mode they point at a dummy word. */
extern uint32_t ls_w5_f4dst[8], ls_w5_f4n;
extern volatile uint32_t ls_w5_rel;
void ls_w5_sm1(uint32_t mode, uint32_t pin);
void ls_w5_res(uint32_t force);
void ls_w5_res_gate(void);
/* BUSY is GPIO40's input forced high; idle, the LED's pad reads low, inverted if the LED is lit. */
static inline uint32_t ls_busy_bits(void) {
    return ls_sw_led() != 0u ? 1u << 17 : 3u << 16;
}
#define LS_HWB_MASK_NONE 19u

#define LS_HWB_TBL4_BYTES 16384u
extern uint32_t ls_hwc_pinctrl[2][3];
extern volatile uint32_t ls_hwc_rsl[2];
#define ls_hwc_rs1 (ls_hwc_rsl[0])
extern uint32_t ls_hwc_r_idle;
void ls_hwc_ser_reset(void);

/* A count names a word only within one lap. */
#define LS_RING_BITS  12u
#define LS_RING_WORDS (1u << LS_RING_BITS)
#define LS_CAP_XFERS  (1u << 27)

extern volatile uint32_t ls_loop_us;
#if LS_USB_CONSOLE
typedef struct {
    uint32_t ring_lost;
    const char *fatal;
} ls_con_t;
extern volatile ls_con_t ls_con;
#endif

/* Holds /RES low until Core 0's loop runs, so that no KERNAL write is missed.  Call it again after
 * gpio_set_function() or pio_gpio_init(), which clear the override. */
#include "hardware/address_mapped.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#define LS_RES_HOLD_AFTER_US 10000u
static inline void ls_res_hold(void) {
    io_bank0_hw->io[PIN_RES].ctrl =
        (io_bank0_hw->io[PIN_RES].ctrl & ~(IO_BANK0_GPIO0_CTRL_OEOVER_BITS | IO_BANK0_GPIO0_CTRL_OUTOVER_BITS)) |
        (IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_ENABLE << IO_BANK0_GPIO0_CTRL_OEOVER_LSB) |
        (IO_BANK0_GPIO0_CTRL_OUTOVER_VALUE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB);
    hw_clear_bits(&pads_bank0_hw->io[PIN_RES], PADS_BANK0_GPIO0_ISO_BITS | PADS_BANK0_GPIO0_OD_BITS);
}
static inline void ls_res_release(void) {
    hw_clear_bits(&io_bank0_hw->io[PIN_RES].ctrl, IO_BANK0_GPIO0_CTRL_OEOVER_BITS | IO_BANK0_GPIO0_CTRL_OUTOVER_BITS);
}
extern volatile uint32_t ls_ready;
extern volatile uint32_t ls_isr_armed;
extern ls_loop_t ls_loop;

void ls_core1_entry(void);

#endif
