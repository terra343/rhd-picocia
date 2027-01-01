; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; A chip's readings, in order.  A change needs a new layout number and a new expected table.
READINGS_LAYOUT = 7
READINGS_COUNT  = 1708

; The reset state.
COLD_AT    = 739
COLD_COUNT = 16

; Each area's first reading, and how many it has.
AREA_AT_1  = 0          ; registers
AREA_RD_1  = 246
AREA_AT_2  = 246        ; Timer A
AREA_RD_2  = 98
AREA_AT_3  = 344        ; Timer B
AREA_RD_3  = 98
AREA_AT_4  = 442        ; one-shot
AREA_RD_4  = 102
AREA_AT_5  = 544        ; cascade and CNT
AREA_RD_5  = 51
AREA_AT_6  = 595        ; PB6 and PB7
AREA_RD_6  = 74
AREA_AT_7  = 669        ; ICR
AREA_RD_7  = 62
AREA_AT_8  = 731        ; /IRQ and /NMI
AREA_RD_8  = 8
AREA_AT_0  = 739        ; reset state
AREA_RD_0  = 16
AREA_AT_11 = 755        ; $0D polls
AREA_RD_11 = 747
AREA_AT_12 = 1502       ; TOD
AREA_RD_12 = 44
AREA_AT_13 = 1546       ; alarm
AREA_RD_13 = 11
AREA_AT_10 = 1557       ; serial port
AREA_RD_10 = 69
AREA_AT_9  = 1626       ; ports
AREA_RD_9  = 82

.assert AREA_AT_0 = COLD_AT && AREA_RD_0 = COLD_COUNT, error, "the reset state's area is not its cold range"
.assert AREA_AT_9 + AREA_RD_9 = READINGS_COUNT, error, "the areas don't end where the readings do"
