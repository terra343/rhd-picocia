; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; What each socket holds: its chip's timing, and a PicoCIA's settings.

        .setcpu "6502"
        .include "hw.inc"
        .include "ui.inc"

        .export look, pico_set, pico_led, pico_save, late_fix
        .import slice, mains

VIC_D012 = $D012
TRIES    = 16           ; must agree
GOES     = 3            ; a RESTORE press can spoil one
RD_OLD   = $01          ; the older 6526 shows the interrupt bit a cycle after the flag
RD_NEW   = $81
LED_OFF  = $01
LED_ON   = $81

        .zeropage
pc:     .res 2
        .bss
px:     .res 1
pw:     .res 1
pv:     .res 1
pn:     .res 1
pg:     .res 1

        .segment "UCODE"

; Sets `is_type`, `set_type`, `set_led` and `late` for socket X.
look:   stx px
        jsr point
        lda #$C0                ; U2's interrupt is an NMI, which is only counted
        sta iharm
        lda #GOES
        sta pg
@go:    jsr try
        sta pv
        lda #TRIES - 1
        sta pn
@t:     jsr try
        cmp pv
        bne @no
        dec pn
        bne @t
        cmp #RD_OLD
        beq @is
        cmp #RD_NEW
        beq @is
@no:    dec pg
        bne @go
        lda #0
@is:    ldx px
        sta is_type,x
        jsr ta_off
        lda #0
        sta iharm
        jsr ask
        ldx px
        sta set_type,x
        tay
        beq @dark
        lda #W_LED
        jsr send
        ldy #LED_OFF
        cmp #$30                ; 0
        beq @dark
        ldy #LED_ON
        cmp #$31                ; 1
        beq @dark
        ldy #0                  ; firmware with no LED setting
@dark:  ldx px
        tya
        sta set_led,x
        lda set_type,x
        bne :+
        lda is_type,x           ; a PicoCIA is graded by its setting, any other chip by what it shows
:       eor #RD_NEW
        beq :+
        lda #1
:       eor #1
        sta late,x
        rts

; Reads the ICR into A in the cycle Timer A's flag appears.  The gate waits, a bounded time, for a raster line no
; badline follows for 200 cycles.
try:    jsr ta_off
        lda #7
        ldy #TALO
        sta (pc),y
        lda #0
        iny
        sta (pc),y
        lda #$81
        ldy #ICR
        sta (pc),y
        ldx #0
@g:     lda VIC_D012
        and #4
        bne :+
        inx
        bne @g
:       lda #$09                ; one-shot, started
        ora tod50
        ldy #CRA
        sta (pc),y              ; cycle 0
        dey
        nop
        .assert ICR = CRA - 1, error, "the ICR is not the register before CRA"
        lda (pc),y              ; cycle 9
        rts

; Stops Timer A, masks its interrupt and clears its flag.
ta_off: lda #$7F
        ldy #ICR
        sta (pc),y
        lda tod50
        iny
        sta (pc),y
        dey
        lda (pc),y
        rts

point:  txa
        clc
        adc #>CIA1
        sta pc+1
        lda #0
        sta pc
        rts

; A PicoCIA takes `PICOCIA ` and three letters written to its serial data register while the port is an input, and then
; answers in that register.  A 6526 does nothing with them.

; A := RD_OLD or RD_NEW as the PicoCIA in socket px is set, or 0 for any other chip.
ask:    ldx #0
        stx pn
@n:     lda pn                  ; its name, a letter for each word
        asl a
        adc pn
        jsr send
        ldx pn
        cmp hello,x
        bne @not
        inx
        stx pn
        cpx #7
        bne @n
        lda #W_ASK
        jsr send
        cmp #$4F                ; O
        beq @old
        cmp #$4E                ; N
        bne @not
        lda #RD_NEW
        rts
@old:   lda #RD_OLD
        rts
@not:   lda #0
        rts

; Sends the word at offset A to socket px.  A := the answer.
send:   sta pw
        ldy #SDR
        lda (pc),y
        pha
        ldx #0
:       lda hello,x
        sta (pc),y
        inx
        cpx #8
        bne :-
        ldx pw
        lda words,x
        sta (pc),y
        lda words + 1,x
        sta (pc),y
        lda words + 2,x
        sta (pc),y
        jsr @w                  ; time to answer
        jsr @w
        lda (pc),y
        sta pv
        pla
        sta (pc),y
        lda pv
@w:     rts

; Sets socket X's timing to A, RD_OLD or RD_NEW.
pico_set:
        stx px
        pha
        jsr point
        pla
        cmp #RD_OLD
        beq :+
        lda #W_NEW
        bne send
:       lda #W_OLD
        bne send
; Sets socket X's LED to A, LED_OFF or LED_ON.
pico_led:
        stx px
        pha
        jsr point
        pla
        bmi :+
        lda #W_LE0
        bne send
:       lda #W_LE1
        bne send
; Makes socket X keep its settings, which resets the machine.
pico_save:
        stx px
        jsr point
        lda #W_SAV
        bne send

; ASCII, not screen codes.
hello:  .byte $50, $49, $43, $4F, $43, $49, $41, $20    ; PICOCIA
words:  .repeat 7, i
        .byte $49, $44, $40 + i                         ; ID and a number, @ for 0
        .endrepeat
W_ASK = * - words
        .byte $41, $53, $4B
W_OLD = * - words
        .byte $4F, $4C, $44
W_NEW = * - words
        .byte $4E, $45, $57
W_LED = * - words
        .byte $4C, $45, $44
W_LE0 = * - words
        .byte $4C, $45, $30
W_LE1 = * - words
        .byte $4C, $45, $31
W_SAV = * - words
        .byte $53, $41, $56

; The newer 6526 differs in U1: the interrupt bit comes with a timer's flag, and the second of two reads in successive
; cycles shows nothing (measured on a late C64's CIAs).
late_fix:
        lda ar
        cmp #TOD_AR
        beq rates
        ldx chip
        bne @r
        lda late
        beq @r
        ldx #LATES - 1
@l:     lda late_ar,x
        cmp ar
        bne @n
        lda #<(slice + 2)
        clc
        adc late_lo,x
        sta pc
        lda #>(slice + 2)
        adc late_hi,x
        sta pc+1
        ldy #0
        lda late_v,x
        sta (pc),y
@n:     dex
        bpl @l
@r:     rts

.define LATE_AT 23, 34, 117, 127, 248, 258      ; places in the slice
late_ar: .byte 7, 7, 11, 11, 11, 11
LATES = * - late_ar
late_lo: .lobytes LATE_AT
late_hi: .hibytes LATE_AT
late_v: .byte $81, $82, $00, $00, $00, $00

; Ten tenths take a second when TODIN suits the mains, 1.2 s when it is set to 60 Hz on 50 Hz mains, and 0.83 s the
; other way (datasheet, "Time of Day Clock").  A second is 50 frames on PAL and 60 on NTSC.  The table holds PAL on 50
; Hz.
TOD_AR = 12
TD1_AT = 42
rates:  ldx #0
        lda palflag
        bne :+
        ldx #2
:       lda mains
        cmp #60
        bne :+
        inx
:       txa
        beq @r
        lda rate1 - 1,x
        sta slice + 2 + TD1_AT
        lda rate6 - 1,x
        sta slice + 2 + TD1_AT + 1
@r:     rts
rate1:  .byte 50, 60, 60
rate6:  .byte 42, 72, 50
