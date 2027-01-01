; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The timing areas: CNT, the serial port and the interrupts, measured with one access placed to the cycle.  The timed
; code runs from RAM at $4000, because its operands are set for each measurement and the interrupt ones run without
; the KERNAL ROM.

        .setcpu "6502"
        .include "hw.inc"
        .include "timing.inc"

        .import slice, wcopy, set_type, late
        .importzp wsrc, wdst, wlen
        .import __SHOT_LOAD__, __SHOT_RUN__, __SHOT_SIZE__, __TLIST_LOAD__, __TLIST_SIZE__, __SLIST_LOAD__, __SLIST_SIZE__
        .import __MLIST_LOAD__, __MLIST_SIZE__

VIC_D012 = $D012
PORT     = $01                  ; the 6510's port: $37 the KERNAL ROM in, $35 out
RD_AT    = slice                ; a test's readings, what each should be, and whether it is graded
EX_AT    = slice + $100
GR_AT    = slice + $200
NONE     = $FF                  ; a cell's reading: no interrupt came,
EARLY    = $FE                  ; ... or it came before the read

; Working space in the zero page, in the readings' buffer.
wp       = <tbuf                 ; the list of measurements
v1       = <tbuf + 2             ; where a slide is entered
v2       = <tbuf + 4
v3       = <tbuf + 6
val      = <tbuf + 8             ; what the reading should be
grade    = <tbuf + 9
cfg      = <tbuf + 10
left     = <tbuf + 11
phase    = <tbuf + 12
delay    = <tbuf + 13
other    = <tbuf + 14            ; the other chip's page
sc       = <tbuf + 15            ; two writes: the flags the sender and the receiver showed, the first byte and the last
rc       = <tbuf + 16
fb       = <tbuf + 17
lb       = <tbuf + 18
src      = <tbuf + 15            ; interrupts: the source, the measurement and the cell
row      = <tbuf + 16
cel      = <tbuf + 17
actv     = <tbuf + 18            ; the timed access, and where it ends
aend     = <tbuf + 20
srcv     = <tbuf + 22            ; the source's start
aval     = <tbuf + 24            ; the mask written by a timed store
tt       = <tbuf + 25            ; the mask before the start
cf       = <tbuf + 26            ; not 0: the measurement ends with the interrupt
spsv     = <tbuf + 27
asv      = <tbuf + 28
xsv      = <tbuf + 29
ep       = <tbuf + 30            ; the expected cells
cv       = <tbuf + 32            ; a sweep's settings, CFG_LEN bytes
CFG_LEN  = 9
        .assert 32 + CFG_LEN <= 44, error, "the working space outgrows tbuf"

; An instruction on the chip under test (TC) or on the other (SC), whose page is set before it runs.
        .macro TC op, reg
        .local i
i:      op CIA1 + reg
        .pushseg
        .segment "TLIST"
        .addr i + 2
        .popseg
        .endmacro
        .macro SC op, reg
        .local i
i:      op CIA1 + reg
        .pushseg
        .segment "SLIST"
        .addr i + 2
        .popseg
        .endmacro
; A value for CRA, given the mains setting when the code is copied.
        .macro CRAV op, value
        .local i
i:      op #value
        .pushseg
        .segment "MLIST"
        .addr i + 1
        .popseg
        .endmacro
SL1 = 16
SL2 = 130
SL4 = 48
SL8 = 64
; A slide: entered n bytes before its last, it takes 2 + n cycles.
        .macro SLIDE n
        .res n - 2, $C9         ; CMP #$C9
        .byte $C5, $EA          ; CMP $EA, or a NOP from its second byte
        .endmacro
        .macro ENTER v, slide, n
        lda #<(slide + n - 1)
        sec
        sbc delay
        sta v
        lda #>(slide + n - 1)
        sbc #0
        sta v+1
        .endmacro

        .segment "TMJUMP"
        jmp tm_run

        .segment "TMCODE"
; Runs test `tid` on the chip in `chip`.
tm_run: lda #0
        sta tbi
        lda chip
        clc
        adc #>CIA1
        pha
        eor #>CIA1 ^ >CIA2
        sta other
        lda tid
        cmp #ID_CT
        beq @copy
        cmp #ID_IT
        bne :+
@copy:  jsr copy
:       pla
        ldx #<__TLIST_LOAD__
        ldy #>__TLIST_LOAD__
        sta left
        lda #<__TLIST_SIZE__
        jsr pages
        lda #1
        sta grade
        lda tid
        sec
        sbc #ID_CT
        asl a
        tax
        lda runs + 1,x
        pha
        lda runs,x
        pha
        rts
runs:   .addr t_sweep - 1, t_sweep - 1, t_sweep - 1, t_sweep - 1, t_two - 1, t_stop - 1, t_cells - 1, t_cells - 1, t_burst - 1
        .addr t_cells - 1, t_cells - 1, t_cells - 1, t_sweep - 1
        .assert (* - runs) / 2 = CT_TESTS + IT_TESTS && ID_IT = ID_CT + CT_TESTS, error, "a timing test has no code"

; Copies the timed code to RAM, with the mains setting in each value for CRA.
copy:   lda #<__SHOT_LOAD__
        sta wsrc
        lda #>__SHOT_LOAD__
        sta wsrc+1
        lda #<__SHOT_RUN__
        sta wdst
        lda #>__SHOT_RUN__
        sta wdst+1
        lda #<__SHOT_SIZE__
        sta wlen
        lda #>__SHOT_SIZE__
        sta wlen+1
        jsr wcopy
        ldx #0
@m:     lda __MLIST_LOAD__,x
        sta wdst
        lda __MLIST_LOAD__ + 1,x
        sta wdst+1
        ldy #0
        lda (wdst),y
        ora tod50
        sta (wdst),y
        inx
        inx
        cpx #<__MLIST_SIZE__
        bne @m
        rts
        .assert __MLIST_SIZE__ < 256 && __TLIST_SIZE__ < 256 && __SLIST_SIZE__ < 256, lderror, "a list is too long for its index"

; Stores `left` at each address of the list at X and Y, A bytes long.
pages:  sta wlen
        stx wsrc
        sty wsrc+1
        ldy #0
@l:     lda (wsrc),y
        sta wdst
        iny
        lda (wsrc),y
        sta wdst+1
        iny
        sty wlen+1
        ldy #0
        lda left
        sta (wdst),y
        ldy wlen+1
        cpy wlen
        bne @l
        rts
; Sets the other chip's page to A.
second: sta left
        ldx #<__SLIST_LOAD__
        ldy #>__SLIST_LOAD__
        lda #<__SLIST_SIZE__
        jmp pages

; Keeps the reading in A, which should be `val`.
put:    ldx tbi
        sta RD_AT,x
        lda val
        sta EX_AT,x
        lda grade
        sta GR_AT,x
        inc tbi
        rts

; A register read at a set delay.  The list has a setting, the phase and how many readings, then a delay and a value
; for each, and ends with $FF.
t_sweep:
        lda tid
        sec
        sbc #ID_CT
        tax
        lda sw_lo,x
        sta wp
        lda sw_hi,x
        sta wp+1
@rec:   jsr next
        cmp #$FF
        beq @r
        sta cfg
        asl a                   ; CFG_LEN bytes each
        asl a
        asl a
        clc
        adc cfg
        tax
        ldy #0
:       lda sw_cfg,x
        sta cv,y
        inx
        iny
        cpy #CFG_LEN
        bne :-
        jsr next
        sta phase
        jsr next
        sta cel
        jsr setting
@shot:  jsr next
        sta delay
        ENTER v2, slide2, SL2
        jsr next
        sta val
        lda cv
        and #CF_CLOCK
        bne :+
        jsr shot_sweep
        jmp :++
:       jsr shot_clock
:       jsr put
        dec cel
        bne @shot
        beq @rec
@r:     rts
next:   ldy #0
        lda (wp),y
        inc wp
        bne :+
        inc wp+1
:       rts

; Puts the settings in `cv` into the timed code.
setting:
        lda cv + 1
        sta rd_reg + 1
        lda cv + 2
        sta rd_mask + 1
        lda cv + 6
        sta sw_crb + 1
        lda cv + 7
        ora tod50
        sta sw_cra + 1
        lda cv + 8
        ora tod50
        sta sw_send + 1
        lda phase
        sta delay
        ENTER v1, slide1, SL1
        ENTER v3, slide3, SL1
        lda cv
        lsr a                   ; CF_OTHER
        lda other
        bcs :+
        eor #>CIA1 ^ >CIA2
:       jmp second
        .assert CF_OTHER = 1, error, "CF_OTHER is not the setting's lowest bit"

; Two writes to $0C, five ways at eight phases: the rises of CNT, both chips' flags, and the first and last byte
; received.
t_two:  lda other
        jsr second
        lda #0
        sta cfg
@way:   lda #0
        sta delay
        lda #8
        sta left
@ph:    ENTER v1, slide4, SL4
        ldx cfg
        lda tw_lat,x
        sta tw_latch + 1
        lda tw_lo,x
        sta v2
        lda tw_hi,x
        sta v2+1
        lda #0
        sta sc
        sta rc
        sta fb
        sta lb
        jsr shot_two
        pha                     ; the rises
        lda cfg
        asl a
        asl a
        tax
        lda tw_exp,x
        sta val
        pla
        jsr twput
        lda sc
        asl a
        asl a
        asl a
        asl a
        ora rc
        jsr twput
        lda fb
        jsr twput
        lda lb
        jsr twput
        ldx cfg
        lda delay
        clc
        adc tw_step,x
        sta delay
        dec left
        bne @ph
        inc cfg
        lda cfg
        cmp #5
        bne @way
        rts
; Keeps a reading, and gets the next expected value of this way.
twput:  jsr put
        lda tbi
        and #3
        sta val
        lda cfg
        asl a
        asl a
        ora val
        tax
        lda tw_exp,x
        sta val
        rts

; Timer A held as a byte goes out, three ways at up to twelve phases: $0D a cycle before the serial flag and as it
; comes, then CNT's count.
t_stop: lda other
        jsr second
        lda #0
        sta cfg
@way:   lda #0
        sta phase
@ph:    lda cfg                 ; the way's first delays are 12 apart
        asl a
        adc cfg
        asl a
        asl a
        adc phase
        tax
        lda st_first,x
        bmi @next               ; not measured
        sta cel
        ldx cfg
        lda st_cra,x
        ora tod50
        sta st_hold + 1
        lda phase
        ldy #ST_WRITE
        cpx #1
        bne :+
        tay                     ; the second way moves the write to $0C, the others the write to CRA
        lda #ST_HOLD
:       sty delay
        pha
        ENTER v1, slide5, SL1
        pla
        sta delay
        ENTER v2, slide6, SL1
        lda cel
        beq @at
        sec
        sbc #1
        jsr @shot
        lda #0
        jsr stput
@at:    lda cel
        jsr @shot
        lda #$08
        jsr stput
        lda xsv
        ldx #8
        stx val
        jsr put
@next:  inc phase
        lda phase
        cmp #12
        bne @ph
        inc cfg
        lda cfg
        cmp #3
        bne @way
        rts
@shot:  sta delay
        ENTER st_go + 1, slide7, SL1
        jmp shot_stop
; What the read should show is A.
stput:  sta val
        lda asv
        and #$08
        jmp put

; The interrupts.  One write starts each source in cycle 0, and each measurement has eight cells a cycle apart.
t_cells:
        lda set_type
        ldx chip
        beq :+
        lda set_type + 1
:       tay
        lda tid
        cmp #ID_CT + CT_LATE
        bne :+
        tya                     ; a PicoCIA is late here
        beq :+
        lda #0
        sta grade
:       lda tid                 ; where the measurements of this test are
        sec
        sbc #ID_CT
        tax
        lda cl_src,x
        sta src
        lda cl_rows,x
        sta wp
        lda #<tm_irq            ; the vectors in the RAM under the KERNAL
        sta $FFFE
        lda #>tm_irq
        sta $FFFF
        lda #<tm_nmi
        sta $FFFA
        lda #>tm_nmi
        sta $FFFB
@row:   ldx wp
        inc wp
        lda rowlist,x
        bmi @r
        sta row
        jsr expected
        lda #0
        sta cel
@cel:   ldy cel
        lda (ep),y
        sta val
        jsr onecell
        jsr race
        inc cel
        lda cel
        cmp #8
        bne @cel
        beq @row
@r:     rts

; Two reads of $0D, the first in the cycle Timer B runs out.  By the second some of the older 6526s have lost the flag
; and some have kept it (measured on five).  A PicoCIA loses it.  With Timer B counting Timer A only chips that lose
; it have been measured, so there it isn't graded.
race:   ldx val
        cpx #$80                ; the interrupt bit alone: no other reading is this
        bne @put
        ldx chip
        ldy set_type,x
        bne @put
        ldx src
        cpx #SRC_TB
        bne @info
        cmp #$82
        bne @put
        sta val
@put:   jmp put
@info:  dec grade
        jsr put
        inc grade
        rts

; `ep` := the row's eight expected cells: kind, socket, source, row.
expected:
        ldx chip
        lda late,x
        beq :+
        lda #2
:       ora chip                ; 0 to 3: 384 bytes each
        tax
        lda ex_lo,x
        sta ep
        lda ex_hi,x
        sta ep+1
        lda src                 ; 96 bytes a source, 8 a row
        asl a
        clc
        adc src
        asl a
        asl a
        adc row
        asl a
        asl a                   ; at most 47 * 4
        sta delay
        lda #0
        asl delay
        rol a
        adc ep+1
        sta ep+1
        lda delay
        clc
        adc ep
        sta ep
        bcc :+
        inc ep+1
:       rts

; A := the reading of cell `cel` of row `row` of source `src`.
onecell:
        ldx src
        lda t0tab,x             ; the source's first cycle, the row's shift, the cell, less the access's own cycles
        ldx row
        clc
        adc shtab,x
        clc
        adc cel
        sec
        sbc oftab,x
        sta delay
        lda #<(slide8 + SL8)
        sec
        sbc delay
        sta v1
        lda #>(slide8 + SL8)
        sbc #0
        sta v1+1
        lda citab,x
        sta cf
        lda chip
        beq :+
        lda #12
:       clc
        adc row
        asl a
        tay
        lda acts,y
        sta actv
        clc
        adc rltab,x
        sta aend
        lda acts + 1,y
        sta actv+1
        adc #0
        sta aend+1
        lda chip
        asl a
        asl a
        ora src
        asl a
        tay
        lda srcs,y
        sta srcv
        lda srcs + 1,y
        sta srcv+1
        ldy src
        lda avtab,x
        beq @av
        bmi @set
        lda smtab,y
        bne @av
@set:   lda smtab,y
        ora #$80
@av:    sta aval
        lda mktab,x             ; $80: the mask bit is set before the start
        beq :+
        ora smtab,y
:       sta tt
        jmp shot_cell

; Bytes from the other chip as fast as a program can take them, while the receiver's timers count.  The reading is how
; many came wrong: none on a 6526 of either kind.
t_burst:
        lda other
        jsr second
        lda #0
        sta val
        jsr burst
        jmp put

        .segment "TMDATA"
        SWEEP_TABLES
        STOP_TABLES
        TWO_TABLES
        CELL_TABLES
tw_lat: .byte 3, 20, 3, 20, 20
tw_step: .byte 1, 6, 1, 6, 6
tw_lo:  .lobytes two_inc, two_inc, two_sta, two_sta, two_mid
tw_hi:  .hibytes two_inc, two_inc, two_sta, two_sta, two_mid
st_cra: .byte $61, $61, $40     ; on CNT, on CNT, stopped
ST_WRITE = 5
ST_HOLD  = 4

; By test: the source, and its rows in `rowlist`.
cl_src = * - CT_CELLS
        .byte 3, 3, 0, 0, 1, 2
cl_rows = * - CT_CELLS
        .byte RL_SERIAL, RL_LATE, 0, 0, 0, 0
        .assert ID_IT - ID_CT = CT_CELLS + 3, error, "the interrupt tests' tables are out of step"
; By row, R D P L X Y M N S C E K (test/cartridge/tables/timing/README.md).
rowlist: .byte 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, NONE
RL_SERIAL = * - rowlist
        .byte 0, 1, 2, 3, 8, 9, 10, 11, NONE
RL_LATE = * - rowlist
        .byte 4, 5, 6, 7, NONE
shtab:  .byte 0, 0, 0, <-20, 0, 0, 0, 0, 0, 0, 0, 0
oftab:  .byte 15, 18, 15, 10, 15, 15, 15, 15, 15, 15, 15, 15
avtab:  .byte 0, 0, 0, 0, 0, 0, $80, $80, $80, 1, 1, 1
mktab:  .byte $80, $80, $80, $80, $80, $80, 0, 0, 0, $80, $80, $80
citab:  .byte 0, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 0
rltab:  .byte 3, 5, 6, 0, 0, 0, 0, 0, 6, 0, 0, 6        ; from the access to its last read
; By source: Timer A, Timer B, Timer B counting Timer A, the serial port.
SRC_TB = 1
smtab:  .byte $01, $02, $02, $08
t0tab:  .byte 30, 30, 34, 59
acts:   .addr r1, d1, p1, l1, x1, y1, m1, n1, s1, m1, n1, s1
        .addr r2, d2, p2, l2, x2, y2, m2, n2, s2, m2, n2, s2
srcs:   .addr a1, b1, c1, o1, a2, b2, c2, o2

        .segment "SHOT"
; Returns with 430 cycles or more before the next badline.
gate:   lda VIC_D012
        and #7
        cmp #3
        bne gate
:       lda VIC_D012
        and #7
        cmp #3
        beq :-
        rts

; Stops both chips' timers, and leaves no interrupt or flag.
quiet:  lda tod50
        sta CIA1 + CRA
        sta CIA2 + CRA
        lda #0
        sta CIA1 + CRB
        sta CIA2 + CRB
        lda #$7F
        sta CIA1 + ICR
        sta CIA2 + ICR
        lda CIA1 + ICR
        lda CIA2 + ICR
        rts

; Sets the sender's Timer A, then the chip under test's two.
latches:
        jsr gate
        jsr quiet
        ldx #0
        lda cv + 3
        SC sta, TALO
        SC stx, TAHI
        lda cv + 4
        TC sta, TALO
        TC stx, TAHI
        lda cv + 5
        TC sta, TBLO
        TC stx, TBHI
        rts

; Sends a byte and reads one register of the chip under test, 11 cycles and the delay after the write to $0C.  The
; chip's own Timer A starts 13 cycles and the phase before the sender's.
shot_sweep:
        jsr latches
sw_crb: lda #0
        TC sta, CRB
sw_cra: lda #0
        TC sta, CRA
        jmp (v1)
slide1: SLIDE SL1
sw_send: lda #0
        SC sta, CRA
        lda #$A5
        SC sta, SDR
        jmp (v2)
; The same with the write to $0C 13 cycles and the phase after Timer A's start.
shot_clock:
        jsr latches
        lda #$31
        TC sta, CRB
        nop
        nop
        nop
        nop
        CRAV lda, $51
        TC sta, CRA
        jmp (v3)
slide3: SLIDE SL1
        lda #$A5
        TC sta, SDR
        jmp (v2)
slide2: SLIDE SL2
rd_reg: lda CIA1
        .pushseg
        .segment "TLIST"
        .addr rd_reg + 2
        .popseg
rd_mask: and #0
        tay
        ldx #24                 ; the byte ends
:       dex
        bne :-
        jsr quiet
        tya
        rts

; Two writes to $0C, Timer A's phase set by the slide.  A is the rises of CNT.
shot_two:
        jsr quiet
        ldx #0
tw_latch: lda #0
        TC sta, TALO
        TC stx, TAHI
        lda #$FF
        SC sta, TBLO
        SC sta, TBHI
        CRAV lda, $51
        TC sta, CRA
        lda #$0F                ; a byte first, so that the shifter is empty and $0C reads $0F
        TC sta, SDR
        ldx #90
:       dex
        bne :-
        lda #$31
        SC sta, CRB
        lda CIA1 + ICR
        lda CIA2 + ICR
        jsr gate
        ldx #48
        CRAV lda, $51
        TC sta, CRA
        jmp (v1)
slide4: SLIDE SL4
        jmp (v2)
two_inc: TC inc, SDR
        jmp two_poll
two_sta: lda #$0F
        ldy #$10
        TC sta, SDR
        TC sty, SDR
        jmp two_poll
two_mid: lda #$5A
        TC sta, SDR
        ldy #30
:       dey
        bne :-
        TC inc, SDR
two_poll:
        TC lda, ICR
        and #8
        beq :+
        inc sc
:       SC lda, ICR
        and #8
        beq two_next
        SC lda, SDR
        ldy rc
        bne :+
        sta fb
:       sta lb
        inc rc
two_next:
        dex
        bne two_poll
        lda #$FF
        sec
        SC sbc, TBLO
        pha
        jsr quiet
        pla
        rts

; A byte at latch 5, Timer A held 73 cycles into it, or stopped, for 65 cycles, and $0D read.  `asv` is the read and
; `xsv` what Timer B counted on CNT.
shot_stop:
        jsr gate
        jsr quiet
        ldx #0
        lda #5
        TC sta, TALO
        TC stx, TAHI
        dex
        TC stx, TBLO
        TC stx, TBHI
        lda #$31
        TC sta, CRB
        nop
        nop
        nop
        CRAV lda, $51
        TC sta, CRA
        jmp (v1)
slide5: SLIDE SL1
        lda #$A5
        TC sta, SDR
        jmp (v2)
slide6: SLIDE SL1
        .res 30, $EA            ; 60 cycles
st_hold: lda #0
        TC sta, CRA
        jmp st_wait
st_wait: ldy #11
:       dey
        bne :-
        .assert >* = >:-, error, "the wait crosses a page"
        CRAV lda, $41
        TC sta, CRA
st_go:  jmp slide7
slide7: SLIDE SL1
        TC lda, ICR
        sta asv
        ldx #24
:       dex
        bne :-
        lda #$FF
        sec
        TC sbc, TBLO
        sta xsv
        jmp quiet

; One cell.  The other chip's Timer A starts 4 cycles before the source, and says when the interrupt was taken.
shot_cell:
        tsx
        stx spsv
        jsr gate
        lda #$35
        sta PORT
        lda chip
        bne @u2
        lda tt
        sta CIA1 + ICR
        lda CIA1 + ICR
        lda cf
        beq :+
        cli
:       jmp (srcv)
@u2:    lda tt
        sta CIA2 + ICR
        lda CIA2 + ICR
        jmp (srcv)

cell_none:
        lda #NONE
        .byte $2C               ; BIT abs: skips the next instruction
cell_early:
        lda #EARLY
cell_end:
        sei
        ldx spsv
        txs
        pha
        ldx #8                  ; a byte ends
:       dex
        bne :-
        jsr quiet
        lda #$37
        sta PORT
        pla
        rts

; Two reads in successive cycles are a read-modify-write's: the second value's bit 7, and whether the rest is 0.
twin:   php
        pla
        and #$03
        jmp cell_end

tm_irq: sta asv
        lda CIA2 + TALO
        jmp taken
tm_nmi: sta asv
        lda CIA1 + TALO
taken:  stx xsv
        ldx cf
        beq :+
        eor #$FF
        jmp cell_end
; A row that only reads.  If the return address says its read is over, it goes on.
:       tsx
        lda $0102,x
        cmp aend
        bne :+
        lda $0103,x
        cmp aend+1
        beq @on
:       lda $0102,x
        cmp #<cell_end
        lda $0103,x
        sbc #>cell_end
        bcc cell_early
        lda $0102,x
        cmp #<tm_irq
        lda $0103,x
        sbc #>tm_irq
        bcs cell_early
@on:    ldx xsv
        lda asv
        rti

slide8: .res SL8 - 2, $C9
        .byte $C5, $EA
        jmp (actv)
sled0:  .res 70, $EA
        jmp cell_none
sled1:  bit $EA
        .res 70, $EA
        jmp cell_none
; The timed accesses and the starts.  STY starts the clock and STX is the source's write.
        .macro CLOCK O
        lda #$FF
        sta O + TALO
        sta O + TAHI
        CRAV lda, $10
        sta O + CRA
        CRAV ldy, $01
        lda aval
        .endmacro
        .macro CHIPCODE C, O, r_, d_, p_, l_, x_, y_, m_, n_, s_, a_, b_, c_, o_
r_:     lda C + ICR
        jmp cell_end
d_:     ldx #0
        asl C + ICR,x
        jmp twin
p_:     lda C + ICR
        lda C + ICR
        jmp cell_end
l_:     jmp sled0
x_:     lda C + ICR
        jmp sled0
y_:     lda C + ICR
        jmp sled1
m_:     sta C + ICR
        jmp sled0
n_:     sta C + ICR
        jmp sled1
s_:     sta C + ICR
        lda C + ICR
        jmp cell_end
; Timer A, one-shot
a_:     lda #32
        sta C + TALO
        lda #0
        sta C + TAHI
        CRAV lda, $10
        sta C + CRA
        CLOCK O
        CRAV ldx, $09
        sty O + CRA
        stx C + CRA
        jmp (v1)
; Timer B, one-shot
b_:     lda #32
        sta C + TBLO
        lda #0
        sta C + TBHI
        lda #$10
        sta C + CRB
        CLOCK O
        ldx #$09
        sty O + CRA
        stx C + CRB
        jmp (v1)
; Timer B, one-shot, counting Timer A
c_:     lda #5
        sta C + TALO
        sta C + TBLO
        lda #0
        sta C + TAHI
        sta C + TBHI
        CRAV lda, $10
        sta C + CRA
        lda #$10
        sta C + CRB
        lda #$49
        sta C + CRB
        CLOCK O
        CRAV ldx, $01
        sty O + CRA
        stx C + CRA
        jmp (v1)
; A byte sent
o_:     lda #3
        sta C + TALO
        lda #0
        sta C + TAHI
        CRAV lda, $51
        sta C + CRA
        lda C + ICR
        CLOCK O
        ldx #$A5
        sty O + CRA
        stx C + SDR
        jmp (v1)
        .endmacro
        CHIPCODE CIA1, CIA2, r1, d1, p1, l1, x1, y1, m1, n1, s1, a1, b1, c1, o1
        CHIPCODE CIA2, CIA1, r2, d2, p2, l2, x2, y2, m2, n2, s2, a2, b2, c2, o2

; Sends 512 bytes, one every 161 cycles, each the last one's inverse so that a byte that never came shows.  A := how
; many came wrong, 255 at most.
burst:  jsr quiet
        ldx #0
        stx sc
        stx rc
        lda #3
        SC sta, TALO
        SC stx, TAHI
        dex
        TC stx, TALO
        TC stx, TAHI
        TC stx, TBLO
        TC stx, TBHI
        CRAV lda, $33           ; Timer A on CNT and PB6, Timer B on the clock and PB7
        TC sta, CRA
        lda #$13
        TC sta, CRB
        lda #2
        sta fb
        lda #$A5
        sta lb
burst_l:
        CRAV ldy, $51
        lda lb
        SC sty, CRA
        nop
        nop
        SC sta, SDR
        ldx #22
:       dex
        bne :-
        TC lda, PRB
        TC lda, SDR
        cmp lb
        beq :+
        inc sc
        bne :+
        dec sc
:       lda lb
        eor #$FF
        sta lb
        bit sc
        inc rc
        bne burst_l
        dec fb
        bne burst_l
        jsr quiet
        lda sc
        rts

