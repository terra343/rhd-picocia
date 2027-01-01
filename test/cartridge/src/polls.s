; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The ICR polled at tight spacings, at every phase.  A case is one event and three reads of the ICR a fixed number of
; cycles apart, kept in A, X and Y so that nothing between them costs a cycle.  The sequence is generated in RAM,
; because the reads are absolute.  The phase moves the event against the reads one cycle at a time across a spacing.

        .include "hw.inc"
        .include "tmacros.inc"

        .export q_all
        .import report, skipn
        .import gate_s, tsetup, tload, crv, delay, ptrset, ccstop
        .import ic_idle, icrr, ic_timer

ID_Q    = 37
QSN     = 11            ; the full sweep's spacings
D0      = 24            ; a timer case's first read, in cycles from the start
QCODE   = 56            ; the longest sequence
D_SP    = 69            ; where a byte's end is looked for

        .bss
qcode:  .res QCODE
        .assert >qcode = >(qcode + QCODE - 1), error, "a generated loop could cross a page"
qaggt:  .res QSN        ; each spacing's summed digests

        .segment "ENDL"

; Appends A to the sequence at X.
qe:     sta qcode,x
        inx
        rts

; Appends a wait of A cycles, which can't be 1: from 12, a loop of 5 a turn that counts in the register qlop and qdop
; name, then nops, and a `bit` of the zero page for an odd cycle.
qpad:   sta qn
        cmp #12
        bcc @tail
        sec
        sbc #1                  ; n = 5m + 1 + r, for ldx #m, m turns of dex and bne, and r
        ldy #0
@dv:    cmp #5
        bcc @dd
        sbc #5
        iny
        bne @dv
@dd:    cmp #1                  ; 1 can't be made: one turn less and 6 instead
        bne @ok
        dey
        lda #6
@ok:    sta qn
        lda qlop
        jsr qe
        tya
        jsr qe
        lda qdop
        jsr qe
        lda #$D0
        jsr qe
        lda #$FD
        jsr qe
@tail:  lda qn
        beq @r
        lsr a
        sta qn
        bcc @nops
        lda #$24                ; bit $EA, whose operand is a nop
        jsr qe
        lda #$EA
        jsr qe
        dec qn
@nops:  lda qn
        beq @r
@n:     lda #$EA
        jsr qe
        dec qn
        bne @n
@r:     rts

; Appends the address of the chip's ICR.
qaddr:  lda #ICR
        jsr qe
        lda cia+1
        jmp qe

; Appends a read of the ICR with opcode A, qs cycles after the one before.
qrd:    pha
        lda qs
        sec
        sbc #4
        jsr qpad
        pla
        jsr qe
        jmp qaddr

; Generates the sequence: the writes or reads of qorg, each with its wait after, then the reads of the ICR, the first
; qd0 cycles after the last of them.
qgen:   ldx #0
        lda #$A0               ; count in Y, which only a third read needs
        sta qlop
        lda #$88
        sta qdop
        lda qwreg
        bne @x
        lda qs
        cmp #5
        bne @y
@x:     lda #$A2               ; count in X, because Y holds an index or a value
        sta qlop
        lda #$CA
        sta qdop
@y:     lda #0
        sta qt                  ; the write, times 4
@o:     ldy qt
        lda qorg,y
        beq @reads
        cmp #$91
        bne @ld
        lda #$A9
        jsr qe
        lda qorg+1,y            ; qe keeps Y
        jsr qe
@ld:    lda qorg,y
        jsr qe
        lda qorg+2,y
        jsr qe
        lda qt
        cmp #8
        bcs @next               ; no wait after the third
        lda qorg+4,y
        beq @next               ; the last
        lda qorg+3,y
        jsr qpad
@next:  lda qt
        clc
        adc #4
        sta qt
        cmp #12
        bcc @o
@reads: lda qwreg
        bne @mid
        lda qs
        cmp #5
        beq @five
        lda qd0
        sec
        sbc #4
        jsr qpad
        lda #$AD                ; lda abs
        jsr qe
        jsr qaddr
        lda #$AE                ; ldx abs
        jsr qrd
        lda #$AC                ; ldy abs
        jsr qrd
        jmp @end
@five:  lda #$A0                ; ldy #$80: a spacing of 5 needs loads indexed across a page
        jsr qe
        lda #$80
        jsr qe
        lda qd0
        sec
        sbc #7
        jsr qpad
        lda #$B9                ; lda abs,y
        jsr qe
        jsr qaddr5
        lda #$BE                ; ldx abs,y
        jsr qe
        jsr qaddr5
        jmp @end
@mid:   lda #$A0                ; ldy #value, for a write between two reads
        jsr qe
        lda qwval
        jsr qe
        lda qd0
        sec
        sbc #6
        jsr qpad
        lda #$AD
        jsr qe
        jsr qaddr
        lda #$8C                ; sty abs
        jsr qe
        lda qwreg
        jsr qe
        lda cia+1
        jsr qe
        lda qs
        sec
        sbc #8
        jsr qpad
        lda #$AE
        jsr qe
        jsr qaddr
@end:   lda #$60
        jmp qe

        .segment "HIGH"

; The ICR's address less the index $80.  The load's dummy read falls in the page before.
qaddr5: lda #(ICR - $80 + $100)
        jsr qe
        lda cia+1
        sec
        sbc #1
        jmp qe

; Runs the sequence and keeps its reads.
qrun:   jsr qgen
        jsr gate_s              ; about 155 cycles from the gate's read to the last read
        ldy #0
        ldx #0
        jsr qcode
        sta qv
        stx qv+1
        sty qv+2
        lda qwreg
        bne @two
        lda qs
        cmp #5
        bne @r
@two:   lda #0                  ; Y holds no read
        sta qv+2
@r:     rts

        .segment "RCODE"
; Digests the reads, ANDed with qmask, in A.  Bits 0 and 1: the first that held a bit, or 3.  Bits 2 and 3: how many
; did, less one.  Bit 4: the first wasn't qexp.  Bit 5: their sum wasn't.
qdig:   lda #3
        sta qf
        lda #0
        sta qc
        sta qo
        sta qw
        ldx #0
@l:     lda qv,x
        and qmask
        beq @z
        tay
        ora qo
        sta qo
        inc qc
        lda qf
        cmp #3
        bne @z
        stx qf
        tya
        cmp qexp
        beq @z
        lda #$10
        sta qw
@z:     inx
        cpx #3
        bne @l
        lda qc
        beq @n
        sec
        sbc #1
        asl a
        asl a
@n:     ora qf
        ora qw
        sta qt
        lda qo
        cmp qexp
        beq @r
        lda qt
        ora #$20
        rts
@r:     lda qt
        rts

; Reports the digest in A.  With qsplit set, only the first read's index is reported, not graded, and the rest is
; summed.
qrep:   ldx qsplit
        bne @s
        jmp report
@s:     pha
        and #$FC
        ora qa
        sta qa
        pla
        and #3
        ldx #1
        stx tinfo
        jsr report
        lda #0
        sta tinfo
        rts

; Reports each spacing's sum.
qflush: ldx #0
@l:     stx qt
        lda qaggt,x
        jsr report
        ldx qt
        inx
        cpx qsn
        bne @l
        lda #0
        sta qsplit
        rts

; Calls qhook for each spacing at qtp and each phase, qs of them unless qkn says otherwise.
qsweep: lda #0
        sta qsi
@s:     ldy qsi
        lda (qtp),y
        sta qs
        lsr a
        sta qh
        lda #0
        sta qk
@k:     jsr qcall
        inc qk
        lda qkn
        bne @c
        lda qs
@c:     cmp qk
        bne @k
        lda qsplit
        beq @n
        ldx qsi
        lda qa
        sta qaggt,x
        lda #0
        sta qa
@n:     inc qsi
        lda qsi
        cmp qsn
        bne @s
        rts

qcall:  jmp (qhook)

; Sweeps n spacings of a table, with kn phases each, or as many as the spacing if kn is 0.
        .macro SWEEP table, n, kn, hook
        jsr qsw
        .word table, hook
        .byte n, kn
        .endmacro

qsw:    pla
        sta qwp
        pla
        sta qwp+1
        ldy #6
@l:     lda (qwp),y
        sta qtp - 1,y
        dey
        bne @l
        lda qwp                 ; returns after the six bytes
        clc
        adc #6
        tax
        lda qwp+1
        adc #0
        pha
        txa
        pha
        jmp qsweep

        .segment "HIGH"

; The first write := A to the pointer at X, and the last so far.
qorg1:  sta qorg+1
        stx qorg+2
        lda #$91
        sta qorg
        lda #0
        sta qorg+3
        sta qorg+4
        rts

; The second.
qorg2:  sta qorg+5
        stx qorg+6
        lda #$91
        sta qorg+4
        lda #0
        sta qorg+7
        sta qorg+8
        rts

; The third.
qorg3:  sta qorg+9
        stx qorg+10
        lda #$91
        sta qorg+8
        rts

q_all:  lda #0
        sta tocia
        lda cia+1
        eor #1                  ; $DC and $DD differ in bit 0
        sta tocia+1
        lda #0
        sta qsplit
        sta qa
        jsr q1
        jsr q2
        jsr q3
        jsr q4
        jsr q5
        jsr q6
        jsr q7
        jsr q8
        jsr ccstop
        jmp ic_idle

; Q1 and Q2: a timer's underflow, one-shot.  The latch moves it across the reads, and at half a spacing the flag is due
; at the first.  A read clears the flag (datasheet, "Interrupt Control").
q1:     lda #0
        beq q_tm
q2:     lda #1
q_tm:   pha
        clc
        adc #ID_Q
        sta tid
        lda #0
        sta tcase
        pla
        tax
        jsr ic_timer
        jsr ic_idle
        SB $09
        lda tsb
        ldx #tpcr
        jsr qorg1
        lda #0
        sta qmk
        SWEEP qsp, QSN, 0, h_qt
        lda chip                ; with the mask bit set, on CIA1 only: /NMI can't be masked
        beq @m
        lda #23
        jsr skipn
        jmp ic_idle
@m:     lda #1
        sta qmk
        SWEEP qsm, 3, 0, h_qt
        lda #0
        sta qmk
        jmp ic_idle

; tlat := the latch whose flag is due at the first read when the phase is half a spacing.
qlat:   lda qk
        clc
        adc #(D0 - 4)
        sec
        sbc qh
        sta tlat
        lda #0
        sta tlat+1
        rts

h_qt:   jsr qlat
        jsr tload
        lda icm
        ldx qmk
        beq @u
        ora #$80
        ldy #0
        sta (tpicr),y
@u:     sta qexp
        lda #D0
        sta qd0
        lda #$FF
        sta qmask
        jsr qrun
        jsr qdig
        jmp qrep

; qd0 := D_SP, moved by the phase.
qdsp:   lda #D_SP
        clc
        adc qk
        sec
        sbc qh
        sta qd0
        rts

; Makes the chip on page A the sender, with latch 3.  A := what restarts its Timer A as a serial output, which is also
; the byte.
q_snd:  sta qp+1
        sta qp+3
        sta qp+5
        lda #CRA
        sta qp
        lda #SDR
        sta qp+2
        lda #TALO
        sta qp+4
        ldy #0
        lda #3
        sta (qp+4),y
        lda #TAHI
        sta qp+4
        lda #0
        sta (qp+4),y
        lda #$51
        ora tod50
        rts

; Q3 and Q4: a serial byte's end, 69 cycles after the byte is written (measured on 6526s).  Which read first holds the
; flag isn't settled, so it isn't graded.
q3:     lda #(ID_Q + 2)
        sta tid
        lda #0
        sta tcase
        lda cia+1
        sta qpg
        lda #$08                ; the sender's Timer A sets its own flag at every underflow
        sta qmx
        jmp q_ser

q4:     lda #(ID_Q + 3)
        sta tid
        lda #0
        sta tcase
        lda plugs
        and #1
        bne @p
        lda #119                ; 108 not graded and 11 graded
        jmp skipn
@p:     lda tocia+1
        sta qpg
        lda #$FF
        sta qmx
q_ser:  lda #1
        sta qsplit
        lda #0
        sta qa
        SWEEP qsp, QSN, 0, h_qs
        jsr ccstop              ; left running, it would clock the tests that follow
        jmp qflush

h_qs:   jsr ccstop
        lda qpg
        jsr q_snd
        ldx #qp
        jsr qorg1
        ldx #(qp + 2)
        jsr qorg2               ; the same value is the byte
        jsr qdsp
        lda #$08
        sta qexp
        lda qmx
        sta qmask
        jsr qrun
        ldx #60                 ; the byte is long over
        jsr delay
        jsr qdig
        jmp qrep

; Q5: the alarm.  The ICR is polled with the tenths until either changes, then read twice more.  The tick has no fixed
; place among the reads, so only the flag's coming in exactly one of them is graded.
Q5N     = 6

q5:     lda #(ID_Q + 4)
        sta tid
        lda #0
        sta tcase
        lda mains
        bne @go
        lda #(Q5N + 1)
        jmp skipn
@go:    lda #0
        sta qa
        sta qsplit
        lda #TOD10
        sta qp
        lda cia+1
        sta qp+1
        lda #0
        jsr tsetup
        lda #Q5N
        sta qm
@t:     jsr q5_set
        lda #40
        sta qhi
        lda #0
        sta qlo
        ldy #0
@lp:    lda (tpicr),y
        tax
        lda (qp),y
        cmp qpg
        bne @out
        txa
        bne @out
        dec qlo
        bne @lp
        dec qhi
        bne @lp
        ldx #0                  ; the clock never ticked
        lda qpg
@out:   stx qv
        sta qlo
        lda (tpicr),y
        sta qv+1
        lda (tpicr),y
        sta qv+2
        lda #$FF
        sta qmask
        lda #$04
        sta qexp
        jsr qdig
        pha
        and #$FC
        ora qa
        sta qa
        pla
        and #3
        sta qn
        lda qlo
        cmp qpg
        beq @same
        lda qn                  ; the tenths had changed too: bit 2
        ora #$04
        sta qn
@same:  lda qn
        ldx #1
        stx tinfo
        jsr report
        lda #0
        sta tinfo
        dec qm
        bne @t
        lda qa
        jsr report
        jmp ic_idle

; Sets the alarm to the next tenth, with the clock left running.  Tenths of 9 are waited out, because the next tick
; would carry.
q5_set: jsr ic_idle
@w:     ldy #TODHR              ; latches the clock until the tenths are read
        lda (cia),y
        sta qorg
        ldy #TODMIN
        lda (cia),y
        sta qorg+1
        ldy #TODSEC
        lda (cia),y
        sta qorg+2
        ldy #TOD10
        lda (cia),y
        cmp #9
        beq @w
        sta qpg
        clc
        adc #1
        sta qorg+3
        ldy #CRB
        lda #$80                ; the alarm, not the clock
        sta (cia),y
        ldy #TODHR
        lda qorg
        sta (cia),y
        ldy #TODMIN
        lda qorg+1
        sta (cia),y
        ldy #TODSEC
        lda qorg+2
        sta (cia),y
        ldy #TOD10
        lda qorg+3
        sta (cia),y
        ldy #CRB
        lda #0
        sta (cia),y
        jsr icrr
        ldy #TOD10              ; a tick since then may have passed the alarm: set it again
        lda (cia),y
        cmp qpg
        bne q5_set
        rts

; Q6: a read of CIA2's PB pulses /PC2, which the user-port plug joins to /FLAG2 (datasheet, "I/O Ports").
q6:     lda #(ID_Q + 5)
        sta tid
        lda #0
        sta tcase
        lda chip
        beq @skip
        lda plugs
        and #1
        bne @go
@skip:  lda #20
        jmp skipn
@go:    lda #PRB
        sta qp
        lda cia+1
        sta qp+1
        lda #$B1                ; lda (pointer),y
        sta qorg
        lda #0
        sta qorg+1
        lda #qp
        sta qorg+2
        lda #0
        sta qorg+3
        sta qorg+4
        SWEEP qs6, 5, 4, h_q6
        rts

h_q6:   jsr icrr
        ldx qk
        lda qs
        ldy #4
        cmp #5
        bne @a
        ldy #7
@a:     tya
        clc
        adc q6pad,x
        sta qd0
        lda #$10
        sta qexp
        lda #$FF
        sta qmask
        jsr qrun
        jsr qdig
        jmp qrep

; Q7: two flags 0, 2, 3 and 5 cycles apart, from Timer A and Timer B, each digested on its own bit.  Then Timer A's
; against a serial byte's end.
q7:     lda #(ID_Q + 6)
        sta tid
        lda #0
        sta tcase
        lda #0
        jsr tsetup
        lda #TBLO
        ldx #tpblo
        jsr ptrset
        lda #TBHI
        ldx #tpbhi
        jsr ptrset
        lda #0
        sta qdl
@d:     SWEEP qs7, 2, 0, h_q7a
        inc qdl
        lda qdl
        cmp #4
        bne @d
        lda plugs
        and #1
        bne @b
        lda #40
        jmp skipn
@b:     lda #0
        sta qdl
@e:     SWEEP qs4, 1, 0, h_q7b
        inc qdl
        lda qdl
        cmp #5
        bne @e
        jmp ccstop

h_q7a:  jsr ic_idle
        ldx qdl
        lda q7d,x
        sta qn
        jsr qlat                ; Timer B starts 8 cycles later
        lda tlat
        sec
        sbc #8
        clc
        adc qn
        ldy #0
        sta (tpblo),y
        lda #0
        sta (tpbhi),y
        jsr tload
        lda #$09
        ora tod50
        ldx #tpcr
        jsr qorg1
        lda #$09
        ldx #tpocr
        jsr qorg2
        lda #(D0 - 8)           ; counted from the second write
        sta qd0
        lda #$FD
        sta qmask
        lda #$01
        sta qexp
        jsr qrun
        jsr qdig
        jsr report
        lda #$02
        sta qmask
        sta qexp
        jsr qdig
        jmp report

h_q7b:  jsr ccstop
        lda tocia+1
        jsr q_snd
        sta qpg
        ldx qdl
        lda q7l,x
        sta tlat
        lda #0
        sta tlat+1
        jsr tload
        lda #$09
        ora tod50
        ldx #tpcr
        jsr qorg1
        lda qpg
        ldx #qp
        jsr qorg2
        ldx #(qp + 2)
        jsr qorg3
        jsr qdsp
        lda #$F7
        sta qmask
        lda #$01
        sta qexp
        jsr qrun
        ldx #60
        jsr delay
        jsr qdig
        jsr report
        lda #$08
        sta qmask
        sta qexp
        jsr qdig
        jmp report

; Q8: a write of Timer A's control register, and then of its latch, between the reads, of the value it holds.  Then
; Timer B counting the CNT edges of the other chip's byte.
q8:     lda #(ID_Q + 7)
        sta tid
        lda #0
        sta tcase
        lda #0
        jsr tsetup
        jsr ic_idle
        SB $09
        lda tsb
        ldx #tpcr
        jsr qorg1
        lda #CRA
        sta qwreg
        SWEEP qs8, 3, 0, h_q8a
        lda #TALO
        sta qwreg
        SWEEP qs8, 3, 0, h_q8l
        lda #0
        sta qwreg
        lda plugs
        and #1
        bne @b
        lda #24
        jmp skipn
@b:     SWEEP qs4, 1, 24, h_q8b
        rts

h_q8a:  jsr q8_start
        lda tsb
        sta qwval
        jmp q8_go

h_q8l:  jsr q8_start
        lda tlat
        sta qwval
q8_go:  lda #D0
        sta qd0
        lda #$FF
        sta qmask
        lda #$01
        sta qexp
        jsr qrun
        jsr qdig
        jmp report

q8_start:
        jsr qlat
        jmp tload

h_q8b:  jsr ccstop
        lda tocia+1
        jsr q_snd
        sta qpg
        lda #1                  ; underflows on the second edge
        ldy #TBLO
        sta (cia),y
        lda #0
        ldy #TBHI
        sta (cia),y
        lda #$29                ; one-shot, counting CNT
        ldx #tpocr
        jsr qorg1
        lda qpg
        ldx #qp
        jsr qorg2
        ldx #(qp + 2)
        jsr qorg3
        lda qk
        clc
        adc #14
        sta qd0
        lda #$02
        sta qexp
        lda #$FF
        sta qmask
        jsr qrun
        ldx #60
        jsr delay
        jsr qdig
        jmp report

        .segment "RODATA"
qsp:    .byte 4, 5, 6, 7, 8, 9, 10, 11, 12, 17, 19
qsm:    .byte 4, 7, 12                                  ; with the mask bit set
qs6:    .byte 4, 5, 8, 12, 19
q6pad:  .byte 0, 2, 3, 4                                ; can't be 1
qs7:    .byte 4, 8
qs4:    .byte 4
qs8:    .byte 8, 10, 12
q7d:    .byte 0, 2, 3, 5                                ; the cycles between two flags
q7l:    .byte 78, 80, 81, 82, 84                        ; Timer A's latch
