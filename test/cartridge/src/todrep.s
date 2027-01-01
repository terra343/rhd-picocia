; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Hands `report` the readings a window's code left in `tbuf`, with their tests' IDs.

        .include "hw.inc"

        .export tod_flush
        .import report

        .bss
tfx:    .res 1          ; the table's place
tfn:    .res 1          ; readings left in this test
tfi:    .res 1          ; the buffer's place

        .segment "TREP"

; The readings of the table at offset X: pairs of a test ID and a count, ended by 0.
tod_flush:
        lda #0
        sta tfi
        sta tinfo               ; an area before may have left it set
@test:  lda tod_rle,x
        beq @r
        cmp #ID_SP              ; U1 and U2 have their own ID for the first serial test
        bne :+
        clc
        adc chip
:       cmp tid                 ; a test that goes on from the last part keeps counting its cases
        beq :+
        sta tid
        lda #0
        sta tcase
:       lda tod_rle + 1,x
        sta tfn
        inx
        inx
        stx tfx
        lda #0
        sta tband
        lda tid
        cmp #ID_TD
        beq @band
        cmp #ID_TD + 5
        bne @read
@band:  inc tband
@read:  ldx tfi
        lda tbuf,x
        inc tfi
        jsr report
        dec tfn
        bne @read
        ldx tfx
        jmp @test
@r:     lda #0
        sta tband
        rts

; The order the readings are taken in.
tod_rle:
        .byte ID_TD + 1, 6, ID_TD + 2, 8, ID_TD + 3, 8, ID_TD + 4, 8, ID_TD + 6, 12, ID_TD, 1, ID_TD + 5, 1, 0
        .assert * - tod_rle = TOD_AL_RLE, error, "the alarm's run-length table is not where hw.inc says"
        .byte ID_AL, 5, ID_AL + 1, 4, ID_AL + 2, 2, 0
        .assert * - tod_rle = SP_RLE_A, error, "the serial port's run-length table is not where hw.inc says"
        .byte ID_SP, 40, 0
        .assert * - tod_rle = SP_RLE_B, error, "the serial port's second part is not where hw.inc says"
        .byte ID_SP, 20, ID_SP + 2, 6, ID_SP + 3, 3, 0
