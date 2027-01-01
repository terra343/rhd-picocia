; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The timers.  A timed sequence starts a timer, waits a counted number of cycles and reads one register, so its spacing
; is the sum of its instructions' cycles (MOS 6510 datasheet).  It has no branch, and Y is 0.
;
; A badline would move a reading by 40 to 43 cycles (Bauer, "Bad Lines"), so every sequence starts at a raster gate.

        .include "hw.inc"
        .include "tmacros.inc"

        .export ta_all, tb_all, os_all, cc_all, pb1, pb2, pb3
        .export gate_s, gate_l, tsetup, tload, wcr, crv, delay, sweep, infowin, rcall, rwcall, ptrset, ccstop
        .import report

VIC_RAST = $D012
RC_FIRST = 5            ; the spacings of the reads
RC_LAST  = 42
RW_FIRST = 9            ; and of the writes
RW_LAST  = 40

; The first ID of each group.
ID_T    = 6
ID_OS   = 14
ID_CC   = 20
ID_PB   = 24

        .segment "CODE"

; Returns when no badline can come for 200 cycles: on a line that is 4 to 7 modulo 8, where a badline is 3.  The wait is
; bounded, because a raster that doesn't move makes no badlines.  Keeps X.
gate_s:
        ldy #0
@w:     lda VIC_RAST
        and #4                  ; lines 4 to 7 modulo 8
        bne @x
        dey
        bne @w
@x:     rts
gate_s_end:

; Returns after the last badline of the frame, with 3,500 cycles clear.  Its wait is bounded at over a frame and a half.
gate_l:
        ldy #10
        ldx #0
@w:     lda VIC_RAST
        cmp #$F8
        beq @x
        dex
        bne @w
        dey
        bne @w
@x:     rts
gate_l_end:

        .assert >gate_s = >(gate_s_end - 1), error, "the short gate crosses a page"
        .assert >gate_l = >(gate_l_end - 1), error, "the long gate crosses a page"

; Zero-page pointer X := register A of the chip in `cia`.
ptrset: sta 0,x
        lda cia+1
        sta 1,x
        rts

; Points at Timer A (A = 0) or Timer B (A = 1).
tsetup: sta ttm
        clc
        adc #CRA
        ldx #tpcr
        jsr ptrset
        lda ttm
        asl a
        clc
        adc #TALO
        ldx #tplo
        jsr ptrset
        lda ttm
        asl a
        clc
        adc #TAHI
        ldx #tphi
        jsr ptrset
        lda #CRB
        sec
        sbc ttm
        ldx #tpocr
        jsr ptrset
        lda #ICR
        ldx #tpicr
        jsr ptrset
        lda #PRB
        ldx #tpprb
        jmp ptrset

; A control value for this timer, with CRA's mains select.
crv:    ldx ttm
        bne @r
        ora tod50
@r:     rts

; Writes A to the timer's control register.
wcr:    jsr crv
        ldy #0
        sta (tpcr),y
        rts

; Drops the mains select from a reading of CRA.
dropa:  ldx ttm
        bne @r
        and #$7F
@r:     rts

; Stops the timer, loads its latch and counter, and clears the flags.
tload:  lda #0
        jsr wcr
        ldy #0
        lda tlat
        sta (tplo),y
        lda tlat+1
        sta (tphi),y
        lda (tpicr),y
        rts

; Stops the timer and clears the flags.
tidle:  lda #0
        jsr wcr
        ldy #0
        lda (tpicr),y
        rts

; Waits 5 * X - 1 cycles.
delay:  dex
        bne delay
        .assert >delay = >*, error, "the delay loop crosses a page"
        rts

; Calls thook for each spacing from tsd to tse - 1 but tsk.
sweep:  lda tsd
        cmp tsk
        beq @n
        sta tdd
        jsr callhook
@n:     inc tsd
        lda tsd
        cmp tse
        bne sweep
        rts

callhook:
        jmp (thook)

; Starts the timer with tsb and reads tprd after tdd cycles.
rcall:  ldx tdd
        lda rc_lo - RC_FIRST,x
        sta tvec
        lda rc_hi - RC_FIRST,x
        sta tvec+1
        jsr gate_s
        ldy #0
        lda tsb
        jmp (tvec)

; Starts the timer with tsb, writes twv to tpw after tdd cycles, and reads tprd 5 cycles later.
rwcall: ldx tdd
        lda rw_lo - RW_FIRST,x
        sta tvec
        lda rw_hi - RW_FIRST,x
        sta tvec+1
        jsr gate_s
        ldy #0
        lda tsb
        jmp (tvec)

        .macro RCASE d
.ident(.sprintf("rc%d", d)):
        sta (tpcr),y
        PAD d - 5
        lda (tprd),y
        rts
        .endmacro

        .macro WCASE d
.ident(.sprintf("rw%d", d)):
        sta (tpcr),y
        PAD d - 9
        lda twv
        sta (tpw),y
        lda (tprd),y
        rts
        .endmacro

        .macro RCASES d0, d1
        .repeat (d1) - (d0) + 1, i
        RCASE ((d0) + i)
        .endrepeat
        .endmacro

        .macro WCASES d0, d1
        .repeat (d1) - (d0) + 1, i
        WCASE ((d0) + i)
        .endrepeat
        .endmacro

; The spacings the sweeps use.
        RCASES RC_FIRST, 5
        RCASES 7, 27
        RCASES 30, RC_LAST
        WCASES RW_FIRST, 9
        WCASES 11, 19
        WCASES 28, RW_LAST

; What a sweep calls for each spacing.
h_rd:   jsr tload
        jsr rcall
        jmp report

h_cr:   jsr tload
        jsr rcall
        jsr dropa
        jmp report

h_pb:   jsr tload
        jsr rcall
        ldx chip
        and pbmask,x            ; the far ends: CIA1's PA6 and PA7, CIA2's PB2 and PB3
        jmp report

; Sets tinfo for a spacing in the window that isn't graded.
infowin:
        lda #0
        sta tinfo
        lda tiwm
        ldx ttm
        beq @a
        lsr a
@a:     and #1
        beq @r
        lda tdd
        cmp tiw0
        bcc @r
        cmp tiw1
        beq @in
        bcs @r
@in:    lda #1
        sta tinfo
@r:     rts

h_icr:  jsr infowin
        jsr tload
        jsr rcall
        jsr report
        lda #0
        sta tinfo
        rts

h_w:    jsr infowin
        jsr tload
        jsr rwcall
        jsr report
        lda #0
        sta tinfo
        rts

ta_all: lda #0
        beq tarea
tb_all: lda #1
tarea:
        jsr tsetup
        jsr t1
        jsr t2
        jsr t3
        jsr t4
        jmp tidle

; T1: the counter 5 to 16 cycles after a start.  The latch makes the high byte step inside the spacings (datasheet,
; "Interval Timers").
t1:     TTEST 1
        LAT $4006
        SB $01
        NOWIN
        SETHOOK h_rd
        COPYP tprd, tplo
        SWEEPR 5, 16
        COPYP tprd, tphi
        SWEEPR 5, 16
        rts

; T2: the low byte across the underflow and reload, in continuous mode, for five latches.
T2_N = 5
t2:     TTEST 2
        SB $01
        NOWIN
        SETHOOK h_rd
        COPYP tprd, tplo
        lda #0
        sta tci
@c:     ldx tci
        lda t2_lat,x
        sta tlat
        lda #0
        sta tlat+1
        lda t2_d0,x
        sta tsd
        lda t2_d1,x
        sta tse
        lda #6
        sta tsk
        jsr sweep
        inc tci
        lda tci
        cmp #T2_N
        bne @c
        rts

; T3: the ICR across the underflow.  Timer B isn't graded where its flag is due: 6526s differ on whether a read in the
; underflow cycle sees it (measured on 6526s).
T3_N = 2
t3:     TTEST 3
        SB $01
        lda #2
        sta tiwm
        SETHOOK h_icr
        COPYP tprd, tpicr
        lda #0
        sta tci
@c:     ldx tci
        lda t3_lat,x
        sta tlat
        lda #0
        sta tlat+1
        lda t3_d0,x
        sta tsd
        lda t3_d1,x
        sta tse
        lda t3_w0,x
        sta tiw0
        clc
        adc #2
        sta tiw1
        lda #6
        sta tsk
        jsr sweep
        inc tci
        lda tci
        cmp #T3_N
        bne @c
        rts

; T4: the latch's low byte written at each spacing across the first reload.  The new latch is 1, so the reading says
; which latch was used.  A write in the reload cycle isn't graded.
t4:     TTEST 4
        LAT $0020
        SB $01
        lda #1
        sta twv
        COPYP tpw, tplo
        COPYP tprd, tplo
        lda #3
        sta tiwm
        lda #34
        sta tiw0
        lda #36
        sta tiw1
        SETHOOK h_w
        SWEEPW 28, 40
        rts

os_all: lda #0
        jsr os_tm
        lda #1                  ; and on into Timer B's run

os_tm:  jsr tsetup
        jsr os1
        jsr os2
        jsr os3
        jmp tidle

; OS1: one-shot.  START across the underflow, then the registers long after it, for two latches.
os1:    OTEST 1
        LAT $000A
        SB $09
        NOWIN
        SETHOOK h_cr
        COPYP tprd, tpcr
        SWEEPR 9, 19
        LAT $0005
        jsr settle
        LAT $0100
        jmp settle

settle: jsr tload
        lda #$09
        jsr wcr
        ldx #80
        jsr delay
        ldy #0
        lda (tpcr),y
        jsr dropa
        jsr report
        ldy #0
        lda (tplo),y
        jsr report
        ldy #0
        lda (tphi),y
        jsr report
        ldy #0
        lda (tpicr),y
        jmp report

; OS2: RUNMODE switched while the timer runs, both ways, across the first underflow.
os2:    OTEST 2
        LAT $0020
        NOWIN
        COPYP tpw, tpcr
        COPYP tprd, tplo
        SETHOOK h_os2
        SB $01
        WV $09
        SWEEPW 32, 37
        SB $09
        WV $01
        SWEEPW 32, 37
        rts

h_os2:  jsr tload
        jsr rwcall
        jsr report
        ldx #80
        jsr delay
        ldy #0
        lda (tpcr),y
        jsr dropa
        jmp report

; OS3: a start after a one-shot has run out.
os3:    OTEST 3
        LAT $0008
        SB $09
        NOWIN
        SETHOOK h_os3
        COPYP tprd, tplo
        SWEEPR 5, 13
        rts

h_os3:  jsr tload
        lda #$09
        jsr wcr
        ldx #30
        jsr delay
        jsr rcall
        jmp report

; Timer A clocks Timer B, or the other chip's serial output.
cc_all: lda #0
        jsr tsetup
        lda #TBLO
        ldx #tpblo
        jsr ptrset
        lda #TBHI
        ldx #tpbhi
        jsr ptrset
        lda #0
        sta tocia
        lda cia+1
        eor #1                  ; $DC and $DD differ in bit 0
        sta tocia+1
        jsr cc1
        jsr cc2
        jsr cc3
        jsr cc4
        jmp ccstop

; Stops both chips' timers and clears the flags.
ccstop: ldy #CRA
        lda tod50
        sta (cia),y
        sta (tocia),y
        ldy #CRB
        lda #0
        sta (cia),y
        sta (tocia),y
        ldy #ICR
        lda (cia),y
        lda (tocia),y
        rts

; Loads both timers and starts Timer B, which waits for Timer A.
ccload: jsr tload
        ldy #0
        lda #0
        sta (tpocr),y
        lda tlatb
        sta (tpblo),y
        lda tlatb+1
        sta (tpbhi),y
        lda tcbv
        sta (tpocr),y
        rts

h_cc:   jsr ccload
        jsr rcall
        jmp report

; CC1: Timer B counts Timer A's underflows (INMODE 10).
cc1:    XTEST ID_CC
        LAT $0004
        LATB $0020
        lda #$41
        sta tcbv
        SB $01
        NOWIN
        SETHOOK h_cc
        COPYP tprd, tpblo
        SWEEPR 8, 27
        rts

; CC2: the same with INMODE 11, which counts only while CNT is high.  Then the other chip holds CNT low, stopped in the
; middle of a byte.
cc2:    XTEST (ID_CC + 1)
        LAT $0004
        LATB $0020
        lda #$61
        sta tcbv
        SB $01
        NOWIN
        SETHOOK h_cc
        COPYP tprd, tpblo
        SWEEPR 8, 27
        lda plugs
        and #1
        bne @p
        lda #5
        jmp skipn
@p:     jsr hold_low
        SWEEPR 20, 24
        jmp sflush

; Stops the other chip between the first two underflows of a byte, so that CNT stays low.
hold_low:
        ldy #CRA
        lda tod50
        sta (tocia),y
        ldy #TALO
        lda #$40
        sta (tocia),y
        ldy #TAHI
        lda #0
        sta (tocia),y
        ldy #ICR
        lda (tocia),y
        jsr gate_s              ; about 120 cycles from the gate's read to the stop
        ldy #CRA
        lda #$41
        ora tod50
        sta (tocia),y
        ldy #SDR
        lda #$A5
        sta (tocia),y
        ldx #12                 ; the stop comes 96 cycles after the start: CNT is low from 65 to 130
        jsr delay
        ldy #CRA
        lda #$40
        ora tod50
        sta (tocia),y
        rts

; Lets the other chip finish its byte, so that every pass starts alike.
sflush: ldy #TALO
        lda #2
        sta (tocia),y
        ldy #TAHI
        lda #0
        sta (tocia),y
        ldy #CRA
        lda #$41
        ora tod50
        sta (tocia),y
        ldx #80
        jsr delay
        ldy #CRA
        lda tod50
        sta (tocia),y
        ldy #ICR
        lda (tocia),y
        rts

; The other chip sends one byte with latch tslat.
send_byte:
        ldy #CRA
        lda tod50
        sta (tocia),y
        ldy #TALO
        lda tslat
        sta (tocia),y
        ldy #TAHI
        lda #0
        sta (tocia),y
        ldy #ICR
        lda (tocia),y
        ldy #CRA
        lda #$41
        ora tod50
        sta (tocia),y
        ldy #SDR
        lda #$A5
        sta (tocia),y
        ldx #80
        jsr delay
        ldy #CRA
        lda tod50
        sta (tocia),y
        rts

; Counts CNT's rising edges with Timer A (A = 0) or B (A = 1) while the other chip sends a byte.
cnt_run:
        jsr tsetup
        LAT $0020
        jsr tload
        lda #$21
        jsr wcr
        jsr send_byte
        ldy #0
        lda (tplo),y
        jsr report
        jmp tidle

; CC3: 8 rising edges for a byte (datasheet, "Serial Port").
cc3:    XTEST (ID_CC + 2)
        lda plugs
        and #1
        bne @p
        lda #2
        jmp skipn
@p:     lda #4
        sta tslat
        lda #0
        jsr cnt_run
        lda #1
        jmp cnt_run

; CC4: the sender's smallest latches, 0 and 1.  Not graded.
cc4:    XTEST (ID_CC + 3)
        lda plugs
        and #1
        bne @p
        lda #4
        jmp skipn
@p:     lda #1
        sta tinfo
        lda #0
        sta tslat
        lda #0
        jsr cnt_run
        lda #1
        jsr cnt_run
        lda #1
        sta tslat
        lda #0
        jsr cnt_run
        lda #1
        jsr cnt_run
        lda #0
        sta tinfo
        rts

; PB6 and PB7 are read at the far ends of the harness's wires, on an input.  Clears Z if the chip's plug is there.
pbok:   lda chip
        bne @u
        lda plugs
        and #2
        rts
@u:     lda plugs
        and #1
        rts

; Each timer with PBON, read at each spacing.
pb_pair:
        lda #0
        jsr pbtm
        lda #1
pbtm:   jsr tsetup
        lda tcbv
        jsr crv
        sta tsb
        COPYP tprd, tpprb
        lda chip
        bne :+
        lda #0                  ; CIA1: read at PA, all inputs
        ldy #DDRA
        sta (cia),y
        lda cia
        sta tprd
        lda cia+1
        sta tprd+1
:       SETHOOK h_pb
        SWEEPR 5, 20
        jmp tidle

; PB1: pulse mode.
pb1:    XTEST ID_PB
        jsr pbok
        beq @s
        LAT $0004
        NOWIN
        lda #$03
        sta tcbv
        jmp pb_pair
@s:     lda #30
        jmp skipn

; PB2: toggle mode, which starts high.
pb2:    XTEST (ID_PB + 1)
        jsr pbok
        beq @s
        LAT $0004
        NOWIN
        lda #$07
        sta tcbv
        jmp pb_pair
@s:     lda #30
        jmp skipn

; PB3: PRB read on the same chip, whole.
pb3:    XTEST (ID_PB + 2)
        LAT $0004
        lda #$07
        sta tcbv
        lda #0
        jsr pb3tm
        lda #1
        jmp pb3tm

pb3tm:  jsr tsetup
        lda tcbv
        jsr crv
        sta tsb
        COPYP tprd, tpprb
        SETHOOK h_rd
        SWEEPR 10, 16
        jmp tidle

        .segment "RODATA"

pbmask: .byte $C0, $0C

; T2's latches, first spacings and one past the last.
t2_lat: .byte $00, $01, $02, $03, $10
t2_d0:  .byte 5, 5, 5, 5, 14
t2_d1:  .byte 13, 13, 13, 13, 25

; T3's, and the first spacing not graded for Timer B.
t3_lat: .byte $0A, $20
t3_d0:  .byte 9, 30
t3_d1:  .byte 20, 43
t3_w0:  .byte 13, 35

; The timed sequences by spacing from the first, 0 where there is none.
rc_lo:  .repeat RC_LAST - RC_FIRST + 1, i
        .ifdef .ident(.sprintf("rc%d", RC_FIRST + i))
        .byte <.ident(.sprintf("rc%d", RC_FIRST + i))
        .else
        .byte 0
        .endif
        .endrepeat
rc_hi:  .repeat RC_LAST - RC_FIRST + 1, i
        .ifdef .ident(.sprintf("rc%d", RC_FIRST + i))
        .byte >.ident(.sprintf("rc%d", RC_FIRST + i))
        .else
        .byte 0
        .endif
        .endrepeat
rw_lo:  .repeat RW_LAST - RW_FIRST + 1, i
        .ifdef .ident(.sprintf("rw%d", RW_FIRST + i))
        .byte <.ident(.sprintf("rw%d", RW_FIRST + i))
        .else
        .byte 0
        .endif
        .endrepeat
rw_hi:  .repeat RW_LAST - RW_FIRST + 1, i
        .ifdef .ident(.sprintf("rw%d", RW_FIRST + i))
        .byte >.ident(.sprintf("rw%d", RW_FIRST + i))
        .else
        .byte 0
        .endif
        .endrepeat
