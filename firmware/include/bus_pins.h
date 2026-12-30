/* PicoCIA: the C64 bus pins, with compile-time checks that every captured pin lies in the PIO's 32-pin window.
 * PA, PB and /IRQ are open drain: driven low or released, never driven high.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_BUS_PINS_H
#define TRL_BUS_PINS_H

#include "busmap/picocia_hw_1_1.h"

#define PIN_D_COUNT  8
#define PIN_RS_COUNT 4

#if CAP_IN_BASE < BUS_PIO_GPIO_BASE || CAP_IN_BASE + CAP_WIDTH > BUS_PIO_GPIO_BASE + 32
#error "the capture group must lie inside the PIO's 32-pin window (BUS_PIO_GPIO_BASE .. +31)"
#endif
#define BUS_IN_CAP(pin) ((pin) >= CAP_IN_BASE && (pin) < CAP_IN_BASE + CAP_WIDTH)
#if !BUS_IN_CAP(PIN_D0) || !BUS_IN_CAP(PIN_D0 + 7) || !BUS_IN_CAP(PIN_RS0) || !BUS_IN_CAP(PIN_RS0 + 3) || \
    !BUS_IN_CAP(PIN_PHI2) || !BUS_IN_CAP(PIN_CS) || !BUS_IN_CAP(PIN_RW) || !BUS_IN_CAP(PIN_RES)
#error "D0-7, RS0-3, PHI2, /CS, R/W and /RES must all be inside the capture group"
#endif

#define BUS_IN_AUX(pin) ((pin) >= AUX_IN_BASE && (pin) < AUX_IN_BASE + AUX_WIDTH)
#if !BUS_IN_AUX(PIN_TOD) || !BUS_IN_AUX(PIN_PA0) || !BUS_IN_AUX(PIN_PA0 + 7) || !BUS_IN_AUX(PIN_PB0) || \
    !BUS_IN_AUX(PIN_PB0 + 7) || !BUS_IN_AUX(PIN_PC) || !BUS_IN_AUX(PIN_PHI2)
#error "TOD, PA0-7, PB0-7, /PC and PHI2 must all be inside GPIO1 .. 20"
#endif

#endif /* TRL_BUS_PINS_H */
