/* PicoCIA: the pin map of the HW 1.1 board.  No level shifters: the RP2354B's pads (A4 silicon, 5 V tolerant) sit on
 * the 5 V bus.  PA / PB have 4.7 kOhm pull-ups on the board, so their pads take no internal pull.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef TRL_BUSMAP_PICOCIA_HW_1_1_H
#define TRL_BUSMAP_PICOCIA_HW_1_1_H

#define BUS_BOARD_NAME "picocia_hw_1_1"

#define PIN_PA0  2  /* PA0-PA7 -> 2..9 */
#define PIN_PB0  10 /* PB0-PB7 -> 10..17 */
#define PIN_PC   18
#define PIN_TOD  19
#define PIN_PHI2 20
#define PIN_D0   21 /* D0-D7 -> 21..28 */
#define PIN_RW   29
#define PIN_RS0  30 /* A0-A3 -> 30..33 */
#define PIN_CS   34
#define PIN_CNT  35
#define PIN_SP   36
#define PIN_FLAG 37
#define PIN_RES  38
#define PIN_IRQ  39 /* the 2N7002 gate, active HIGH */

/* The PIO sees GPIO16 to 47. */
#define BUS_PIO_GPIO_BASE 16
/* One `in pins, 19` from GPIO20 captures phi2 to /RES. */
#define CAP_IN_BASE 20
#define CAP_WIDTH   19

/* GPIO1 to 20, which Core 0 conditions as one range at boot. */
#define AUX_IN_BASE 1
#define AUX_WIDTH   20

#define BUS_IRQ_GATE_ACTIVE_HIGH 1

#endif
