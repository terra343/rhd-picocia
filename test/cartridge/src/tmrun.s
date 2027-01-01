; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Runs the timing areas' tests in code bank 4, and grades the readings they leave.

        .setcpu "6502"
        .include "hw.inc"
        .include "ui.inc"

        .export ct_run, it_run, unlike
        .import w_call, slice, judge, tindex
        .importzp rdv, rexp

        .bss
last:   .res 1          ; the ID after the area's last test

        .segment "RCODE"
ct_run: lda plugs               ; the plug joins the two chips' CNT and SP
        and #PLUG_USER
        beq tm_out
        lda #ID_CT
        ldx #ID_CT + CT_TESTS
        bne tm_go
it_run: lda #ID_IT
        ldx #ID_IT + IT_TESTS
tm_go:  sta tid
        stx last
@test:  ldx #0
        lda #TM_BANK
        jsr w_call
        lda #0
        sta tcase
@l:     ldx tcase
        lda slice,x
        sta rdv
        lda slice + $100,x
        sta rexp
        lda slice + $200,x
        beq @info
        jsr judge
        jmp @next
@info:  jsr unlike
@next:  inc tcase
        lda tcase
        cmp tbi
        bne @l
        inc tid
        lda tid
        cmp last
        bne @test
tm_out: rts

; Notes `rdv`, a reading that isn't graded, and counts it if it isn't `rexp`.
unlike: jsr tindex
        lda tnow,x
        ora #T_SEEN
        sta tnow,x
        ldy rdv
        cpy rexp
        beq @r
        and #T_UNLIKE
        cmp #T_UNLIKE
        beq @r
        inc tnow,x
@r:     rts
