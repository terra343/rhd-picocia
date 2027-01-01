; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The 6510 stays masked except where a test takes the interrupt.  /NMI can't be masked: `iharm` $C0 makes its entry
; count the interrupt and leave the ICR alone, and the timed sequences, which it would spoil, run on CIA1 only.

        .include "hw.inc"
        .include "tmacros.inc"

        .export ic_all, ir_all, rs_all, rs_snap, ih_handler, ic_idle, icrr, ic_timer
        .import report, skipn
        .import gate_l, tsetup, tload, wcr, delay, sweep, infowin, rcall, rwcall, crv

ID_RS   = 27
ID_IC   = 29
ID_IR   = 34

        .bss
rsnap:  .res 32         ; U1's registers as found, then U2's

        .segment "CODE"

; ---- the reset state ----
; Must run before anything writes to a chip.  The hours come first and the tenths last: they latch and release the clock
; (datasheet, "Time of Day Clock").
rs_snap:
        ldx #0
@l:     ldy rs_order,x
        lda CIA1,y
        sta rsnap,y
        lda CIA2,y
        sta rsnap + 16,y
        inx
        cpx #16
        bne @l
        rts

; The timers and the clock aren't graded: the datasheet gives them no reset value.
rs_all: lda chip
        asl a
        asl a
        asl a
        asl a
        sta icx
        XTEST ID_RS
        lda #0
        sta tinfo
        ldx #0
@a:     stx icm
        ldy rs_a,x
        jsr rs_rep
        ldx icm
        inx
        cpx #8
        bne @a
        XTEST (ID_RS + 1)
        lda #1
        sta tinfo
        ldx #0
@b:     stx icm
        ldy rs_b,x
        jsr rs_rep
        ldx icm
        inx
        cpx #8
        bne @b
        lda #0
        sta tinfo
        rts

rs_rep: tya
        clc
        adc icx
        tax
        lda rsnap,x
        jmp report

icrw:   ldy #ICR
        sta (cia),y
        rts

icrr:   ldy #ICR
        lda (cia),y
        rts

; Stops both timers and clears every mask bit and flag.
ic_idle:
        ldy #CRA
        lda tod50
        sta (cia),y
        ldy #CRB
        lda #0
        sta (cia),y
        lda #$7F
        jsr icrw
        jmp icrr

; Sets the pointers and mask bits for timer X.
ic_timer:
        txa
        sta icx
        jsr tsetup
        ldx icx
        lda maskbit,x
        sta icm
        ora #$80
        sta ics
        rts

; Sets the timer's flag once: it runs past an underflow and stops.  The ICR isn't read.
fire:   lda #0
        jsr wcr
        ldy #0
        lda tlat
        sta (tplo),y
        lda tlat+1
        sta (tphi),y
        lda #$01
        jsr wcr
        ldx #40
        jsr delay
        lda #0
        jmp wcr

fire_x: jsr ic_timer
        jmp fire

; Calls the routine at icv for Timer A, then Timer B.
each:   lda #0
        sta tci
@t:     ldx tci
        jsr ic_timer
        jsr @call
        inc tci
        lda tci
        cmp #2
        bne @t
        rts
@call:  jmp (icv)

        .macro EACH fn
        lda #<fn
        sta icv
        lda #>fn
        sta icv+1
        jsr each
        .endmacro

ic_all: LAT $0010
        lda #$C0
        sta iharm
        jsr ic1
        jsr ic2
        jsr ic3
        jsr ic4
        jsr ic5
        lda #0
        sta iharm
        jmp ic_idle

; With the mask clear, an underflow sets the flag and not bit 7 (datasheet, "Interrupt Control").
ic1:    XTEST ID_IC
        lda #0
        sta tinfo
        EACH ic1_t
        rts
ic1_t:  jsr ic_idle
        jsr icrr
        jsr report
        jsr fire
        jsr icrr
        jmp report

; A read clears every flag (datasheet, "Interrupt Control").
ic2:    XTEST (ID_IC + 1)
        EACH ic2_t
        jsr ic_idle
        ldx #0
        jsr fire_x
        ldx #1
        jsr fire_x
        jsr icrr
        jsr report
        jsr icrr
        jmp report
ic2_t:  jsr ic_idle
        jsr fire
        jsr icrr
        jsr icrr
        jmp report

; A mask write with bit 7 set sets the bits it gives, and with bit 7 clear clears them.  Bit 7 reads 1 while a flagged
; source is masked in, whichever came first (datasheet, "Interrupt Control").
ic3:    XTEST (ID_IC + 2)
        EACH ic3_t
        jsr ic_idle             ; both flagged and masked in, one masked out, then both
        lda #$83
        jsr icrw
        ldx #0
        jsr fire_x
        ldx #1
        jsr fire_x
        lda #$01
        jsr icrw
        jsr icrr
        jsr report
        jsr ic_idle
        lda #$83
        jsr icrw
        ldx #0
        jsr fire_x
        ldx #1
        jsr fire_x
        lda #$03
        jsr icrw
        jsr icrr
        jmp report

ic3_t:  jsr ic_idle             ; flagged first, masked in after
        jsr fire
        lda ics
        jsr icrw
        jsr icrr
        jsr report
        jsr ic_idle
        lda ics
        jsr icrw
        jsr fire
        jsr icrr
        jsr report
        jsr ic_idle
        lda ics
        jsr icrw
        jsr fire
        lda icm
        jsr icrw
        jsr icrr
        jsr report
        jsr ic_idle             ; bit 7 clear sets nothing
        lda icm
        jsr icrw
        jsr fire
        jsr icrr
        jsr report
        jsr ic_idle             ; bit 7 alone sets nothing
        jsr fire
        lda #$80
        jsr icrw
        jsr icrr
        jmp report

; Z is set on CIA1.
ic_timed:
        lda chip
        rts

; Bit 7 comes with the flag.  Timer B isn't graded where its flag is due: 6526s differ on whether a read in the
; underflow cycle sees it (measured on 6526s).
ic4:    XTEST (ID_IC + 3)
        jsr ic_timed
        beq @go
        lda #22
        jmp skipn
@go:    EACH ic4_t
        rts
ic4_t:  jsr ic_idle
        LAT $000A
        SB $01
        lda #2
        sta tiwm
        lda #13
        sta tiw0
        lda #15
        sta tiw1
        COPYP tprd, tpicr
        SETHOOK h_icm
        lda #9
        sta tsd
        lda #20
        sta tse
        lda #6
        sta tsk
        jsr sweep
        NOWIN
        jmp ic_idle

h_icm:  jsr infowin
        jsr tload
        lda ics
        ldy #0
        sta (tpicr),y
        jsr rcall
        jsr report
        lda #0
        sta tinfo
        rts

; Clears the mask bit around the underflow and reads the ICR 5 cycles later.  Not graded: whether a clear one cycle
; after the underflow stops the interrupt isn't settled.
ic5:    XTEST (ID_IC + 4)
        jsr ic_timed
        beq @go
        lda #20
        jmp skipn
@go:    lda #1
        sta tinfo
        EACH ic5_t
        lda #0
        sta tinfo
        rts
ic5_t:  jsr ic_idle
        LAT $000A
        SB $01
        lda icm
        sta twv
        COPYP tpw, tpicr
        COPYP tprd, tpicr
        SETHOOK h_icw
        lda #9
        sta tsd
        lda #20
        sta tse
        lda #10
        sta tsk
        jsr sweep
        jmp ic_idle

h_icw:  jsr tload
        lda ics
        ldy #0
        sta (tpicr),y
        jsr rwcall
        jmp report

; ---- /IRQ and /NMI ----
; The handler's timer reading is the latency to the cycle.  A count over one means the line stayed low after its ICR
; read.
ir_all: XTEST ID_IR
        ldx #0
        jsr ir_one
        XTEST (ID_IR + 1)
        lda chip
        beq @skip
        ldx #0
        jsr ir_two
        ldx #1
        jsr ir_two
        jmp @b
@skip:  lda #2
        jsr skipn
@b:     XTEST (ID_IR + 2)
        ldx #1
        jmp ir_one

; The wait must end before the next underflow, 256 cycles after the first.
ir_one: jsr ic_timer
        jsr ic_idle
        LAT $0100
        jsr tload
        COPYP tprd, tplo
        lda ics
        jsr icrw
        lda #0
        sta ihcnt
        sta ihval
        sta ihicr
        lda #$80
        sta iharm
        jsr gate_l              ; about 370 cycles from the gate's read to the sei
        cli
        lda #$01
        jsr wcr
        ldx #0
@w:     lda ihcnt
        bne @got
        dex
        bne @w
        .assert >@w = >*, error, "the wait for the interrupt crosses a page"
@got:   ldx #8
        jsr delay
        sei
        lda #0
        jsr wcr
        lda #0
        sta iharm
        lda ihval
        jsr report
        lda ihicr
        jsr report
        lda ihcnt
        jsr report
        jmp ic_idle

; Two underflows with the ICR unread give one NMI: the line never goes high between them.  CIA2 only.
ir_two: jsr ic_timer
        jsr ic_idle
        LAT $0100
        jsr tload
        lda ics
        jsr icrw
        lda #0
        sta ihcnt
        lda #$C0
        sta iharm
        jsr gate_l              ; about 960 cycles from the gate's read to the stop
        lda #$01
        jsr wcr
        ldx #180
        jsr delay
        lda #0
        jsr wcr
        lda #0
        sta iharm
        lda ihcnt
        jsr report
        jmp ic_idle

; The code it interrupts keeps nothing in A, X or Y.  Sixteen interrupts mean a line stuck low: every source is masked
; out so that the run goes on.
ih_handler:
        ldy #0
        lda (tprd),y
        sta ihval
        lda (tpicr),y
        sta ihicr
        inc ihcnt
        lda ihcnt
        cmp #16
        bcc @r
        lda #$7F
        sta CIA1+ICR
        sta CIA2+ICR
@r:     rti

        .segment "RODATA"
maskbit: .byte $01, $02
; The order the registers are read in, the ICR first: a read of PRB pulses /PC2 (datasheet, "I/O Ports"), which the
; user-port plug takes to CIA2's /FLAG.
rs_order: .byte 13, 0, 1, 2, 3, 4, 5, 6, 7, 11, 10, 9, 8, 12, 14, 15
rs_a:   .byte PRA, PRB, DDRA, DDRB, CRA, CRB, ICR, SDR
rs_b:   .byte TALO, TAHI, TBLO, TBHI, TOD10, TODSEC, TODMIN, TODHR
