; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The serial port: the chip at `cia` sends and the one at `ptr`, always an input, receives.  A byte takes 16 Timer A
; underflows (datasheet, "Serial Port").  Every wait is a lower bound, so a badline does no harm.

        .include "hw.inc"

        .bss
sbyte:  .res 1
slat:   .res 1
sun:    .res 1          ; this latch's wait, in units

        .segment "TCODE"

; Waits at least 33 * A cycles.
swait:  ldx #5
:       dex
        bne :-
        sec
        sbc #1
        bne swait
        rts

sother: lda cia
        sta ptr
        lda cia+1
        eor #(>CIA1 ^ >CIA2)
        sta ptr+1
        rts

; Stops the timers, sets serial input and clears the flags.
squiet: lda tod50
        ldy #CRA
        sta (cia),y
        sta (ptr),y
        lda #0
        ldy #CRB
        sta (cia),y
        sta (ptr),y
        ldy #ICR
        lda #$7F
        sta (cia),y
        sta (ptr),y
        lda (cia),y
        lda (ptr),y
        rts

; Starts the sender's Timer A at latch A, with serial output.
ssend:  ldy #TALO
        sta (cia),y
        lda #0
        ldy #TAHI
        sta (cia),y
        lda #$51
        ora tod50
        ldy #CRA
        sta (cia),y
        ldy #ICR
        lda (cia),y
        lda (ptr),y
        rts

; Sends the byte in A and waits until it has ended on both chips.
sbyt:   ldy #SDR
        sta (cia),y
        lda sun
        jmp swait

sread3: ldy #ICR
        lda (cia),y
        jsr sput
        ldy #ICR
        lda (ptr),y
        jsr sput
        ldy #SDR
        lda (ptr),y
        ; fall through
        ; Puts a reading in tbuf.
sput:   ldx tbi
        sta tbuf,x
        inc tbi
        rts

; Latches 3 and 15: 40 readings.
sp_a:   lda #0
        sta tbi
        sta slat
        jsr sother
        jsr squiet
        jsr slatch
        jsr slatch
        jmp squiet

; Latch 63 and the rest: 29 readings.
sp_b:   lda #0
        sta tbi
        lda #2
        sta slat
        jsr sother
        jsr squiet
        jsr slatch

        ; A second byte is written before the first has ended.  Three readings follow the first byte's end, 278 cycles
        ; at most, and come before the second's, 512 at least; three follow the second's, 534 at most.
        lda #15
        jsr ssend
        lda #$A5
        ldy #SDR
        sta (cia),y
        lda #3
        jsr swait
        lda #$5A
        ldy #SDR
        sta (cia),y
        lda #5
        jsr swait
        jsr sp3r
        lda #14
        jsr swait
        jsr sp3r
        jsr squiet

        ; The receiver's Timer B counts CNT for one byte.
        lda #$FF
        ldy #TBLO
        sta (ptr),y
        ldy #TBHI
        sta (ptr),y
        lda #$31                ; start, force load, count CNT
        ldy #CRB
        sta (ptr),y
        lda #15
        jsr ssend
        lda #12
        sta sun
        lda #$55
        jsr sbyt
        ldy #TBLO
        lda (ptr),y
        jsr sput
        ldy #TBHI
        lda (ptr),y
        jsr sput
        lda #12
        jsr swait
        ldy #TBLO
        lda (ptr),y
        jsr sput
        jmp squiet

sp3r:   ldy #ICR
        lda (ptr),y
        jsr sput
        ldy #SDR
        lda (ptr),y
        jsr sput
        ldy #ICR
        lda (cia),y
        jmp sput

; Six bytes at the next latch, then both ICRs again after a byte's time with nothing sent.
slatch: ldx slat
        lda slwait,x
        sta sun
        lda sllat,x
        inc slat
        jsr ssend
        lda #0
        sta sbyte
@b:     ldx sbyte
        lda sbytes,x
        jsr sbyt
        jsr sread3
        inc sbyte
        lda sbyte
        cmp #6
        bne @b
        lda sun
        jsr swait
        ldy #ICR
        lda (cia),y
        jsr sput
        ldy #ICR
        lda (ptr),y
        jmp sput

        .segment "TDATA"
sbytes: .byte $00, $55, $AA, $FF, $01, $80
; The latches, and the wait after each byte in 33-cycle units.
sllat:  .byte 3, 15, 63
slwait: .byte 4, 11, 36
        .assert 4 * 33 >= 17 * 4 + 40, error, "SP1's wait at latch 3 is short"
        .assert 11 * 33 >= 17 * 16 + 40, error, "SP1's wait at latch 15 is short"
        .assert 36 * 33 >= 17 * 64 + 40, error, "SP1's wait at latch 63 is short"
