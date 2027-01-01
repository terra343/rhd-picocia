; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The timed areas' macros.

        .macro TTEST n
        lda ttm
        asl a
        asl a
        clc
        adc #(ID_T + n - 1)
        sta tid
        lda #0
        sta tcase
        .endmacro

        .macro OTEST n
        lda ttm
        clc
        adc #(ID_OS + 2 * (n - 1))
        sta tid
        lda #0
        sta tcase
        .endmacro

        .macro XTEST id
        lda #id
        sta tid
        lda #0
        sta tcase
        .endmacro

        .macro LAT v
        lda #<(v)
        sta tlat
        lda #>(v)
        sta tlat+1
        .endmacro

        .macro LATB v
        lda #<(v)
        sta tlatb
        lda #>(v)
        sta tlatb+1
        .endmacro

; The value that starts the timer.
        .macro SB v
        lda #v
        jsr crv
        sta tsb
        .endmacro

        .macro WV v
        lda #v
        jsr crv
        sta twv
        .endmacro

        .macro COPYP dst, src
        lda src
        sta dst
        lda src+1
        sta dst+1
        .endmacro

        .macro SETHOOK fn
        lda #<fn
        sta thook
        lda #>fn
        sta thook+1
        .endmacro

        .macro NOWIN
        lda #0
        sta tiwm
        .endmacro

; Sweeps the spacings d0 to d1 of the reads, which have no 6, or of the writes, which have no 10.
        .macro SWEEPR d0, d1
        lda #d0
        sta tsd
        lda #(d1 + 1)
        sta tse
        lda #6
        sta tsk
        jsr sweep
        .endmacro

        .macro SWEEPW d0, d1
        lda #d0
        sta tsd
        lda #(d1 + 1)
        sta tse
        lda #10
        sta tsk
        jsr sweep
        .endmacro

; Waits n cycles, which can't be 1.
        .macro PAD n
        .if (n) = 1
        .error "no sequence of instructions takes one cycle"
        .endif
        .if ((n) & 1) = 0
        .repeat (n) / 2
        nop
        .endrepeat
        .else
        bit $00                 ; 3 cycles, and no chip sees it
        .repeat .max(((n) - 3) / 2, 0)
        nop
        .endrepeat
        .endif
        .endmacro
