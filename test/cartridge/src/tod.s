; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The TOD clock and its alarm.  A test is paced by the clock's own ticks, seen as a change of the tenths: reading them
; alone never latches the clock (datasheet, "Time of Day Clock").  Every reading falls half a tick after an edge, and
; every wait is bounded, so a clock that never ticks can't hang the program.

        .include "hw.inc"

        .export td_all, al_all

VIC_D012   = $D012
FRAME_LINE = $80

        .bss
tl:     .res 2          ; the delay loops in a tick
td:     .res 2          ; a delay's loops still to run
tfr:    .res 1
tlast:  .res 1
tk:     .res 1
tn:     .res 2
tset:   .res 4          ; hours, minutes, seconds, tenths
tidx:   .res 1          ; the tick the flag was first seen at
tline:  .res 1

        .segment "TJUMP"
; In the order of the B2_ offsets.
        jmp td_all
        jmp al_all
        jmp tparkb
        jmp sp_a
        jmp sp_b
        jmp po_a
        jmp po_b
        jmp pdetect

        .segment "TDATA"

times:
T_1     = * - times
        .byte $01, $00, $00, $00
T_TD2   = * - times
        .byte $01, $02, $03, $03
T_TD3   = * - times
        .byte $02, $10, $20, $00
T_TD3H  = * - times     ; its tenths aren't written
        .byte $03, $11, $21, $00
T_CAR   = * - times     ; the carries, the wraps and the digits outside BCD
        .byte $01, $00, $59, $08,  $01, $59, $59, $08
        .byte $11, $59, $59, $08,  $92, $59, $59, $08
        .byte $01, $00, $00, $0E,  $01, $00, $79, $08,  $19, $59, $59, $08
T_AL1   = * - times
        .byte $01, $00, $00, $04
T_AL2   = * - times
        .byte $01, $00, $00, $05
T_AL2S  = * - times
        .byte $02, $00, $00, $02
T_AL2E  = * - times
        .byte $02, $00, $00, $03
T_AL3   = * - times
        .byte $01, $00, $01, $00
T_AL3S  = * - times
        .byte $01, $00, $00, $08
T_PARK  = * - times
        .byte $13, $00, $00, $0F

        .segment "TCODE"

; CRB := A, whose bit 7 sends a TOD write to the clock (0) or the alarm (1).
crb80:  lda #$80
        .byte $2C               ; BIT abs: skips the next instruction
crb0:   lda #0
        ldy #CRB
        sta (cia),y
        rts

; TODIN as the mains needs, or the other way if bit 7 of A is set.
craw:   eor tod50
        ldy #CRA
        sta (cia),y
        rts

tsetx:  ldy #0
:       lda times,x
        sta tset,y
        inx
        iny
        cpy #4
        bne :-
        rts

; Writes the hours first, which halts the clock, and the tenths last, which starts it.  twrite3 leaves it halted.
twx:    jsr tsetx
twrite: jsr twrite3
        ldy #TOD10
        lda tset+3
        sta (cia),y
        rts
twrite3:
        ldy #TODHR
        lda tset
        sta (cia),y
        ldy #TODMIN
        lda tset+1
        sta (cia),y
        ldy #TODSEC
        lda tset+2
        sta (cia),y
        rts

; Starts the clock at times + X and waits for the first tick.
tgo:    jsr tsetx
        jsr crb0
        jsr twrite
        ; fall through
        ; Waits for the next tick.  Sets the carry if none comes.
tedge0: ldy #TOD10
        lda (cia),y
        sta tlast
tedge:  jsr tn0
@l:     ldy #TOD10
        lda (cia),y
        cmp tlast
        bne @t
        jsr tnext
        bne @l
        sec
        rts
@t:     sta tlast
        clc
        rts

; tnext sets Z after 8,192 turns of about 40 cycles, a third of a second: a tick is 120 ms at most.
tn0:    lda #0
        sta tn
        sta tn+1
        rts
tnext:  inc tn
        bne :+
        inc tn+1
:       lda tn+1
        cmp #$20
        rts

tticks: stx tk
:       jsr tedge
        dec tk
        bne :-
        rts

; Waits for half a tick.
thalf:  lda tl+1
        lsr a
        sta td+1
        lda tl
        ror a
        sta td
        jmp tdelay

; Waits for X ticks and a half without a read of the clock.
tbyfr:  lda tl+1
        lsr a
        sta td+1
        lda tl
        ror a
        sta td
:       clc
        lda td
        adc tl
        sta td
        lda td+1
        adc tl+1
        sta td+1
        dex
        bne :-
        jmp tdelay

; Puts a reading in tbuf.
tput:   ldx tbi
        sta tbuf,x
        inc tbi
        rts

trepy:  lda (cia),y
        jmp tput
trep4:  ldy #TODHR
        jsr trepy
        ldy #TODMIN
        jsr trepy
        ldy #TODSEC
        jsr trepy
        ldy #TOD10
        bne trepy
ticr:   ldy #ICR
        bne trepy

tclr:   ldy #ICR
        lda (cia),y
        rts

; Sets the alarm to times + X.
talarm: jsr crb80
        jsr twx
        jmp crb0

; Starts the clock at times + X and reads it all a tick and a half after the first tick.
tcar:  jsr tgo
        jsr tedge
        jsr thalf
        jmp trep4

; Stops the timers, clears every mask bit and flag, and parks the alarm at a time the clock can't reach.
tquiet: lda #0
        jsr craw
        jsr crb0
        ldy #ICR
        lda #$7F
        sta (cia),y
        ldx #T_PARK
        jsr talarm
        jmp tclr

; Parks both chips' alarms.  The clocks run on.
tparkb: lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        ldx #T_PARK
        jsr talarm
        lda #>CIA2
        sta cia+1
        ldx #T_PARK
        jmp talarm

; Sets this clock from the other chip's, with AM and PM swapped.  Hour 12 is copied as it is, because the write itself
; turns it over (measured on 6526s).
tend:   jsr tquiet
        lda cia
        sta ptr
        lda cia+1
        eor #(>CIA1 ^ >CIA2)
        sta ptr+1
        ldy #TOD10              ; at the other clock's next tick
        lda (ptr),y
        sta tlast
        jsr tn0
:       ldy #TOD10
        lda (ptr),y
        cmp tlast
        bne :+
        jsr tnext
        bne :-
:       ldy #TODHR              ; latched until the tenths
        lda (ptr),y
        tax
        and #$7F
        cmp #$12
        beq :+
        txa
        eor #$80
        tax
:       stx tset
        ldy #TODMIN
        lda (ptr),y
        sta tset+1
        ldy #TODSEC
        lda (ptr),y
        sta tset+2
        ldy #TOD10
        lda (ptr),y
        sta tset+3
        jmp twrite

        .segment "TCODE2"

; tl := the loops from this tick edge to the next, or $1000 if none comes.
tcal:   lda #0
        sta tl
        sta tl+1
@l:     inc tl
        bne :+
        inc tl+1
        beq @none
:       ldy #TOD10
        lda (cia),y
        cmp tlast
        beq @l
        sta tlast
        rts
@none:  lda #$10
        sta tl+1
        rts

; Waits td loops as long as tcal's, 23 cycles each.  CRA is read where tcal reads the tenths.
tdelay: lda td
        bne :+
        lda td+1
        beq @r
        dec td+1
:       dec td
        ldy #CRA
        lda (cia),y
        jmp tdelay
@r:     rts

; tfr := the frames the next 10 ticks take, or $FF if the clock stops.  Tenths and raster are polled together, so no
; frame is missed.
tcount: lda #0
        sta tfr
        lda #10
        sta tk
        jsr tn0
@l:     lda VIC_D012
        cmp #FRAME_LINE
        bne @nf
        cmp tline
        beq @nf
        inc tfr
@nf:    sta tline
        ldy #TOD10
        lda (cia),y
        cmp tlast
        beq @nt
        sta tlast
        jsr tn0
        dec tk
        beq tcountr
@nt:    jsr tnext
        bne @l
        lda #$FF
        sta tfr
tcountr: rts

        .segment "TCODE"

td_all: lda #0
        sta tbi
        jsr tquiet
        ldx #T_1
        jsr tgo
        jsr tcal

        ; TD2: the hours latch the clock until the tenths are read.
        ldx #T_TD2
        jsr tgo                         ; 01:02:03.4
        ldy #TODHR
        jsr trepy                       ; latched
        ldx #3
        jsr tbyfr
        ldy #TODMIN
        jsr trepy
        ldy #TODSEC
        jsr trepy
        ldy #TOD10
        jsr trepy                       ; released
        jsr tedge0
        jsr tedge
        jsr thalf
        ldy #TOD10
        jsr trepy
        ldy #TODHR
        jsr trepy
        ldy #TOD10
        lda (cia),y

        ; TD3: writing the hours halts the clock until the tenths are written.
        ldx #T_TD3
        jsr tgo                         ; 02:10:20.1
        ldx #T_TD3H
        jsr tsetx
        jsr twrite3                     ; halted
        ldy #TOD10                      ; the hours store also read the register, which latched the clock
        lda (cia),y
        ldx #3
        jsr tbyfr
        jsr trep4
        ldy #TOD10
        lda #$05
        sta (cia),y
        jsr tedge0
        ldx #2
        jsr tticks
        jsr thalf
        jsr trep4

        ; TD4: the carries into the minutes and hours.  TD5: 11:59:59.9 AM and 12:59:59.9 PM.  TD7: tenths $0F, seconds
        ; $79 and hours $19.
        ldx #T_CAR
        jsr tcar
        ldx #T_CAR + 4
        jsr tcar
        ldx #T_CAR + 8
        jsr tcar
        ldx #T_CAR + 12
        jsr tcar
        ldx #T_CAR + 16
        jsr tcar
        ldx #T_CAR + 20
        jsr tcar
        ldx #T_CAR + 24
        jsr tcar

        ; TD1: the frames in 10 ticks.  TD6: the same with TODIN the other way.
        lda #0
        jsr @rate
        lda #$80
        jsr @rate
        jmp tend
@rate:  jsr craw
        ldx #T_1
        jsr tgo
        jsr tcount
        lda tfr
        jmp tput

al_all: lda #0
        sta tbi
        jsr tquiet

        ; AL1: the alarm 3 ticks ahead of the clock.  An alarm write that reached the clock would show in the hours and
        ; tenths.
        ldx #T_1
        jsr tgo                         ; 01:00:00.1
        ldx #T_AL1
        jsr talarm                      ; 01:00:00.4
        ldy #TODHR
        lda (cia),y
        sta tset
        ldy #TOD10
        lda (cia),y
        sta tset+3
        jsr tclr
        lda #0
        sta tidx
@al1:   inc tidx
        jsr thalf
        jsr tclr
        and #$04
        bne @al1f
        jsr tedge
        lda tidx
        cmp #8
        bne @al1
        lda #$FF
        sta tidx
@al1f:  lda tidx
        jsr tput
        jsr ticr
        ldx #3
        jsr tticks
        jsr thalf
        jsr ticr                        ; no second flag
        lda tset
        jsr tput
        lda tset+3
        jsr tput

        ; AL2: the time written equal to the alarm, then the alarm written equal to a halted clock.
        ldx #T_AL2
        jsr talarm                      ; 01:00:00.5
        jsr tclr
        ldx #T_AL2
        jsr twx
        jsr ticr
        jsr tedge0
        jsr thalf
        jsr ticr
        ldx #T_AL2S
        jsr tgo                         ; 02:00:00.3
        ldy #TODHR
        lda #$02
        sta (cia),y                     ; halted
        jsr tclr
        ldx #T_AL2E
        jsr talarm
        jsr ticr
        ldy #TOD10
        lda #$03
        sta (cia),y
        jsr tedge0
        jsr thalf
        jsr ticr

        ; AL3: the alarm at 01:00:01.0, over a carry into the seconds.
        ldx #T_AL3
        jsr talarm
        ldx #T_AL3S
        jsr tgo                         ; 01:00:00.9
        jsr tclr
        jsr thalf
        jsr ticr
        jsr tedge
        jsr thalf
        jsr ticr
        jmp tend
