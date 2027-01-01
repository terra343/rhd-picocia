; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The C64's CIA registers, and what the test sources share.

CIA1    = $DC00
CIA2    = $DD00

; A 6526's registers (MOS 6526 datasheet, the register map).
PRA     = $00
PRB     = $01
DDRA    = $02
DDRB    = $03
TALO    = $04
TAHI    = $05
TBLO    = $06
TBHI    = $07
TOD10   = $08
TODSEC  = $09
TODMIN  = $0A
TODHR   = $0B
SDR     = $0C
ICR     = $0D
CRA     = $0E
CRB     = $0F

; `cia` points to the chip under test, so one body serves both.
.globalzp cia, chip, tid, tcase, ridx, pat, idx, rtmp, ptr, mir, tod50

; Takes the reading in A.  It may use A, X and Y.
.global report
.global rg_all, chip_idle

.globalzp tpcr, tplo, tphi, tpicr, tpprb, tpocr, tpblo, tpbhi, tprd, tpw, tocia, tvec, thook, tlat, tlatb, ttm
.globalzp tsb, twv, tdd, tsd, tse, tsk, tcbv, tslat, tinfo, tiwm, tiw0, tiw1, tci, tband

.global ta_all, tb_all, os_all, cc_all, pb1, pb2, pb3
.global td_all, al_all, sp_a, sp_b, po_a, po_b, sput, pdetect, plugs
.globalzp tbi
.global tbuf

ID_TD      = 45
ID_AL      = 52
TOD_AL_RLE = 15
ID_PB3     = 26
ID_SP      = 55         ; SP1 is U1's run of the first test, SP2 U2's
SP_RLE_A   = 22
SP_RLE_B   = 25
ID_PO      = 59
ID_XT      = 67         ; XT1, XT4, XT5, XT2, XT6 and XT3
ID_XPAIR   = ID_XT
ID_XREAD   = ID_XT + 1
ID_XMOVE   = ID_XT + 2
ID_XALARM  = ID_XT + 3
ID_XAMASK  = ID_XT + 4
ID_XFLAG   = ID_XT + 5
XT_IDS     = 6
ID_CT      = ID_XT + XT_IDS + 1     ; after TY1
CT_TESTS   = 9
ID_IT      = ID_CT + CT_TESTS
IT_TESTS   = 4
CT_CELLS   = 6          ; where the first area's interrupt tests start
CT_LATE    = 7
TM_BANK    = 4
PLUG_USER  = $01        ; `plugs`: those found at start-up
PLUG_KEYB  = $02
PLUG_CTRL  = $04
PLUG_CASS  = $08
PLUG_SER   = $10
SKIP       = $80        ; with an ID: this chip doesn't run it
TOD_BANK   = 2          ; code bank 2, and its entries
B2_TD      = 0
B2_AL      = 3
B2_PARK    = 6
B2_SPA     = 9
B2_SPB     = 12
B2_POA     = 15
B2_POB     = 18
B2_PLUGS   = 21
B2_XPAIR   = 24
B2_XALARM  = 27
B2_XFLAG   = 30
B2_XREAD   = 33
B2_XMOVE   = 36
B2_XAMASK  = 39

; Passes over the A readings that this chip or its plugs can't give.
.global skipn, plugs

; `rs_snap` must run before anything writes to a CIA.
.globalzp iharm, ihcnt, ihval, ihicr, icx, icm, ics, icv
.global ic_all, ir_all, rs_all, rs_snap, ih_handler

; `mains` is 50, 60 or 0.
.globalzp qs, qk, qh, qd0, qwreg, qwval, qmask, qexp, qsi, qsn, qkn, qtp, qhook, qwp, qsplit, qa, qmk, qdl, qn, qm, qf, qc, qo, qw, qt, qmx, qpg, qlop, qdop, qlo, qhi
.globalzp qv, qorg, qp
.global q_all, mains
