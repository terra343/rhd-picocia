; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The zero page the tests share.

        .include "hw.inc"

        .zeropage
cia:    .res 2          ; $DC00 or $DD00
chip:   .res 1          ; 0 for U1, 1 for U2
tid:    .res 1
tcase:  .res 1
ridx:   .res 2
pat:    .res 1
idx:    .res 1
rtmp:   .res 1
ptr:    .res 2
mir:    .res 1
tod50:  .res 1          ; $80 on 50 Hz mains

; The timers: pointers used with Y = 0, then a sweep's values.
tpcr:   .res 2
tplo:   .res 2
tphi:   .res 2
tpicr:  .res 2
tpprb:  .res 2
tpocr:  .res 2
tpblo:  .res 2
tpbhi:  .res 2
tprd:   .res 2          ; read
tpw:    .res 2          ; written
tocia:  .res 2
tvec:   .res 2
thook:  .res 2
tlat:   .res 2
tlatb:  .res 2
ttm:    .res 1          ; 0 for Timer A, 1 for Timer B
tsb:    .res 1
twv:    .res 1
tdd:    .res 1
tsd:    .res 1
tse:    .res 1
tsk:    .res 1
tcbv:   .res 1
tslat:  .res 1
tinfo:  .res 1          ; not 0: not graded
tband:  .res 1          ; not 0: graded within one
tbi:    .res 1
tiwm:   .res 1          ; the timers and spacings not graded
tiw0:   .res 1
tiw1:   .res 1
tci:    .res 1

; The interrupts.
iharm:  .res 1          ; $80: a test takes it; $C0: counted; 0: spurious
ihcnt:  .res 1
ihval:  .res 1
ihicr:  .res 1
icx:    .res 1
icm:    .res 1
ics:    .res 1
icv:    .res 2

; The polls of $0D.
qs:     .res 1          ; cycles between reads
qk:     .res 1
qh:     .res 1
qd0:    .res 1
qwreg:  .res 1
qwval:  .res 1
qmask:  .res 1
qexp:   .res 1
qsi:    .res 1
; In the order of the bytes after a sweep's call.
qtp:    .res 2
qhook:  .res 2
qsn:    .res 1
qkn:    .res 1
qwp:    .res 2
qsplit: .res 1
qa:     .res 1
qmk:    .res 1
qdl:    .res 1
qn:     .res 1
qm:     .res 1
qf:     .res 1
qc:     .res 1
qo:     .res 1
qw:     .res 1
qt:     .res 1
qmx:    .res 1
qpg:    .res 1
qlop:   .res 1
qdop:   .res 1
qlo:    .res 1
qhi:    .res 1
qv:     .res 3          ; the reads
qorg:   .res 11         ; three writes: opcode, value, pointer, wait after
qp:     .res 6

; Readings taken in a window.
        .segment "TBUF"
tbuf:   .res 44
