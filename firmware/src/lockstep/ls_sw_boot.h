/* PicoCIA: the timing and the LED setting a program asks for: kept over a restart, saved in flash.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef LS_SW_BOOT_H
#define LS_SW_BOOT_H

#include "ls_sw.h"

extern uint32_t ls_sw_keep[3];
void ls_sw_boot(void);
void __attribute__((noreturn)) ls_sw_restart(void);

#endif
