; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Screen codes, as the C64's character ROM has them.  Only a string's end may be 0.
RULE    = 64
.repeat 26, i
        .charmap $41 + i, 1 + i
.endrepeat

BLACK   = 0
WHITE   = 1
CYAN    = 3
YELLOW  = 7
GREY    = 12
LGREEN  = 13
RED     = 2
LRED    = 10
LGREY   = 15
