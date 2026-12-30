/* PicoCIA: the timing and the LED setting a program asks for: kept over a restart, saved in flash.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#include "ls_sw_boot.h"

#include <string.h>

#include <hardware/flash.h>
#include <hardware/structs/pads_bank0.h>
#include <hardware/structs/watchdog.h>
#include <hardware/sync.h>
#include <hardware/timer.h>

#include "ls_board.h"

#define LS_SW_MAGIC   0x50434941u
#define LS_SW_COPY_A  (PICO_FLASH_SIZE_BYTES - 3u * FLASH_SECTOR_SIZE)
#define LS_SW_WAIT_US 50000u

typedef struct {
    uint32_t magic, seq, type, check;
} ls_sw_rec_t;

static uint32_t type_ok(uint32_t type) {
    return (type & ~LS_SW_LED) == 'O' || (type & ~LS_SW_LED) == 'N' ? 1u : 0u;
}
static uint32_t rec_ok(const ls_sw_rec_t *r) {
    return r->magic == LS_SW_MAGIC && r->check == ~(r->seq ^ r->type) ? type_ok(r->type) : 0u;
}
static const ls_sw_rec_t *rec_at(uint32_t i) {
    return (const ls_sw_rec_t *) (XIP_NOCACHE_NOALLOC_BASE + LS_SW_COPY_A + i * FLASH_SECTOR_SIZE);
}
static void rec_save(uint32_t type, uint32_t newer, uint32_t seq) {
    static uint8_t page[FLASH_PAGE_SIZE];
    const ls_sw_rec_t r = {LS_SW_MAGIC, seq, type, ~(seq ^ type)};
    memset(page, 0xFF, sizeof page);
    memcpy(page, &r, sizeof r);
    const uint32_t off = LS_SW_COPY_A + (newer ^ 1u) * FLASH_SECTOR_SIZE;
    const uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(off, FLASH_SECTOR_SIZE);
    flash_range_program(off, page, FLASH_PAGE_SIZE);
    restore_interrupts(irq);
}

/* Before Core 1 starts, with /RES held low. */
void ls_sw_boot(void) {
    const ls_sw_rec_t *const a = rec_at(0u), *const b = rec_at(1u);
    const uint32_t oka = rec_ok(a), okb = rec_ok(b);
    const uint32_t newer = okb != 0u && (oka == 0u || (int32_t) (b->seq - a->seq) > 0) ? 1u : 0u;
    const ls_sw_rec_t *const r = newer != 0u ? b : a;
    uint32_t type = (oka | okb) != 0u ? r->type : 'O';
    const uint32_t req = ls_sw_keep[0], want = ls_sw_keep[1];
    if (ls_sw_keep[2] == ~(req ^ want) && watchdog_hw->reason != 0u && type_ok(want) != 0u) {
        if (req == LS_SW_W3('S', 'A', 'V') && want != type) {
            rec_save(want, newer, (oka | okb) != 0u ? r->seq + 1u : 0u);
            type = want;
        } else if (req == LS_SW_W3('T', 'R', 'Y')) {
            type = want;
        }
    }
    ls_sw_keep[2] = 0u;
    ls_sw_keep[0] = 0u;
    ls_sw_keep[1] = 0u;
    ls_sw.type = type;
    ls_sw.want = type;
    memcpy(ls_sw.info, "PICOCIA", 7u);
}

void __attribute__((noreturn)) ls_sw_restart(void) {
    const uint32_t req = ls_sw.req, want = ls_sw.want;
    busy_wait_us(LS_SW_WAIT_US);
    ls_sw_keep[0] = req;
    ls_sw_keep[1] = want;
    ls_sw_keep[2] = ~(req ^ want);
    ls_res_hold();
    busy_wait_us(20u);
    hw_set_bits(&pads_bank0_hw->io[PIN_RES], PADS_BANK0_GPIO0_ISO_BITS);
    watchdog_hw->scratch[4] = 0u;
    hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
    for (;;) {
    }
}
