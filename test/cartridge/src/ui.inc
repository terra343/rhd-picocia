; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; What bank 0 and the screens in code bank 3 share.

UI_BANK    = 3
UI_START   = 0
UI_MENU    = 3
UI_PAGE    = 6
UI_AREA    = 9
UI_COUNTS  = 12
UI_POLL    = 15
UI_END     = 18
UI_LATE    = 21

ACT_GO     = 0
ACT_AGAIN  = 0
ACT_STOP   = 1
ACT_MENU   = 2

AREAS      = 16
ALL_AREAS  = $80        ; `only`: every area, else one's place in the order
ID_TY      = ID_XT + XT_IDS
IDS        = ID_IT + IT_TESTS
        .assert ID_CT = ID_TY + 1, error, "the timing tests don't follow TY1"

S_NONE     = 0
S_RUN      = 1
S_OK       = 2
S_PART     = 3          ; a plug is missing
S_INFO     = 4          ; nothing graded

; `ttest` and `tnow`, by test and chip.
T_RAN      = $80        ; graded; the passes it was bad in are below
T_BADNOW   = $80        ; already counted
T_SEEN     = $40        ; not graded
T_UNLIKE   = $3F        ; how many weren't as expected

LOGENT     = 5
OFFLEN     = 28
LOGMAX     = 80

; By `seqi`, U2's after U1's.
.global only, goal, uact, passcnt, failpass, astate, abad, ttest, tnow, logn, logbuf, lmore, lf, lf_valid, palflag
.global spur_irq, spur_nmi, set_type, set_led, is_type, late
.globalzp ar, seqi, lp
