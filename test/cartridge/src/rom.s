; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Bank 0: start-up, the RAM check, the run loop and the grading of every reading against what a 6526 gave.  It starts
; in Ultimax mode with no KERNAL, so the vectors are its own.  Interrupts stay masked, and an NMI that comes unasked
; is counted as spurious.

        .setcpu "6502"
        .include "hw.inc"
        .include "layout.inc"
        .include "screen.inc"
        .include "ih.inc"
        .include "ui.inc"

        .export report, skipn
        .export mains
        .export abad, lf
        .exportzp seqi, ar, rdv, rexp
        .import win_init, w_font, w_slice, w_call, slice, sbits, nmi_win, tod_flush
        .export judge, tindex
        .import ct_run, it_run, unlike

VIC_D011 = $D011
VIC_D012 = $D012
VIC_D015 = $D015
VIC_D016 = $D016
VIC_D018 = $D018
VIC_D019 = $D019
VIC_D01A = $D01A
VIC_D020 = $D020
VIC_D021 = $D021
SID      = $D400
SCREEN   = $0400
COLOUR   = $D800

        .zeropage
pfi:    .res 1          ; by po_rflush
pfs:    .res 1
pfn:    .res 1
pfq:    .res 1
pfx:    .res 1
bp:     .res 2          ; the BCD number being counted
ar:     .res 1          ; the area being run, by its number
seqi:   .res 1          ; its place in the order they run and are shown in
runp:   .res 2
tp:     .res 2
rdv:    .res 1          ; the value just read
rexp:   .res 1
rbase:  .res 2          ; the area's first reading
off:    .res 2
a_bad:  .res 1          ; a graded reading was wrong
a_ok:   .res 1          ; ... or right
crashed: .res 1         ; $80 once the crash line is shown
cr_p:   .res 1          ; what a BRK stacked
cr_pc:  .res 2
cr_s:   .res 1          ; the stack pointer before it
cnt:    .res 2
frames: .res 1
ticks:  .res 1
lastt:  .res 1
prevhi: .res 1
maxlo:  .res 1
lp:     .res 2          ; the list entry being read or written
li:     .res 1

        .bss
; Cleared when a run starts.
run_from:
passcnt: .res 1         ; passes ended
failpass: .res 1        ; ... with a bad reading
pass_bad: .res 1
astate: .res 2 * AREAS
abad:   .res 2 * AREAS  ; the passes an area was bad in
spur_irq: .res 2        ; BCD
spur_nmi: .res 2
logn:   .res 1
lmore:  .res 2          ; BCD: failures the list had no room for
lf_valid: .res 1
RUN_LEN = * - run_from
lf:     .res LOGENT     ; the latest failure, as a list entry
ridxsave: .res 4
goal:   .res 1          ; the passes to run
only:   .res 1
uact:   .res 1
palflag: .res 1         ; 1 for PAL
mains:  .res 1          ; 50, 60 or 0 for not detected
plugs:  .res 1          ; the plugs found at start-up
; Each socket's chip, as pico.s finds it.  0 is neither, or no PicoCIA.
is_type: .res 2         ; the timing it shows
set_type: .res 2        ; the timing a PicoCIA is set to
set_led: .res 2         ; its LED's setting
late:   .res 2          ; not 0: graded as the newer 6526
ungraded: .res 1        ; not 0: a PicoCIA is known to miss it

; A byte for each test and chip, at 2 * ID + chip.
        .segment "BSS2"
ttest:  .res 2 * IDS    ; cleared when a run starts
tnow:   .res 2 * IDS    ; cleared when a pass starts
off_run: .res OFFLEN
        .export off_run

        .segment "LOGBSS"
logbuf: .res LOGENT * LOGMAX

; The RAM check uses no RAM and no stack.  A fault stops it with the border in the colour of its 1K block, because the
; screen is in the RAM under test.
        .macro RAMFILL value
        lda #value
        .repeat 16, p
        .if p = 0
        ldx #2          ; $00 and $01 are the 6510's port
        .else
        ldx #0
        .endif
:       sta p * 256,x
        inx
        bne :-
        .endrepeat
        .endmacro

        .macro RAMCHECK value
        .repeat 16, p
        .if p = 0
        ldx #2
        .else
        ldx #0
        .endif
:       lda p * 256,x
        cmp #value
        beq :+
        ldy #(2 + p / 4)
        jmp ramfail
:       inx
        bne :--
        .endrepeat
        .endmacro

; Every cell has its own value in its page and every page its own pattern, so a shorted address line shows.
        .macro RAMFILLADDR
        .repeat 16, p
        .if p = 0
        ldx #2
        .else
        ldx #0
        .endif
:       txa
        eor #(p * $11)
        sta p * 256,x
        inx
        bne :-
        .endrepeat
        .endmacro

        .macro RAMCHECKADDR
        .repeat 16, p
        .if p = 0
        ldx #2
        .else
        ldx #0
        .endif
:       txa
        eor #(p * $11)
        cmp p * 256,x
        beq :+
        ldy #(2 + p / 4)
        jmp ramfail
:       inx
        bne :--
        .endrepeat
        .endmacro

        .macro UI entry
        ldx #entry
        lda #UI_BANK
        jsr w_call
        .endmacro

        .segment "STARTUP"
reset:  sei
        cld
        lda #$37                ; the 6510's port: the data goes in before the direction, so that
        sta $01                 ; the cassette motor stays off, and WRITE stays an input
        lda #$27
        sta $00
        RAMFILL $55
        RAMCHECK $55
        RAMFILL $AA
        RAMCHECK $AA
        RAMFILLADDR
        RAMCHECKADDR
        jmp start

ramfail:
        sty VIC_D020
        jmp *

        .segment "RCODE"
start:  ldx #$FF
        txs
        lda #0
        ldx #2
:       sta $00,x
        inx
        bne :-
:       sta $0200,x
        sta $0300,x
        sta $0800,x
        sta $0900,x
        inx
        bne :-
        jsr rs_snap             ; before anything here writes to a CIA
        jsr win_init            ; after the RAM check, which overwrites it
        jsr w_font
        jsr hw_init
        ldx #0                  ; the RAM check's pattern off the screen
        lda #' '
:       sta $0400,x
        sta $0500,x
        sta $0600,x
        sta $0700,x
        inx
        bne :-
        jsr detect_video
        jsr detect_mains
        ldx #B2_PLUGS
        lda #TOD_BANK
        jsr w_call
        jsr tod_set_both
        ldx #B2_PARK             ; both alarms parked before any area reads an ICR
        lda #TOD_BANK
        jsr w_call
        lda #1                  ; everything once, unless a key asks for the menu
        sta goal
        lda #ALL_AREAS
        sta only
        UI UI_START
        jmp run_loop

; No sprites, no interrupts, and the VIC in bank 0.
hw_init:
        lda #0
        sta VIC_D015
        sta VIC_D01A
        lda #$FF
        sta VIC_D019
        lda #$1B
        sta VIC_D011
        lda #$08
        sta VIC_D016
        lda #$18                ; screen at $0400, characters at $2000
        sta VIC_D018
        lda #BLACK
        sta VIC_D020
        sta VIC_D021
        ldx #$18
        lda #0
:       sta SID,x
        dex
        bpl :-
        lda #$7F
        sta CIA1+ICR
        sta CIA2+ICR
        lda CIA1+ICR
        lda CIA2+ICR
        lda #<CIA2
        sta cia
        lda #>CIA2
        sta cia+1
        lda #1
        sta chip
        jsr chip_idle
        lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        lda #0
        sta chip
        jmp chip_idle

; The highest raster line is 311 on PAL and 262 on NTSC, so a low byte past 31 with bit 8 set is PAL.
detect_video:
        lda #0
        sta maxlo
        sta cnt
        sta cnt+1
@l:     lda VIC_D011
        bpl @n
        lda VIC_D012
        cmp maxlo
        bcc @n
        sta maxlo
@n:     inc cnt
        bne @l
        inc cnt+1
        lda cnt+1
        cmp #24
        bne @l
        lda #0
        sta palflag
        lda maxlo
        cmp #32
        bcc @d
        inc palflag
@d:     rts

; The mains rate, from the frames ten tenths take with TODIN at 60 Hz: 50 or 60 on PAL, 60 or 72 on NTSC, for 60 or 50
; Hz mains.  No tick in time leaves it undetected.
detect_mains:
        lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        lda #0
        sta chip
        sta tod50
        sta mains
        ldy #CRA
        sta (cia),y
        ldy #CRB
        sta (cia),y
        jsr tod_write_clock
        lda #0
        sta ticks
        sta frames
        sta cnt
        sta cnt+1
        sta prevhi
        ldy #TOD10
        lda (cia),y
        and #$0F
        sta lastt
@l:     lda VIC_D011
        and #$80
        tax
        lda prevhi
        beq @nf
        txa
        bne @nf
        lda ticks               ; a frame has ended
        beq @nf
        inc frames
@nf:    stx prevhi
        ldy #TOD10
        lda (cia),y
        and #$0F
        cmp lastt
        beq @nt
        sta lastt
        inc ticks
        lda ticks
        cmp #1
        bne @n1
        lda #0
        sta frames
@n1:    lda ticks
        cmp #11
        beq @done
@nt:    inc cnt
        bne @l
        inc cnt+1
        lda cnt+1
        cmp #$C0
        bne @l
        rts                     ; no tick in time
@done:  lda #60
        ldx palflag
        beq @ntsc
        ldy frames
        cpy #56
        bcc @set
        lda #50
        bne @set
@ntsc:  ldy frames
        cpy #66
        bcc @set
        lda #50
@set:   sta mains
        cmp #50
        bne @r
        lda #$80
        sta tod50
@r:     rts

; Starts U1's clock at 12:00:00.0 AM and U2's at PM.  The hours stop the clock and the tenths start it (datasheet,
; "Time of Day Clock").  A write of hour 12 comes out with the other half of the day (measured on 6526s), so each is
; written as the opposite.
tod_write_clock:
        ldy #CRB
        lda #0
        sta (cia),y
        ldy #TODHR
        lda cia+1               ; $92 for U1, $12 for U2
        eor #1
        lsr a
        lda #$24
        ror a
        sta (cia),y
        lda #0
        ldy #TODMIN
        sta (cia),y
        ldy #TODSEC
        sta (cia),y
        ldy #TOD10
        sta (cia),y
        rts

tod_set_both:
        lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        jsr @one
        lda #<CIA2
        sta cia
        lda #>CIA2
        sta cia+1
@one:   ldy #CRA
        lda tod50
        sta (cia),y
        jmp tod_write_clock

; Adds 1 to the X bytes of BCD at bp.
bcd_inc:
        sed
        sec
        ldy #0
:       lda (bp),y
        adc #0
        sta (bp),y
        iny
        dex
        bne :-
        cld
        rts

        .macro BP addr
        lda #<(addr)
        sta bp
        lda #>(addr)
        sta bp+1
        .endmacro


; Grades the reading in A.  Its entry in the slice is its place in the chip's stream less the area's first.  A reading
; the table doesn't grade is INFO, never a pass.
report: sta rdv
        jsr gstep
        beq @info
        lda tinfo               ; not 0: the test leaves this one ungraded
        bne @info
        jsr judge
        jmp @next
@info: jsr tindex
        lda tnow,x
        ora #T_SEEN
        sta tnow,x
@next:  inc ridx
        bne :+
        inc ridx+1
:       inc tcase
        rts
; Grades `rdv` against `rexp`.
judge:  lda rexp
        cmp rdv
        beq @ok
        ldy tband               ; not 0: within one either way is right
        beq @bad
        sec
        sbc rdv
        cmp #1
        beq @ok
        cmp #$FF
        beq @ok
@bad:   jsr is_variant          ; the race's other side is as right
        bne @ok
        lda #1
        sta a_bad
        jsr tindex
        lda tnow,x
        bmi :+
        ora #T_BADNOW
        sta tnow,x
        inc ttest,x
:       jsr log_add
        jmp @ran
@ok:    lda #1
        sta a_ok
@ran:   jsr tindex
        lda ttest,x
        ora #T_RAN
        sta ttest,x
        rts

tindex: lda tid
        asl a
        ora chip
        tax
        rts

; A := 1 and `rexp` := the value if the table grades reading `ridx`, else A := 0.
gstep:  sec
        lda ridx
        sbc rbase
        sta off
        lda ridx+1
        sbc rbase+1
        sta off+1
        cmp slice+1
        bcc @in
        bne @none
        lda off
        cmp slice
        bcs @none
@in:    lda off+1               ; the graded bit
        sta tp+1
        lda off
        and #7
        tax
        lda off
        lsr tp+1
        ror a
        lsr tp+1
        ror a
        lsr tp+1
        ror a
        clc
        adc sbits
        sta tp
        lda tp+1
        adc sbits+1
        sta tp+1
        ldy #0
        lda (tp),y
        and bitmask,x
        beq @none
        clc                     ; the value
        lda off
        adc #<(slice + 2)
        sta tp
        lda off+1
        adc #>(slice + 2)
        sta tp+1
        lda (tp),y
        sta rexp
        lda #1
        rts
@none:  lda #0
        rts

; A := 1 if the reading is the other side of a Timer B flag race: its test and case are in `vtab`, and it and the
; table's value are the pair.  An entry's third byte pairs with $23, and where that is $01 it pairs with $31 too.
is_variant:
        ldx #0
@l:     lda vtab,x
        cmp tid
        bne @n
        lda vtab + 1,x
        cmp tcase
        bne @n
        ldy vtab + 2,x
        lda rexp
        cmp #$23
        beq @u1
        cpy #$01
        bne @alt
        cmp #$31
        beq @u1
        cmp #$01
        beq @u2
        bne @no
@alt:   cpy rexp
        beq @u2
        bne @no
@u1:    cpy rdv
        beq @yes
        bne @no
@u2:    lda rdv
        cmp #$23
        beq @yes
@no:    lda #0
        rts
@n:     inx
        inx
        inx
        cpx #VARIANTS * 3
        bne @l
        lda #0
        rts
@yes:   lda #1
        rts

; Passes over the A readings that this chip or its plugs can't give.
skipn:  tax
        beq @r
@l:     inc ridx
        bne :+
        inc ridx+1
:       inc tcase
        dex
        bne @l
@r:     rts

; Puts the bad reading in the list once, however many passes it fails in, or counts it in `lmore` when the list is
; full.
log_add:
        lda chip                ; the socket in bit 7, the test below
        beq :+
        lda #$80
:       ora tid
        sta lf
        lda tcase
        sta lf+1
        lda rdv
        sta lf+2
        lda rexp
        sta lf+3
        ldx passcnt             ; counted from 1
        inx
        stx lf+4
        lda #1
        sta lf_valid
        lda #<logbuf
        sta lp
        lda #>logbuf
        sta lp+1
        lda #0
        sta li
@dup:   lda li
        cmp logn
        beq @new
        ldy #0
        lda (lp),y
        cmp lf
        bne @nx
        iny
        lda (lp),y
        cmp lf+1
        beq @r
@nx:    inc li
        lda lp
        clc
        adc #LOGENT
        sta lp
        bcc @dup
        inc lp+1
        bne @dup
@new:   cmp #LOGMAX
        bcc @room
        BP lmore
        ldx #2
        jmp bcd_inc
@room:  ldy #LOGENT - 1
:       lda lf,y
        sta (lp),y
        dey
        bpl :-
        inc logn
@r:     rts

; Runs `goal` passes of every area, or of the one in `only`.  The keys are read only between two areas, so no timed
; sequence has a keyboard scan in it.
run_loop:
        lda #0
        tax
:       sta run_from,x
        inx
        cpx #RUN_LEN
        bne :-
        ldx #2 * IDS
:       sta ttest - 1,x
        dex
        bne :-
        UI UI_PAGE
@pass:  lda #0
        sta pass_bad
        sta seqi
        ldx #3
:       sta ridxsave,x
        dex
        bpl :-
        ldx #2 * IDS
:       sta tnow - 1,x
        dex
        bne :-
@area:  lda only
        bmi @do
        cmp seqi
        bne @skip
@do:    ldx seqi
        lda area_seq,x
        sta ar
        asl a
        tay
        lda area_run,y
        sta runp
        lda area_run + 1,y
        sta runp+1
        lda #S_RUN
        sta astate,x
        sta astate + AREAS,x
        UI UI_AREA
        lda #0
        sta chip
@chip:  jsr run_chip
        inc chip
        lda chip
        cmp #2
        bne @chip
        UI UI_AREA
        UI UI_POLL
        lda uact
        bne @stop
@skip:  inc seqi
        lda seqi
        cmp #AREAS
        bne @area
        inc passcnt
        jsr pass_end
        lda passcnt
        cmp goal
        bne @pass
        beq @wait
@stop:  pha
        jsr pass_end            ; stopped inside a pass, which counts only if it was bad
        pla
        cmp #ACT_MENU
        beq @menu
@wait:  UI UI_END
        lda uact
        beq @again
@menu:  UI UI_MENU
@again: jmp run_loop
pass_end:
        lda pass_bad
        beq :+
        inc failpass
:       jsr nmi_fold
        UI UI_COUNTS
        rts

; Runs one area on one chip.
run_chip:
        ldx chip
        lda cia_lo,x
        sta cia
        lda cia_hi,x
        sta cia+1
        lda chip
        asl a
        tax
        lda ridxsave,x
        sta ridx
        lda ridxsave + 1,x
        sta ridx+1
        sta rbase+1
        lda ridx
        sta rbase
        lda ar
        asl a
        ora chip
        jsr w_slice
        clc                     ; the graded bits, after the count and the values
        lda slice
        adc #<(slice + 2)
        sta sbits
        lda slice+1
        adc #>(slice + 2)
        sta sbits+1
        UI UI_LATE
        lda #0
        sta a_bad
        sta a_ok
        jsr call_runner
        lda chip
        asl a
        tax
        lda ridx
        sta ridxsave,x
        lda ridx+1
        sta ridxsave + 1,x
        ldx seqi
        lda chip
        beq :+
        txa
        clc
        adc #AREAS
        tax
:       lda a_bad
        beq :+
        sta pass_bad
        inc abad,x
:       lda #S_OK
        ldy a_ok
        bne @set
        lda #S_INFO
@set:   sta astate,x
        rts

call_runner:
        jmp (runp)

; PB3 reads all of port B, and on CIA2 the user-port plug joins its low bits to PB4 to PB7.  Without it they float, so
; its 14 readings are passed over.
pb_run: jsr pb1
        jsr pb2
        lda chip
        beq @go
        lda plugs
        and #1
        bne @go
        lda #ID_PB3
        sta tid
        lda #0
        sta tcase
        lda #14
        jmp skipn
@go:    jmp pb3

; These areas run from code bank 2, and `tod_flush` hands their readings to `report`.
        .segment "TRUN"
td_run: ldx #B2_TD
        lda #TOD_BANK
        jsr w_call
        ldx #0
        jmp tod_flush
al_run: ldx #B2_AL
        lda #TOD_BANK
        jsr w_call
        ldx #TOD_AL_RLE
        jmp tod_flush
sp_run: lda plugs               ; the user-port plug
        and #1
        bne @go
        lda #ID_SP
        clc
        adc chip
        sta tid
        lda #0
        sta tcase
        lda #AREA_RD_10
        jmp skipn
@go:    ldx #B2_SPA
        lda #TOD_BANK
        jsr w_call
        ldx #SP_RLE_A
        jsr tod_flush
        ldx #B2_SPB
        lda #TOD_BANK
        jsr w_call
        ldx #SP_RLE_B
        jmp tod_flush
po_run: ldx #B2_POA
        lda #TOD_BANK
        jsr w_call
        ldx chip
        lda po_ra,x
        jsr po_rflush
        lda chip                ; without the plug PO5's read-modify-write would write U2's
        beq @b                  ; PB0 to PB3 back as their pins read
        lda plugs
        and #PLUG_USER
        beq @nb
@b:     ldx #B2_POB
        lda #TOD_BANK
        jsr w_call
@nb:    ldx chip
        lda po_rb,x
        jmp po_rflush
        .segment "PGRADE"
; Hands the ports area's readings in tbuf to `report`, and passes over those that need a plug that isn't fitted.  A is
; where this part's table starts.  An entry is the test, with SKIP if this chip doesn't run it, its readings and the
; plugs it needs.
po_rflush:
        tax
        lda #0
        sta pfi
        sta tinfo
@e:     lda po_rtab,x
        beq @r
        sta pfs
        and #<~SKIP
        cmp tid                 ; the same test goes on
        beq :+
        sta tid
        lda #0
        sta tcase
:       lda po_rtab + 1,x
        sta pfn
        lda po_rtab + 2,x
        sta pfq
        inx
        inx
        inx
        stx pfx
        lda pfs
        bmi @skip               ; nothing in tbuf
        lda plugs
        and pfq
        cmp pfq
        beq @rd
        lda pfi                 ; a plug is missing
        clc
        adc pfn
        sta pfi
@skip:  lda pfn
        jsr skipn
        ldx pfx
        jmp @e
@rd:    ldx pfi
        lda tbuf,x
        inc pfi
        jsr report
        dec pfn
        bne @rd
        ldx pfx
        jmp @e
@r:     rts

; By part and chip, in the order po.s takes them.
po_rtab:
PR_A0 = * - po_rtab
        .byte ID_PO, 16, 0, ID_PO + SKIP, 1, 0, ID_PO + 1 + SKIP, 9, 0, 0
PR_A1 = * - po_rtab
        .byte ID_PO + SKIP, 8, 0, ID_PO, 8, PLUG_USER, ID_PO, 1, PLUG_USER | PLUG_SER, ID_PO + 1, 9, PLUG_USER, 0
PR_B0 = * - po_rtab
        .byte ID_PO + 2, 16, PLUG_KEYB | PLUG_CASS, ID_PO + 6, 16, PLUG_KEYB | PLUG_CTRL, ID_PO + 7, 3, PLUG_CASS
        .byte ID_PO + 3 + SKIP, 5, 0, ID_PO + 4 + SKIP, 6, 0, ID_PO + 5 + SKIP, 10, 0, 0
PR_B1 = * - po_rtab
        .byte ID_PO + 2 + SKIP, 16, 0, ID_PO + 6 + SKIP, 16, 0, ID_PO + 7 + SKIP, 3, 0
        .byte ID_PO + 3, 5, PLUG_SER | PLUG_USER, ID_PO + 4, 6, PLUG_USER, ID_PO + 5, 10, PLUG_USER, 0
po_ra:  .byte PR_A0, PR_A1
po_rb:  .byte PR_B0, PR_B1

        .segment "INTS"
; A branch taken across a page costs a cycle, and a timed interrupt comes through here.
irq:    IH_ENTRY
@spur:  .assert >irq = >@spur, error, "an interrupt entry's branches cross a page"
        jmp spur_irq_entry
nmi:    IH_ENTRY
@spur:  .assert >nmi = >@spur, error, "an interrupt entry's branches cross a page"
        jmp spur_nmi_entry

        .segment "XCODE"
        .macro SPURIOUS total, isirq
        bit crashed             ; after a crash, only back to the halt
        bpl @go
        rti
@go:    pha
        txa
        pha
        tya
        pha
        cld
        .if isirq
        tsx                     ; bit 4 of the stacked status: a BRK, so the program is lost (MOS 6510 datasheet)
        lda $0104,x
        and #$10
        beq @count
        jmp crash_brk
        .endif
@count: lda bp
        pha
        lda bp+1
        pha
        lda #$7F
        sta CIA1+ICR
        sta CIA2+ICR
        lda CIA1+ICR
        lda CIA2+ICR
        BP total
        ldx #2
        jsr bcd_inc
        pla
        sta bp+1
        pla
        sta bp
        pla
        tay
        pla
        tax
        pla
        rti
        .endmacro

spur_irq_entry:
        SPURIOUS spur_irq, 1
spur_nmi_entry:
        SPURIOUS spur_nmi, 0

; The BRK's own address is two before the return address.
crash_brk:
        tsx
        lda $0104,x
        sta cr_p
        lda $0105,x
        sec
        sbc #2
        sta cr_pc
        lda $0106,x
        sbc #0
        sta cr_pc + 1
        txa
        clc
        adc #6
        sta cr_s
        lda #$80
        sta crashed
        lda #$7F
        sta CIA1+ICR
        sta CIA2+ICR
        lda CIA1+ICR
        lda CIA2+ICR
        ldx #$FF
        txs
        cld
        ldx #159                ; rows 21 to 24
:       lda #' '
        sta SCREEN + 840,x
        lda #LRED
        sta COLOUR + 840,x
        dex
        cpx #$FF
        bne :-
        ldx #CRASH_LEN - 1
:       lda s_crash,x
        ora #$80
        sta CRASH_AT,x
        dex
        bpl :-
        lda cr_pc + 1
        ldx #14
        jsr crash_hex
        lda cr_pc
        ldx #16
        jsr crash_hex
        lda cr_p
        ldx #21
        jsr crash_hex
        lda cr_s
        ldx #26
        jsr crash_hex
        lda #0                  ; in decimal
        ldx passcnt
        beq @p
        sed
        clc
:       adc #1
        dex
        bne :-
        cld
@p:     ldx #34
        jsr crash_hex
@halt:  jmp @halt
; A as two hexadecimal digits, reversed, at column X.
crash_hex:
        pha
        lsr a
        lsr a
        lsr a
        lsr a
        jsr @nib
        pla
        and #$0F
@nib:   cmp #10
        bcc @d
        sbc #9 + $30
@d:     adc #$B0
        sta CRASH_AT,x
        inx
        rts
CRASH_AT = SCREEN + 880
s_crash: .byte "CRASH BRK AT $     P=   S=   PASS   "
CRASH_LEN = * - s_crash

        .segment "VECTORS"
        .word nmi, reset, irq

        .segment "RDATA"
; The Timer B flag race: test, case and the reading that pairs with $23 (measured on 21 6526s).
VARIANTS = 19
vtab:   .byte 38, $15, $01
        .byte 38, $1D, $01
        .byte 38, $25, $01
        .byte 38, $2F, $01
        .byte 38, $39, $01
        .byte 38, $45, $01
        .byte 38, $53, $01
        .byte 38, $65, $01
        .byte 38, $80, $01
        .byte 38, $76, $01
        .byte 43, $17, $01
        .byte 43, $1F, $01
        .byte 43, $2B, $01
        .byte 43, $35, $01
        .byte 43, $41, $01
        .byte 43, $49, $01
        .byte 43, $55, $01
        .byte 44, $40, $01
        .byte 44, $3C, $02

bitmask: .byte $01, $02, $04, $08, $10, $20, $40, $80
cia_lo: .byte <CIA1, <CIA2
cia_hi: .byte >CIA1, >CIA2
; By area number.
area_run:
        .word rs_all, rg_all, ta_all, tb_all, os_all, cc_run, pb_run, ic_run, ir_all, po_run, sp_xrun, q_all, td_run, al_xrun, ct_run, it_run
; The order they run in.
area_seq: .byte 0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 10, 9, 14, 15
        .assert * - area_seq = AREAS, error, "an area is missing from the order"

; Counts the NMIs that came in a window as spurious.
        .segment "XCODE"
nmi_fold:
        lda nmi_win
        beq @r
        dec nmi_win
        BP spur_nmi
        ldx #2
        jsr bcd_inc
        jmp nmi_fold
@r:     rts

; Checks that try each case many times.  A reading is how many went wrong, so 0 is right.
        .segment "RCODE"
al_xrun:
        ldx #B2_XALARM
        lda #ID_XALARM
        jsr xt_graded
        ldx chip
        ldy set_type,x          ; a PicoCIA is late here
        ldx #B2_XAMASK
        lda #ID_XAMASK
        jsr xt_go
        jmp al_run
cc_run: jsr cc_all
        ldx #B2_XPAIR
        lda #ID_XPAIR
        jsr xt_graded
        ldx #B2_XREAD
        lda #ID_XREAD
        jsr xt_graded
        lda plugs               ; CNT's pulses come from the other chip
        and #PLUG_USER
        beq xt_out
        ldx #B2_XMOVE
        lda #ID_XMOVE
        bne xt_graded
sp_xrun:
        jsr sp_run
        lda plugs
        and #PLUG_USER
        and chip                ; U2, whose /PC2 the plug joins to /FLAG2
        beq xt_out
        ldx #B2_XFLAG
        lda #ID_XFLAG
xt_graded:
        ldy #0
; Runs check A at entry X of its bank, graded if Y is 0.
xt_go:  sta tid
        sty ungraded
        lda #TOD_BANK
        jsr w_call
        lda #0
        sta tcase
        sta rexp
@l:     ldx tcase
        lda tbuf,x
        sta rdv
        lda ungraded
        bne :+
        jsr judge
        jmp :++
:       jsr unlike
:       inc tcase
        lda tcase
        cmp tbi
        bne @l
xt_out: rts

; The ICR area, then TY1: a PicoCIA shows the timing it is set to.
ic_run: jsr ic_all
        ldx chip
        lda set_type,x
        beq xt_out
        sta rexp
        lda is_type,x
        sta rdv
        lda #ID_TY
        sta tid
        lda #0
        sta tcase
        jmp judge
