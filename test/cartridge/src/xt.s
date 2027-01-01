; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; XT1 to XT6.  Each case is tried many times and its reading is how many tries went wrong, so 0 is right.

        .include "hw.inc"

        .import plugs

; A register of the chip in `cia` for an instruction with no (zp),y form.  X is `xo`: 0 for U1, and $F0 for U2, which
; carries into its page.  The mirror keeps the carry's extra read on the same register.
XR = CIA1 + $10

        .segment "TJUMP"
; After tod.s's entries.
        jmp xt_pair
        jmp xt_alarm
        jmp xt_flag
        jmp xt_read
        jmp xt_move
        jmp xt_amask

        .zeropage
xo:     .res 1
xn:     .res 1          ; the tries left, 0 for 256
xm:     .res 1          ; those that went wrong, 255 at most
xrd:    .res 1          ; XT4: the register read,
xwr:    .res 1          ; ... the one written just before, negative for none,
xwv:    .res 1
xtry:   .res 1          ; ... and where the kind's list for each try starts

        .segment "TCODE"

        .macro WRI reg, val
        lda #val
        ldy #reg
        sta (cia),y
        .endmacro
        .macro WRA val
        lda #val
        ora tod50
        ldy #CRA
        sta (cia),y
        .endmacro

; XT1: a control register written twice in two cycles, as INC and DEC do.
xt_pair:
        jsr xbase
        WRI ICR, $7F
        jsr xoff

        ; INC starts a one-shot timer, which must run out
        WRI TALO, 32
        WRI TAHI, 0
        WRI TBLO, 32
        WRI TBHI, 0
        jsr xbegin
@a:     WRA $08
        ldy #ICR
        lda (cia),y
        ldx xo
        inc XR + CRA,x
        jsr xwait
        ldy #ICR
        lda (cia),y
        and #$01
        jsr xgood
        bne @a
        jsr xput
        jsr xbegin
@b:     WRI CRB, $08
        ldy #ICR
        lda (cia),y
        ldx xo
        inc XR + CRB,x
        jsr xwait
        ldy #ICR
        lda (cia),y
        and #$02
        jsr xgood
        bne @b
        jsr xput

        ; DEC stops Timer B while it counts Timer A, which runs out every 8 cycles: always, then only while CNT is
        ; high
        jsr xoff
        WRI TALO, 7
        WRI TAHI, 0
        WRI TBLO, 48
        WRI TBHI, 0
        WRA $11
        lda #$41
        jsr xstop
        lda #$61
        jsr xstop

        ; INC starts a one-shot Timer A on CNT, which doesn't move, so neither timer counts
        jsr xoff
        WRI TBLO, 47
        WRI TBHI, 0
        jsr xbegin
@c:     WRA $28
        WRI CRB, $51
        ldy #ICR
        lda (cia),y
        ldx xo
        inc XR + CRA,x
        jsr xwait
        ldy #ICR
        lda (cia),y
        and #$03
        bne @cb
        ldy #CRA
        lda (cia),y
        and #$7F
        cmp #$29
        bne @cb
        ldy #TBLO
        lda (cia),y
        cmp #47
        bne @cb
        lda #1
        .byte $2C               ; BIT abs: skips the next instruction
@cb:    lda #0
        jsr xgood
        bne @c
        jsr xput
        jsr xoff
        ldy #ICR
        lda (cia),y
        rts

xbase:  lda #$F0
        ldx chip
        bne :+
        lda #0
:       sta xo
        lda #0
        sta tbi
        rts

; DEC stops Timer B from the control value in A: it must read back stopped and hold its count.
xstop:  sta pat
        jsr xbegin
@l:     lda pat
        ora #$10
        ldy #CRB
        sta (cia),y
        lda xn                  ; the DEC's place among Timer A's 8 cycles
        lsr a
        bcs :+
:       lsr a
        bcs :+
        nop
:       lsr a
        bcs :+
        nop
        nop
:       ldx xo
        dec XR + CRB,x
        jsr xwait
        ldy #CRB
        lda (cia),y
        clc
        adc #1
        cmp pat
        bne @bad
        ldy #TBLO
        lda (cia),y
        sta rtmp
        jsr xwait
        ldy #TBLO
        lda (cia),y
        cmp rtmp
        bne @bad
        lda #1
        .byte $2C
@bad:   lda #0
        jsr xgood
        bne @l
        jmp xput

; Stops both timers.
xoff:   WRA 0
        WRI CRB, 0
        rts

xwait:  ldx #10                 ; 49 cycles, and the call
:       dex
        bne :-
        rts

xbegin: lda #0
        sta xn
        sta xm
        rts

; One try's result, A not 0 if it was right.  Z is set after the last.
xgood:  tax
        bne :+
        inc xm
        bne :+
        dec xm
:       dec xn
        rts

xput:   lda xm
        ldx tbi
        sta tbuf,x
        inc tbi
        rts

; XT2: a write of the hours makes the clock equal to the alarm.  The flag, and on U2 the NMI, must come before a
; program could write the tenths, 36 cycles later.  Case 1 has an edge on /FLAG first, whose interrupt is off: it
; mustn't hold the alarm's back.
XT2_N = 32
xt_alarm:
        lda #0
        sta tbi
@case:  jsr xbegin
        lda #XT2_N
        sta xn
        lda #$C0                ; an NMI is only counted
        sta iharm
@l:     WRI ICR, $7F
        WRI CRB, 0
        lda #1
        jsr xclock              ; the clock
        WRI TODHR, 1            ; halted
        WRI CRB, $80
        lda #0
        jsr xclock              ; the alarm
        WRI CRB, 0
        ldy #ICR
        lda (cia),y
        lda #0
        sta ihcnt
        lda chip
        beq :+
        WRI ICR, $84            ; before the edge: this store reads the register first
        lda tbi
        beq :+
        ldy #PRB
        lda (cia),y             ; /PC2, which the plug joins to /FLAG2
:       ldx xn                  ; the write's place moves from try to try
:       dex
        bne :-
        lda #0
        ldy #TODHR
        sta (cia),y             ; equal
        ldx chip
        bne @u2
        ldx #3
:       dex
        bne :-
        ldy #ICR
        lda (cia),y             ; 28 cycles after the write
        and #$04
        jmp @got
@u2:    ldx #4
:       dex
        bne :-
        lda ihcnt               ; about as long after it
@got:
        jsr xgood
        bne @l
        lda #0
        sta iharm
        WRI ICR, $7F
        ldy #ICR
        lda (cia),y
        jsr xput
        lda chip
        beq :+
        lda plugs
        and #PLUG_USER
        beq :+
        lda tbi
        cmp #2
        beq :+
        jmp @case
:       rts

; XT6: the mask bit set 8 cycles after the clock became equal to the alarm, and the ICR read 4 cycles later, has the
; flag and the interrupt (measured on both kinds of 6526).
xt_amask:
        lda #0
        sta tbi
        jsr xbegin
        lda #XT2_N
        sta xn
        lda #$C0                ; an NMI is only counted
        sta iharm
@l:     WRI ICR, $7F
        WRI CRB, $80
        lda #1
        jsr xclock              ; the alarm at 1:00:00.5
        WRI TOD10, 5
        WRI CRB, 0
        lda #1
        jsr xclock              ; the clock halted at 1:00:00.3
        WRI TOD10, 3
        WRI TODHR, 1
        ldy #ICR
        lda (cia),y
        lda #5
        ldx #$84
        ldy chip
        bne @u2
        sta CIA1 + TOD10
        nop
        nop
        stx CIA1 + ICR
        lda CIA1 + ICR
        jmp @got
@u2:    sta CIA2 + TOD10
        nop
        nop
        stx CIA2 + ICR
        lda CIA2 + ICR
@got:   cmp #$84
        beq :+
        lda #0
:       jsr xgood
        bne @l
        lda #0
        sta iharm
        WRI ICR, $7F
        ldy #ICR
        lda (cia),y
        jmp xput

; XT3: a serial byte's interrupt after an edge on /FLAG, whose own is off.  The read must show both flags and the
; interrupt, and the NMI must have come.
xt_flag:
        lda #0
        sta tbi
        jsr xoff
        WRI ICR, $7F
        WRI TALO, 4
        WRI TAHI, 0
        jsr xbegin
        lda #XT2_N
        sta xn
        lda #$C0                ; an NMI is only counted
        sta iharm
@l:     ldy #ICR
        lda (cia),y
        lda #0
        sta ihcnt
        WRI ICR, $88            ; before the edge: this store reads the register first
        ldy #PRB
        lda (cia),y             ; /PC2, which the plug joins to /FLAG2
        WRA $51
        WRI SDR, $55
        ldy #5                  ; the byte takes about 90 cycles
:       jsr xwait
        dey
        bne :-
        ldy #ICR
        lda (cia),y
        and #$98
        eor #$98
        bne @no
        lda ihcnt
        jmp @got
@no:    lda #0
@got:   jsr xgood
        bne @l
        lda #0
        sta iharm
        WRI ICR, $7F
        jsr xoff
        lda CIA1 + ICR          ; the other chip saw the byte too
        jmp xput

; The time or the alarm := A hours exactly.
xclock: ldy #TODHR
        sta (cia),y
        lda #0
        dey
        sta (cia),y
        dey
        sta (cia),y
        dey
        sta (cia),y
        rts

; XT5: Timer A counts pulses on CNT and is then put on the clock, without a load and with one.  Its flags, then its
; pulses on PB6, must come at the latch's rate.  The reading is how far their number is out, 0 within XM_BAND.
XM_LOOPS = 128
XM_BAND  = 2
XM_LATCH = 30
XM_LATP  = 12
xt_move:
        jsr xbase
        jsr xsender
        WRI ICR, $7F
@case:  jsr xoff
        lda tbi
        lsr a
        tax
        lda @lat,x
        ldy #TALO
        sta (cia),y
        lda #0
        iny
        sta (cia),y
        lda @reg,x
        sta xrd
        lda @bit,x
        sta pat
:       lda $D012               ; no badline for 60 lines or more
        cmp #251
        bne :-
        lda #$31
        jsr @cra
        jsr xpulse
        ldy #ICR
        lda (cia),y
        lda xrd
        clc
        adc xo
        tax
        ldy #0
        sty xm
        lda #$01
        jsr @cra
        ldy #XM_LOOPS
@l:     lda XR,x                ; 22 cycles, and 23 on U2
        and pat
        cmp #1
        lda xm
        adc #0
        sta xm
        dey
        bne @l
        .assert >@l = >*, error, "XT5's loop crosses a page"
        lda tbi
        and #2
        ora chip
        tax
        lda xm
        sec
        sbc @want,x
        bcs :+
        eor #$FF
        adc #1
:       cmp #XM_BAND + 1
        bcs :+
        lda #0
:       ldx tbi
        sta tbuf,x
        inc tbi
        lda tbi
        cmp #4
        bne @case
        jmp xdone
; CRA := A, with PB6's pulses in cases 2 and 3, and a load in cases 1 and 3.
@cra:   sta rtmp
        lda tbi
        and #2
        ora rtmp
        sta rtmp
        lda tbi
        and #1
        beq :+
        lda #$10
:       ora rtmp
        ora tod50
        ldy #CRA
        sta (cia),y
        rts
@lat:   .byte XM_LATCH, XM_LATP
@reg:   .byte ICR, PRB
@bit:   .byte $01, $40
; The loops' length over the timer's period, by case and chip.
@want:  .byte (XM_LOOPS * 22 + 15) / 31, (XM_LOOPS * 23 + 15) / 31, (XM_LOOPS + 6) / 13, (XM_LOOPS + 6) / 13

; XT4: a read that shows bit 6 set where it must be clear: in a count of at most $3F, in a control register, in the
; ICR or as PB6 held low.  The kinds after the first XR_ALONE need pulses on CNT from the other chip.
XR_TRIES = 32
XR_ALONE = 5
XR_KINDS = 14
xt_read:
        jsr xbase
        jsr xsender
        ldy #0
@kind:  sty xtry
        jsr xoff
        WRI ICR, $7F
        WRI DDRB, 0
        ldy xtry
        lda xkinds,y
        sta xrd
        lda xkinds + 1,y
        sta xwr
        ldx xkinds + 2,y
        cmp #CRA
        bne :+
        txa
        ora tod50
        tax
:       stx xwv
        iny
        iny
        iny
        jsr xlist
        sty xtry
        jsr xbegin
        lda #XR_TRIES
        sta xn
@try:   ldy xtry
        jsr xlist
        sty rtmp
        ldy xrd
        lda xwr
        bmi @alone
        clc
        adc xo
        tax
        tya
        clc
        adc xo
        tay
        lda xwv
        sta XR,x                ; the read comes straight after the write
        lda XR,y
        jmp @got
@alone: lda (cia),y
@got:   and #$40
        eor #$40
        jsr xgood
        bne @try
        jsr xput
        lda tbi
        cmp #XR_KINDS
        beq @end
        ldy rtmp
        cmp #XR_ALONE
        bne @kind
        lda plugs
        and #PLUG_USER
        bne @kind
@end:   WRI DDRB, 0
xdone:  jsr xoff
        lda xo                  ; the sender stops
        eor #$F0
        tax
        lda tod50
        sta XR + CRA,x
        lda XR + ICR,x
        ldy #ICR
        lda (cia),y
        rts

; Writes the register and value pairs from xkinds + Y, to an $FF.  XPULSE and XPAUSE take no value.
XPULSE = $10
XPAUSE = $11
xlist:  lda xkinds,y
        iny
        cmp #XPULSE
        bcs @do
        ldx xkinds,y
        iny
        sty rtmp
        tay
        txa
        cpy #CRA
        bne :+
        ora tod50
:       sta (cia),y
        ldy rtmp
        bne xlist               ; always
@do:    beq @pulse
        cmp #XPAUSE
        bne @r
        jsr xwait
        jmp xlist
@pulse: jsr xpulse
        jmp xlist
@r:     rts

; The other chip sends a byte: eight pulses on CNT.
xsender:
        lda xo
        eor #$F0
        tax
        lda #3
        sta XR + TALO,x
        lda #0
        sta XR + TAHI,x
        rts
xpulse: lda xo
        eor #$F0
        tax
        lda #$51
        ora tod50
        sta XR + CRA,x
        lda #$A5
        sta XR + SDR,x
        jsr xwait
        jsr xwait
        jmp xwait

        .segment "TDATA"
; The register read, the write just before it or $FF, 0, the set-up, and what comes first in every try.
        .macro LATCHES a_, b_
        .byte TALO, <a_, TAHI, >a_, TBLO, <b_, TBHI, >b_
        .endmacro
xkinds:
        .byte TALO, $FF, 0              ; Timer A
        LATCHES $3F, $3F
        .byte CRA, $01, $FF, $FF
        .byte TBLO, CRB, $51            ; Timer B, straight after a load
        LATCHES $3F, $3F
        .byte CRA, $01, CRB, $41, $FF, $FF
        .byte CRA, $FF, 0
        LATCHES $3F, $3F
        .byte CRA, $01, $FF, $FF
        .byte TOD10, $FF, 0
        .byte $FF, $FF
        .byte PRB, $FF, 0               ; PB6 from Timer A
        LATCHES $FFFF, $FFFF
        .byte CRA, $13, $FF, $FF
        .byte TALO, $FF, 0              ; Timer A on CNT
        LATCHES $3F, $3F
        .byte CRA, $21, $FF, XPULSE, $FF
        .byte TBLO, $FF, 0              ; Timer B counting a Timer A that was on CNT
        LATCHES 9, $3F
        .byte CRA, $31, CRB, $43, XPULSE, CRA, $01, $FF, $FF
        .byte CRB, CRB, $29             ; both on CNT, and Timer B made one-shot
        LATCHES $3F, $3F
        .byte CRA, $21, CRB, $21, XPULSE, $FF, CRA, $21, $FF
        .byte PRB, $FF, 0               ; PB7 from Timer B on CNT, PB6 held low
        LATCHES $FFFF, $FFFF
        .byte PRB, 0, DDRB, $40, CRB, $33, $FF, XPULSE, $FF
        .byte PRB, $FF, 0               ; PB6 from Timer A on CNT, PB7 from Timer B
        LATCHES $FFFF, $FFFF
        .byte CRA, $33, CRB, $13, $FF, XPULSE, $FF
        .byte PRB, $FF, 0               ; ... and Timer A stopped
        LATCHES $FFFF, $FFFF
        .byte CRA, $33, XPULSE, CRA, $22, $FF, $FF
        .byte PRB, $FF, 0               ; ... and Timer A back on the clock
        LATCHES $FFFF, $FFFF
        .byte CRA, $33, CRB, $13, XPULSE, CRA, $03, $FF, $FF
        .byte ICR, CRA, $21             ; straight after Timer A goes to CNT
        LATCHES $3F, $3F
        .byte CRA, $21, CRB, $21, XPULSE, $FF, CRA, $01, XPAUSE, $FF
        .byte ICR, $FF, 0               ; ... and with a Timer A that was on CNT
        LATCHES 9, $3F
        .byte CRA, $31, CRB, $43, XPULSE, CRA, $01, $FF, $FF
        .assert * - xkinds < 256, error, "XT4's list is too long for its index"
