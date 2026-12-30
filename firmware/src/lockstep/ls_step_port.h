/* PicoCIA: Core 0's names for the model.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_LS_STEP_PORT_H
#define TRL_LS_STEP_PORT_H

#include <stdint.h>

#include "ls4_cia.h"

typedef ls3_t ls_step_t;

/* Bit 0 CNT, 1 /FLAG, 2 SP, 3 TOD. */
#define LS_LV_CNT  1u
#define LS_LV_FLAG 2u
#define LS_LV_ALL  0xFu

#define LS_STEP_IMG(x) ((x)->img.b)

#endif
