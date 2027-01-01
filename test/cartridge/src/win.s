; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Opens a 16K window on an EasyFlash bank and goes back home, to bank 0 in Ultimax mode.  A switch changes the ROM
; under the program counter, so these run from RAM.  Every window masks the IRQ, and the KERNAL's NMI entry jumps
; through $0318 (C64 Programmer's Reference Guide).

        .setcpu "6502"
        .include "hw.inc"

        .export win_init, w_slice, slice, sbits, nmi_win, w_font, w_call, wcopy
        .exportzp wsrc, wdst, wlen

EF_BANK    = $DE00
EF_MODE    = $DE02
EF_ULTIMAX = $05
EF_16K     = $07
NMIVEC     = $0318
CHARROM    = $D000
FONTRAM    = $2000
FONTLEN    = $0800
TABLE      = $8000      ; bank 1's directory of slices
TABLE_BANK = 1

        .zeropage
wsrc:   .res 2
wdst:   .res 2
wlen:   .res 2

; An area's expected readings: count, values, graded bits.
        .segment "SLICE"
slice:  .res $0380

        .segment "WCODE"
nmi_win: .byte 0        ; spurious NMIs in a window
sbits:  .word 0

; Opens the window on bank A.  The mode goes first, on bank 0.
w_open: tax
        lda #EF_16K
        sta EF_MODE
        stx EF_BANK
        rts

; Closes it: bank 0 goes first, then Ultimax mode.
w_home: lda #0
        sta EF_BANK
        lda #EF_ULTIMAX
        sta EF_MODE
        rts

wcopy:  ldy #0
        ldx wlen+1
        beq @part
@page:  lda (wsrc),y
        sta (wdst),y
        iny
        bne @page
        inc wsrc+1
        inc wdst+1
        dex
        bne @page
@part:  ldx wlen
        beq @r
@b:     lda (wsrc),y
        sta (wdst),y
        iny
        dex
        bne @b
@r:     rts

; Copies the character ROM to RAM.  It shows in place of the I/O while bit 2 of the 6510's port is clear.
w_font: php
        sei
        lda #<CHARROM
        sta wsrc
        lda #>CHARROM
        sta wsrc+1
        lda #<FONTRAM
        sta wdst
        lda #>FONTRAM
        sta wdst+1
        lda #<FONTLEN
        sta wlen
        lda #>FONTLEN
        sta wlen+1
        lda #0
        jsr w_open
        lda 1
        pha
        and #$FB
        sta 1
        jsr wcopy
        pla
        sta 1
        jsr w_home
        plp
        rts

; Copies the slice of area and chip A (2 * area + chip).
w_slice: php
        sei
        asl a
        asl a
        pha
        lda #TABLE_BANK
        jsr w_open
        pla
        tay
        lda TABLE,y
        sta wsrc
        lda TABLE + 1,y
        sta wsrc+1
        lda TABLE + 2,y
        sta wlen
        lda TABLE + 3,y
        sta wlen+1
        lda #<slice
        sta wdst
        lda #>slice
        sta wdst+1
        jsr wcopy
        jsr w_home
        plp
        rts

; Calls entry X, a multiple of 3, of the jump table at $8000 in bank A.
w_call: php
        sei
        stx @j+1
        jsr w_open
@j:     jsr $8000
        jsr w_home
        plp
        rts

; An NMI in a window is counted for the test if `iharm` is $C0.  Any other is spurious: every source is masked.
nmi_stub:
        bit iharm
        bvs @quiet
        pha
        lda #$7F
        sta CIA1+ICR
        sta CIA2+ICR
        lda CIA1+ICR
        lda CIA2+ICR
        inc nmi_win
        pla
        rti
@quiet: inc ihcnt
        rti

        .segment "XCODE"
; Must follow the RAM check, which overwrites these routines.
        .import __WCODE_LOAD__, __WCODE_RUN__, __WCODE_SIZE__
win_init:
        ldx #0
@l:     lda __WCODE_LOAD__,x
        sta __WCODE_RUN__,x
        lda __WCODE_LOAD__ + $100,x
        sta __WCODE_RUN__ + $100,x
        inx
        bne @l
        lda #<nmi_stub
        sta NMIVEC
        lda #>nmi_stub
        sta NMIVEC+1
        rts
        .assert __WCODE_SIZE__ <= $0200, error, "the RAM routines outgrow their copy"
