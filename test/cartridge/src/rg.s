; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The registers.  Every reading goes to `report` in a fixed order.
;
; A write to CRA keeps bit 7, the TOD clock's mains select, and a reading of it drops the bit.  Ports are only driven
; low or released, except CIA2's PA0 and PA1, which hold the VIC's bank.

        .include "hw.inc"

        .export rg_all, chip_idle
        .import report

        .macro TEST n
        lda #n
        sta tid
        lda #0
        sta tcase
        .endmacro

        .macro WR reg
        ldy #reg
        sta (cia),y
        .endmacro

        .macro WRI reg, val
        lda #val
        WR reg
        .endmacro

; A control register := a constant, with CRA's mains select kept.
        .macro WRCR cr, val
        lda #val
        .if cr = CRA
        ora tod50
        .endif
        WR cr
        .endmacro

        .macro RDR reg
        ldy #reg
        lda (cia),y
        jsr report
        .endmacro

; A control register reported, without CRA's mains select.
        .macro RDRCR cr
        ldy #cr
        lda (cia),y
        .if cr = CRA
        and #$7F
        .endif
        jsr report
        .endmacro

        .segment "CODE"

; Runs the whole area on the chip in `cia`.
rg_all: jsr chip_idle
        jsr rg1
        jsr rg2
        jsr rg3
        jsr rg4
        jsr rg5
        jmp chip_idle

; Sets the ports as they are outside the port tests: inputs, with CIA2's PA0 and PA1 holding VIC bank 0.  The data goes
; in before the direction, so no pin drives the wrong level.
chip_idle:
        ldx chip
        lda #0
        WR PRB
        WR DDRB
        lda idle_pra,x
        WR PRA
        lda idle_ddra,x
        WR DDRA
        rts

; Each DDR walks a one across its bits, then a zero (datasheet, "I/O Ports").
        .macro WALK reg
        .local one, zero
        lda #1
        sta pat
one:    lda pat
        WR reg
        RDR reg
        asl pat
        bne one
        lda #$FE
        sta pat
zero:   lda pat
        WR reg
        RDR reg
        sec
        rol pat
        lda pat
        cmp #$FF
        bne zero
        .endmacro

rg1:    TEST 1
        WALK DDRA
        jsr chip_idle           ; the keyboard board joins CIA1's PA to its PB, so PA is released first
        WALK DDRB
        jmp chip_idle

; A stopped timer: a write to the low byte leaves the counter alone, one to the high byte loads it (datasheet, "Interval
; Timers").
        .macro RG2T lo, hi, cr
        .local loop
        WRCR cr, 0
        WRI lo, 0
        WRI hi, 0
        lda #0
        sta idx
loop:   ldx idx
        lda rg2_lo,x
        WR lo
        RDR lo
        RDR hi
        ldx idx
        lda rg2_hi,x
        WR hi
        RDR lo
        RDR hi
        inc idx
        lda idx
        cmp #RG2_N
        bne loop
        .endmacro

rg2:    TEST 2
        RG2T TALO, TAHI, CRA
        RG2T TBLO, TBHI, CRB
        rts

; The force load, stopped and running.  The running latch is $7FFF, so the high byte still reads $7F a few cycles later.
        .macro RG3T lo, hi, cr
        WRCR cr, 0
        WRI lo, $34
        WRI hi, $12
        WRI lo, $78
        RDR lo
        RDR hi
        WRCR cr, $10
        RDRCR cr
        RDR lo
        RDR hi
        WRI lo, $FF
        WRI hi, $7F
        WRCR cr, $01
        WRCR cr, $11
        ldy #hi
        lda (cia),y
        sta rtmp
        RDRCR cr
        lda rtmp
        jsr report
        WRCR cr, 0
        .endmacro

rg3:    TEST 3
        RG3T TALO, TAHI, CRA
        RG3T TBLO, TBHI, CRB
        rts

; Only A0 to A3 reach the chip, so its registers repeat 16 times in a page (C64 Programmer's Reference Guide, the I/O
; map).
rg4:    TEST 4
        WRCR CRA, 0
        WRCR CRB, 0
        WRI TALO, $11
        WRI TAHI, $22
        WRI TBLO, $33
        WRI TBHI, $44
        WRI SDR, $5A
        lda #0
        sta mir
mirror: lda mir
        sta ptr
        lda cia+1
        sta ptr+1
        lda #0
        sta idx
rdreg:  ldx idx
        ldy rg4_regs,x
        lda (ptr),y
        cpy #CRA
        bne :+
        and #$7F
:       jsr report
        inc idx
        lda idx
        cmp #RG4_N
        bne rdreg
        lda mir
        clc
        adc #$10
        sta mir
        bne mirror
        rts

; The serial data register written and read back with the port idle (datasheet, "Serial Port").
rg5:    TEST 5
        WRCR CRA, 0
        lda #0
        sta idx
rg5lp:  ldx idx
        lda rg5_pat,x
        WR SDR
        RDR SDR
        inc idx
        lda idx
        cmp #RG5_N
        bne rg5lp
        WRI SDR, 0
        rts

        .segment "RODATA"
idle_pra:  .byte $00, $03
idle_ddra: .byte $00, $03

RG2_N = 6
rg2_lo: .byte $00, $FF, $55, $AA, $01, $80
rg2_hi: .byte $FF, $00, $AA, $55, $80, $01

RG4_N = 9
rg4_regs: .byte DDRA, DDRB, TALO, TAHI, TBLO, TBHI, SDR, CRA, CRB

RG5_N = 8
rg5_pat: .byte $00, $FF, $55, $AA, $01, $80, $5A, $A5
