; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The screens and the keys.  They run from code bank 3, between two
; areas or with no run going on, so they touch no timed sequence.

        .setcpu "6502"
        .include "hw.inc"
        .include "screen.inc"
        .include "ui.inc"

        .import off_run, wcopy, look, pico_set, pico_led, pico_save, late_fix, mains
        .importzp wsrc, wdst, wlen

VIC_D011 = $D011
VIC_D012 = $D012
VIC_D018 = $D018
SCREEN   = $0400
COLOUR   = $D800
EF_MODE  = $DE02        ; the cartridge's control register
EF_16K   = $07
EF_OFF   = $04
FONT     = $2000        ; the character ROM's copy
SPFONT   = $2800        ; the opening screen's: 64 characters, then the logo's
D018_FONT = $18
D018_SPL  = $1A

K_OTHER  = $FF
K_RET    = $FE
K_DEL    = $FD
KEY_UP_FRAMES = 3       ; with every key up before the next press is taken: contacts bounce
WAIT_SECS = 10          ; until the opening screen starts a run
PASS_MAX = 100
TESTS    = AREAS - 1    ; all but the reset state

F_NONE   = 0            ; the menu's number being typed
F_MULTI  = 1
F_TEST   = 2
F_PASS   = 3

        .zeropage
scr:    .res 2          ; the screen cell the next character goes to
colp:   .res 2          ; its colour RAM cell
curcol: .res 1
revmask: .res 1         ; $80 to write reversed characters
sp:     .res 2          ; the text being written
ysave:  .res 1
row:    .res 1
sock:   .res 1
dig1:     .res 1
dig2:     .res 1
trow:     .res 1          ; the test whose row is being drawn

        .bss
tv:     .res 4          ; a clock's hours, minutes, seconds and tenths
keyprev: .res 1         ; what the last frame's scan saw
keywait: .res 1         ; the frames with every key up that a press waits for
ksc:    .res 1
ksr:    .res 1
ended:  .res 1          ; the run is over
want:   .res 4          ; the timing chosen for each PicoCIA, then the LED
secs:   .res 1          ; 0 once a key has stopped the count
tick:   .res 1
field:  .res 1
fresh:  .res 1          ; the next digit replaces the number
npass:  .res 1          ; the numbers, in the order of F_MULTI to F_PASS
ntest:  .res 1
nsingle: .res 1
lpage:  .res 1

        .segment "UJUMP"
        jmp opening
        jmp menu
        jmp page
        jmp area_show
        jmp counts
        jmp poll
        jmp run_over
        jmp late_fix

        .segment "UCODE"
.macro AT r, c, colour
        ldx #r
        ldy #c
        jsr setpos
        lda #colour
        sta curcol
.endmacro
.macro PUTS str
        lda #<str
        ldx #>str
        jsr puts
.endmacro
.macro PAINT list
        lda #<list
        ldx #>list
        jsr paint
.endmacro

; X is the row and Y the column.
setpos: tya
        clc
        adc rowlo,x
        sta scr
        sta colp
        lda rowhi,x
        adc #0
        sta scr+1
        clc
        adc #>(COLOUR - SCREEN)
        sta colp+1
        rts

; Writes the screen code in A at the cursor, and keeps X and Y.
putc:   sty ysave
        ora revmask
        ldy #0
        sta (scr),y
        lda curcol
        sta (colp),y
        inc scr
        inc colp
        bne :+
        inc scr+1
        inc colp+1
:       ldy ysave
        rts

; Writes the zero-terminated string at A and X.
puts:   sta sp
        stx sp+1
puts1:  ldy #0
:       lda (sp),y
        beq :+
        jsr putc
        iny
        bne :-
:       rts

; Writes a list of texts: row, column, colour and a string each.  A row of $FF ends it.
paint:  sta sp
        stx sp+1
@l:     ldy #0
        lda (sp),y
        bmi @r
        tax
        iny
        lda (sp),y
        pha
        iny
        lda (sp),y
        sta curcol
        pla
        tay
        jsr setpos
        lda #3
        jsr @on
        jsr puts1
        iny
        tya
        jsr @on
        jmp @l
@on:    clc
        adc sp
        sta sp
        bcc @r
        inc sp+1
@r:     rts

spaces: lda #' '
        jsr putc
        dex
        bne spaces
        rts

; Writes A in hexadecimal, which shows BCD as decimal.
puthex: pha
        lsr a
        lsr a
        lsr a
        lsr a
        jsr @nib
        pla
        and #$0F
@nib:   cmp #10
        bcc @d
        sbc #9
        jmp putc
@d:     ora #$30
        jmp putc

; Writes A in decimal: two digits, or three from 100.
putnum: jsr digits
        cpx #$30
        beq :+
        txa
        jsr putc
:       lda dig1
        jsr putc
        lda dig2
        jmp putc
; The same in three places, with blanks before it.
putnum3:
        jsr digits
        ldy #0
        txa
        cmp #$30
        bne :+
        lda #' '
        iny
:       jsr putc
        lda dig1
        cmp #$30
        bne :+
        cpy #0
        beq :+
        lda #' '
:       jsr putc
        lda dig2
        jmp putc
; X, dig1 and dig2 are A's three digits.
digits: ldx #$30
        ldy #$30
:       cmp #100
        bcc :+
        sbc #100
        inx
        bne :-
:       cmp #10
        bcc :+
        sbc #10
        iny
        bne :-
:       ora #$30
        sta dig2
        sty dig1
        rts

cls:    ldx #0
        stx revmask
:       lda #' '
        sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        sta SCREEN + $300,x
        lda #LGREY
        sta COLOUR,x
        sta COLOUR + $100,x
        sta COLOUR + $200,x
        sta COLOUR + $300,x
        inx
        bne :-
        rts

; Clears the screen and draws the bar at the top, with the text at A and X after the name.
top:    pha
        txa
        pha
        jsr cls
        lda #$80
        sta revmask
        AT 0, 0, WHITE
        PUTS s_name
        pla
        tax
        pla
        jsr puts
        jmp fill
; Draws the bar at the bottom, with the text at A and X.
bar:    pha
        txa
        pha
        lda #$80
        sta revmask
        AT 24, 0, WHITE
        pla
        tax
        pla
        jsr puts
; The rest of the row, reversed.
fill:   lda scr
        cmp #<(SCREEN + 40)
        beq @r
        cmp #<(SCREEN + 1000)
        beq @r
        lda #' '
        jsr putc
        jmp fill
@r:     lda #0
        sta revmask
        rts
        .assert <(SCREEN + 1000) > 39, error, "the bar's end looks like a place in the top row"

top_machine:
        lda #<s_machine
        ldx #>s_machine
        jsr top
        lda #$80
        sta revmask
        AT 0, 29, WHITE
        lda palflag
        beq :+
        PUTS s_pal
        jmp :++
:       PUTS s_ntsc
:       AT 0, 34, WHITE
        lda mains
        bne :+
        PUTS s_qq
        jmp @r
:       jsr putnum
        PUTS s_hz
@r:     lda #0
        sta revmask
        rts

; A := the place of timing X in the tables of words and colours.
kind:   cpx #1
        beq @old
        cpx #$81
        beq @new
        lda #2
        rts
@old:   lda #0
        rts
@new:   lda #1
        rts
kind_col: .byte LGREEN, CYAN, YELLOW

; Writes `OLD`, `NEW` or `?` for socket `sock`, or BAD for a PicoCIA that doesn't show the timing it is set to.
put_kind:
        ldy sock
        lda set_type,y
        beq :+
        cmp is_type,y
        beq :+
        lda #RED
        sta curcol
        PUTS s_bad
        rts
:       ldx is_type,y
        jsr kind
        tax
        lda kind_col,x
        sta curcol
        txa                     ; four places each
        asl a
        asl a
        tay
        ldx #3
:       lda s_kinds,y
        jsr putc
        iny
        dex
        bne :-
        rts

opening:
        ldx #0
        jsr look
        ldx #1
        jsr look
        lda #20
        sta npass
        lda #1
        sta ntest
        sta nsingle
        jsr cls
        lda #<FONT              ; the letters, then the logo's characters
        sta wsrc
        lda #>FONT
        sta wsrc+1
        lda #<SPFONT
        sta wdst
        lda #>SPFONT
        sta wdst+1
        lda #0
        sta wlen
        lda #2
        sta wlen+1
        jsr wcopy
        lda #<logo_chr
        sta wsrc
        lda #>logo_chr
        sta wsrc+1
        lda #<(SPFONT + $200)
        sta wdst
        lda #>(SPFONT + $200)
        sta wdst+1
        lda #<LOGO_LEN
        sta wlen
        lda #>LOGO_LEN
        sta wlen+1
        jsr wcopy
        ldx #1                  ; 12 rows of 32
        stx row
        lda #<logo_map
        sta sp
        lda #>logo_map
        sta sp+1
@row:   ldx row
        ldy #4
        jsr setpos
        ldy #31
:       lda (sp),y
        sta (scr),y
        lda #WHITE
        sta (colp),y
        dey
        bpl :-
        lda sp
        clc
        adc #32
        sta sp
        bcc :+
        inc sp+1
:       inc row
        lda row
        cmp #13
        bne @row
        lda #D018_SPL
        sta VIC_D018
        PAINT p_splash
        jsr as_set
        lda #WAIT_SECS
        sta secs
        lda #KEY_UP_FRAMES      ; a key held from the start is no press
        sta keywait
        jsr set_tick
splash: jsr sockets
@wait:  jsr count
        jsr wait_frame
        jsr key_poll
        beq @time
        ldx secs                ; any key stops the count
        beq :+
        pha
        lda #0
        sta secs
        ldx #22
        jsr clear_row
        pla
:       cmp #'1'
        beq @one
        cmp #'2'
        beq @two
        cmp #'L'
        beq @led
        pha
        jsr changed
        beq :+
        pla
        jmp @changed
:       pla
        cmp #'D'
        beq @menu
        cmp #' '
        bne @wait
@menu:  jsr @leave
        jmp menu
@time:  lda secs
        bne @wait
        lda tick                ; 0 once the count has run out, but not when a key has stopped it
        bne @wait
@leave: jsr cls
        lda #D018_FONT
        sta VIC_D018
        rts
@one:   ldx #0
        .byte $2C               ; BIT abs: skips the next instruction
@two:   ldx #1
        lda set_type,x
        beq @wait
        lda want,x
        eor #$80                ; $01 and $81
        sta want,x
        jmp splash
@led:   lda want + 2            ; one key for both: the other way from the first that has it
        bne :+
        lda want + 3
        beq @back
:       eor #$80
        tay
        ldx #3
@l:     lda set_type,x
        beq :+
        tya
        sta want,x
:       dex
        cpx #1
        bne @l
        jmp splash
@back:  jmp @wait
@changed:
        cmp #'A'
        bne :+
        jsr as_set
        jmp splash
:       cmp #'S'
        beq @store
        jmp @wait
@store:
        ldx #20
        jsr clear_row
        AT 20, 4, WHITE
        PUTS s_restart
        ldx #0                  ; both told first: the first to keep its setting resets the machine
        jsr @tell
        ldx #1
        jsr @tell
        ldx #0
        jsr @keep
        ldx #1
        jsr @keep
        ldx #OFFLEN - 1
:       lda off_code,x
        sta off_run,x
        dex
        bpl :-
        jmp off_run
@tell:  stx sock
        lda want,x
        cmp set_type,x
        beq :+
        jsr pico_set
:       ldx sock
        lda want + 2,x
        cmp set_led,x
        beq @t
        jmp pico_led
@keep:  lda want,x
        cmp set_type,x
        bne :+
        lda want + 2,x
        cmp set_led,x
        beq @t
:       jmp pico_save
@t:     rts

; `want` := the settings the PicoCIAs have.
        .assert set_led = set_type + 2, lderror, "set_led is not straight after set_type"
as_set: ldx #3
:       lda set_type,x
        sta want,x
        dex
        bpl :-
        rts
; Z is clear if a change is waiting.
changed:
        ldx #3
:       lda want,x
        cmp set_type,x
        bne :+
        dex
        bpl :-
        lda #0
:       rts

no_reset:
        ldx #20
        jsr clear_row
        AT 20, 4, RED
        PUTS s_norestart
:       jmp :-

; Runs from RAM: switches the cartridge off and waits for the reset.  A cartridge port may keep its mode through a
; reset it didn't make, and in 16K mode the bank would hide BASIC and the start would hang.
off_code:
        lda #EF_OFF
        sta EF_MODE
        ldx #150                ; frames
@f:     lda VIC_D011
        bpl @f
@g:     lda VIC_D011
        bmi @g
        dex
        bne @f
        lda #EF_16K             ; no reset has come: this bank again
        sta EF_MODE
        jmp no_reset
        .assert * - off_code = OFFLEN, error, "OFFLEN is not the routine's length"

; One frame of the count.  At its end `secs` and `tick` are both 0.
count:  lda secs
        beq @r
        dec tick
        bne @r
        dec secs
        beq @r
        jsr set_tick
        AT 22, 24, WHITE
        lda secs
        jmp putnum
@r:     rts
; `tick` := the frames in a second.
set_tick: lda #50
        ldx palflag
        bne :+
        lda #60
:       sta tick
        rts

clear_row:
        ldy #0
        jsr setpos
        ldx #40
        jmp spaces

; Draws each socket's chip and timing, the PicoCIAs' LED, and what the keys do.
sockets:
        lda #0
        sta sock
@s:     lda sock
        clc
        adc #16
        tax
        stx row
        jsr clear_row
        ldx row
        ldy #4
        jsr setpos
        lda #LGREY
        sta curcol
        jsr put_sock
        ldx row
        ldy #8
        jsr setpos
        lda #WHITE
        sta curcol
        ldy sock
        lda set_type,y
        beq :+
        PUTS s_picocia
        jmp :++
:       PUTS s_6526
:       ldx row
        ldy #17
        jsr setpos
        ldy sock
        ldx want,y              ; as chosen for a PicoCIA, as found for any other
        bne :+
        ldx is_type,y
:       jsr kind
        tax
        lda kind_col,x
        sta curcol
        lda timing_lo,x
        ldy timing_hi,x
        pha
        tya
        tax
        pla
        jsr puts
        ldy sock
        lda set_type,y
        beq @next
        ldx row
        ldy #29
        jsr setpos
        ldy sock
        lda set_type,y
        cmp is_type,y
        beq :+
        lda #RED
        sta curcol
        PUTS s_reads
        jmp @next
:       lda #LGREY
        sta curcol
        lda sock
        clc
        adc #'1'
        jsr putc
        PUTS s_change
@next:  inc sock
        lda sock
        cmp #2
        beq @keys
        jmp @s
@keys:
        ldx #18
        jsr clear_row
        lda want + 2
        ora want + 3
        beq @go
        AT 18, 8, WHITE
        PUTS s_led
        AT 18, 17, LGREY
        ldx want + 2
        beq @one
        lda want + 3
        beq :+
        cmp want + 2
        beq :+
        PUTS s_mixed
        jmp @lkey
@one:   ldx want + 3
:       txa
        bmi @on
        PUTS s_off
        jmp @lkey
@on:    lda #LGREEN
        sta curcol
        PUTS s_on
@lkey:  AT 18, 29, LGREY
        lda #'L'
        jsr putc
        PUTS s_change
@go:    ldx #20
        jsr clear_row
        jsr changed
        bne @save
        PAINT p_go
        rts
@save:  PAINT p_save
        rts

put_sock:
        lda #'U'
        jsr putc
        lda sock
        clc
        adc #'1'
        jmp putc

menu:   jsr top_machine
        PAINT p_menu
        lda #0
        sta sock
@s:     ldy sock
        ldx sockcol,y
        txa
        tay
        ldx #2
        jsr setpos
        lda #LGREY
        sta curcol
        jsr put_sock
        lda #' '
        jsr putc
        lda #WHITE
        sta curcol
        ldy sock
        lda set_type,y
        beq :+
        PUTS s_picocia
        jmp :++
:       PUTS s_6526
:       lda #' '
        jsr putc
        jsr put_kind
        inc sock
        lda sock
        cmp #2
        bne @s
        lda #1                  ; 8 on the left, 7 on the right
        sta dig1
@t:     lda dig1
        pha
        jsr menu_at
        lda #CYAN
        sta curcol
        lda dig1
        jsr putnum3
        pla
        sta dig1
        pha
        lda #' '
        jsr putc
        lda #LGREY
        sta curcol
        lda dig1
        jsr put_area
        pla
        sta dig1
        tax
        lda needs,x
        ora needs + AREAS,x
        beq :+
        lda dig1
        jsr menu_at
        tya                     ; X is still the row
        clc
        adc #16
        tay
        jsr setpos
        lda #YELLOW
        sta curcol
        lda #'*'
        jsr putc
:       inc dig1
        lda dig1
        cmp #TESTS + 1
        bne @t
        lda #<s_menubar
        ldx #>s_menubar
        jsr bar
        lda #F_NONE
@field: sta field
        lda #1
        sta fresh
@show:  jsr numbers
@key:   jsr wait_frame
        inc tick
        jsr cursors
        jsr key_poll
        beq @key
        ldx field
        cmp #'S'
        beq @single
        cmp #'M'
        beq @multi
        cmp #'T'
        beq @test
        cpx #F_NONE
        beq @key
        cmp #K_RET
        beq @return
        cmp #K_DEL
        beq @del
        cmp #$30
        bcc @key
        cmp #$3A
        bcs @key
        and #$0F                ; a digit
        ldy fresh
        bne @first
        sta dig1
        lda npass - 1,x
        cmp #PASS_MAX / 10 + 1
        bcs @key
        asl a
        sta dig2
        asl a
        asl a
        adc dig2
        adc dig1
        cmp maxes - 1,x
        beq @first
        bcs @key
@first: sta npass - 1,x
        lda #0
        sta fresh
        beq @show
@del:   lda npass - 1,x         ; the last digit taken off
        ldy #$FF
        sec
:       iny
        sbc #10
        bcs :-
        tya
        jmp @first
@single:
        lda #1
        ldx #ALL_AREAS
        bne @go
@multi: cpx #F_MULTI            ; M again starts it, as RETURN does
        beq @return
        lda #F_MULTI
        jmp @field
@test:  lda #F_TEST
        jmp @field
@return:
        lda npass - 1,x
        beq @nokey
        cpx #F_TEST
        bne :+
        lda #F_PASS
        jmp @field
:       cpx #F_MULTI
        bne :+
        ldx #ALL_AREAS
        bne @go
:       ldx ntest
        beq @nokey
@go:    sta goal
        stx only
        rts
@nokey: jmp @key
        .assert ntest = npass + 1 && nsingle = npass + 2, error, "the menu's numbers are out of order"
maxes:  .byte PASS_MAX, TESTS, PASS_MAX

; Puts the cursor at test A's place in the list.
menu_at:
        cmp #9
        bcs :+
        adc #10
        tax
        ldy #0
        beq @p
:       adc #1                  ; and the carry
        tax
        ldy #20
@p:     jmp setpos

; Draws the three numbers, and the blinking cursor.
numbers:
        AT 7, 19, CYAN
        lda npass
        jsr putnum3
        AT 22, 12, CYAN
        lda ntest
        jsr putnum3
        AT 22, 27, CYAN
        lda nsingle
        jsr putnum3
cursors:
        ldx #F_PASS
@c:     stx dig1
        ldy curs_col - 1,x
        lda curs_row - 1,x
        tax
        jsr setpos
        lda #CYAN
        sta curcol
        ldx dig1
        cpx field
        bne @off
        lda tick
        and #$10
        bne @off
        lda #' ' + $80
        .byte $2C               ; BIT abs: skips the next instruction
@off:   lda #' '
        jsr putc
        ldx dig1
        dex
        bne @c
        rts
curs_row: .byte 7, 22, 22
curs_col: .byte 22, 15, 30

; Writes the name of the area at place A.
put_area:
        asl a
        tay
        lda anames,y
        ldx anames + 1,y
        jmp puts

; Draws every area's row, or the tests of the one being run.
page:   lda #0
        sta ended
page1:  jsr top_machine
        PAINT p_page
        ldx #0
@p:     stx dig1
        ldy pl_col,x
        ldx #2
        jsr setpos
        ldx dig1
        lda pl_bit,x
        and plugs
        beq :+
        lda #LGREEN
        .byte $2C               ; BIT abs: skips the next instruction
:       lda #GREY
        sta curcol
        lda pl_lo,x
        ldy pl_hi,x
        pha
        tya
        tax
        pla
        jsr puts
        ldx dig1
        inx
        cpx #5
        bne @p
        lda #0
        sta sock
@s:     lda sock
        jsr cell_col
        ldx #4
        jsr setpos
        lda #LGREY
        sta curcol
        jsr put_sock
        lda #' '
        jsr putc
        jsr put_kind
        inc sock
        lda sock
        cmp #2
        bne @s
        AT 4, 0, WHITE
        lda only
        bmi @all
        jsr put_area
        PAINT p_one
        jsr one_names
        jsr area_show
        jmp @foot
@all:   PUTS s_test
        PAINT p_all
        lda #0
@a:     sta row
        clc
        adc #5
        tax
        ldy #0
        jsr setpos
        lda #LGREY
        sta curcol
        lda row
        jsr put_area
        jsr area_row
        ldx row
        inx
        txa
        cmp #AREAS
        bne @a
        jsr clocks
@foot:  jsr counts
; Shows whether the run is going on, and what the keys do.
foot:   AT 23, 31, CYAN
        lda #<s_running
        ldx #>s_running
        ldy ended
        beq @say
        ldy #WHITE
        lda passcnt
        cmp goal
        beq :+
        ldy #YELLOW
:       sty curcol
        lda #<s_finished
        ldx #>s_finished
        bcs @say                ; from the compare: every pass has ended
        lda #<s_stopped
        ldx #>s_stopped
@say:   jsr puts
        lda plugs
        and #PLUG_KEYB
        beq :+
        lda #<s_nokeys
        ldx #>s_nokeys
        jmp bar
:       lda ended
        beq :+
        lda #<s_overbar
        ldx #>s_overbar
        jmp bar
:       lda #<s_runbar
        ldx #>s_runbar
        jmp bar

; Y := the column of socket A's states.
cell_col:
        ldy only
        bmi :+
        ora #2
:       tay
        lda cellcols,y
        tay
        rts
cellcols: .byte 16, 28, 20, 30

; Draws an area's row or, when one is run alone, all its tests.
area_show:
        lda only
        bmi @main
        jmp one_states
@main:
        lda seqi
        sta row
        jsr area_row
clocks: lda #0
        sta sock
@c:     jsr tod_read
        lda sock
        jsr cell_col
        ldx #22
        jsr setpos
        lda #CYAN
        sta curcol
        lda tv
        and #$1F
        jsr puthex
        lda #':'
        jsr putc
        lda tv+1
        jsr puthex
        lda #':'
        jsr putc
        lda tv+2
        jsr puthex
        lda #<s_am
        ldx #>s_am
        bit tv
        bpl :+
        lda #<s_pm
        ldx #>s_pm
:       jsr puts
        inc sock
        lda sock
        cmp #2
        bne @c
        rts

; Reads socket `sock`'s clock into tv.  The hours latch it and the tenths release it (datasheet, "Time of Day Clock").
tod_read:
        ldy #0
        ldx #TODHR
        lda sock
        beq @l
        ldx #TODHR + $F0        ; a mirror of CIA2's
@l:     lda CIA1 + $10,x
        sta tv,y
        dex
        iny
        cpy #4
        bne @l
        rts

; Draws area `row`'s state on both chips.
area_row:
        lda #0
        sta sock
@c:     jsr cell_col
        lda row
        clc
        adc #5
        tax
        jsr setpos
        ldx row
        lda sock
        beq :+
        txa
        clc
        adc #AREAS
        tax
:       ldy abad,x
        lda astate,x
        cmp #S_OK
        bcc :+
        pha
        lda plugs
        and needs,x
        eor needs,x
        cmp #1                  ; carry set if one is missing
        pla
        bcc :+
        lda #S_PART
:       jsr put_state
        inc sock
        lda sock
        cmp #2
        bne @c
        rts

; Writes state A in seven places, or BAD and the count in Y if it isn't 0.
put_state:
        cmp #S_RUN
        beq @say
        cpy #0
        beq @say
        lda #RED
        sta curcol
        tya
        pha
        PUTS s_badsp
        pla
        pha
        jsr putnum
        pla
        cmp #100
        bcs :+
        lda #' '
        jsr putc
:       rts
@say:   tax
        lda st_col,x
        sta curcol
        txa
        asl a
        asl a
        asl a
        tay
        ldx #7
:       lda s_states,y
        jsr putc
        iny
        dex
        bne :-
        rts

; Draws the names of the tests of the area run alone.
one_names:
        jsr one_first
@t:     lda trow
        bmi @r
        lda row
        clc
        adc #6
        tax
        ldy #0
        jsr setpos
        lda #LGREY
        sta curcol
        lda trow
        jsr put_test
        jsr one_next
        jmp @t
@r:     rts
; `row` and `trow` go through the area's test IDs, then its checks of many tries.  `trow` is negative at the end.
one_first:
        lda #0
        sta row
        ldx only
        lda t_first,x
        sta trow
        rts
one_next:
        inc row
        ldx only
        lda row
        sec
        sbc t_count,x
        beq @x
        bcc @n
        cmp t_xcount,x
        bcs @e
@n:     inc trow
        rts
@x:     lda t_extra,x
        sta trow
        rts
@e:     lda #$FF
        sta trow
        rts

one_states:
        jsr one_first
@t:     lda trow
        bmi @bad
        lda #0
        sta sock
@c:     jsr cell_col
        lda row
        clc
        adc #6
        tax
        jsr setpos
        lda trow
        asl a
        ora sock
        tax
        lda ttest,x
        and #<~T_RAN
        tay
        lda ttest,x
        bpl :+
        lda #S_OK
        bne @put
:       lda tnow,x
        and #T_SEEN
        beq :+
        lda #S_INFO
        ldy tnow,x
        cpy #T_SEEN + 1
        bcc @info
        lda #YELLOW             ; how many weren't as expected
        sta curcol
        lda tnow,x
        and #T_UNLIKE
        pha
        PUTS s_infosp
        pla
        jsr putnum
        jmp @next
@info:  ldy #0
        beq @put
:       ldx only                ; nothing yet: running, or not taken on this chip
        lda astate,x
        cmp #S_RUN
        beq @put
        lda #S_NONE
@put:   jsr put_state
@next:  inc sock
        lda sock
        cmp #2
        bne @c
        jsr one_next
        jmp @t
@bad:   lda lf_valid
        bne :+
        rts
:       PAINT p_lastbad
        AT 16, 20, WHITE
        lda lf
        rol a
        lda #0
        rol a
        sta sock
        jsr put_sock
        lda #' '
        jsr putc
        lda lf
        and #$7F
        jsr put_test
        AT 17, 21, WHITE
        lda lf + 1
        jsr puthex
        AT 18, 21, RED
        lda lf + 2
        jsr puthex
        AT 19, 21, LGREEN
        lda lf + 3
        jmp puthex

; Writes test A's name.
put_test:
        sec
        sbc #1
        ldx #0
        stx sp+1
        ldx #4
:       asl a
        rol sp+1
        dex
        bne :-
        clc
        adc #<tnames
        sta sp
        lda sp+1
        adc #>tnames
        sta sp+1
        ldy #0
:       lda (sp),y
        jsr putc
        iny
        cpy #16
        bne :-
        rts

counts: AT 23, 0, LGREY
        PUTS s_pass
        lda #CYAN
        sta curcol
        lda passcnt
        cmp goal
        beq :+
        clc
        adc #1
:       jsr putnum
        lda #LGREY
        sta curcol
        PUTS s_of
        lda goal
        jsr putnum
        lda failpass
        beq :+
        AT 23, 16, RED
        PUTS s_badpass
        lda failpass
        jsr putnum
:       rts

; The keys between two areas.  With every key up nothing waits.
poll:   lda #ACT_GO
        sta uact
        jsr key_poll
        bne run_key
        lda keyprev
        bne :+
        sta keywait
        rts
:       lda keywait
        bne :+
        jsr wait_frame
        jsr key_poll
        bne run_key
:       rts
run_key:
        ldx #ACT_STOP
        cmp #' '
        beq :+
        ldx #ACT_MENU
        cmp #'Q'
        beq :+
        cmp #'R'
        bne :++
        jmp results
:       stx uact
:       rts

; The run is over: waits for a key, with the clocks going on.
run_over:
        lda #1
        sta ended
        jsr foot
        ldx #ACT_MENU           ; SPACE runs it again
@w:     jsr wait_frame
        lda only
        bpl :+
        jsr clocks
:       jsr key_poll
        beq @w
        cmp #'R'
        beq @list
        ldx #ACT_AGAIN
        cmp #' '
        beq :+
        ldx #ACT_MENU
        cmp #'Q'
        bne @w
:       stx uact
        rts
@list:  jsr results
        jmp @w

; Shows the list until a key goes down.
results:
        lda #0
        sta lpage
@show:  jsr list
@w:     jsr wait_frame
        jsr key_poll
        beq @w
        cmp #' '
        bne @out
        jsr npages              ; SPACE past the last page goes back
        sta dig1
        inc lpage
        lda lpage
        cmp dig1
        bcc @show
@out:   jmp page1

list:   lda #<s_loghead
        ldx #>s_loghead
        jsr top
        PAINT p_list
        AT 2, 7, WHITE
        lda passcnt
        jsr putnum
        AT 2, 21, WHITE
        lda logn
        jsr putnum
        AT 3, 17, WHITE
        lda spur_irq+1
        jsr puthex
        lda spur_irq
        jsr puthex
        AT 3, 27, WHITE
        lda spur_nmi+1
        jsr puthex
        lda spur_nmi
        jsr puthex
        lda #<logbuf            ; 16 entries to a page
        sta lp
        lda #>logbuf
        sta lp+1
        ldx lpage
        beq :++
:       lda lp
        clc
        adc #16 * LOGENT
        sta lp
        lda lp+1
        adc #0
        sta lp+1
        dex
        bne :-
:       lda lpage
        asl a
        asl a
        asl a
        asl a
        sta sock                ; the entry's number
        lda #6
        sta row
@row:   lda sock
        cmp logn
        bcs @done
        ldy #4
        lda (lp),y
        ldx #0
        ldy #WHITE
        jsr list_at
        jsr putnum
        ldy #0
        lda (lp),y
        ldx #6
        ldy #RED
        jsr list_at
        pha
        lda #'U'
        jsr putc
        pla
        pha
        asl a
        lda #'1'
        adc #0
        jsr putc
        ldx #2
        jsr spaces
        pla
        and #$7F
        jsr put_test
        ldy #1
        lda (lp),y
        ldx #28
        ldy #WHITE
        jsr list_at
        jsr puthex
        ldy #2
        lda (lp),y
        ldx #33
        ldy #RED
        jsr list_at
        jsr puthex
        ldy #3
        lda (lp),y
        ldx #37
        ldy #LGREEN
        jsr list_at
        jsr puthex
        lda lp
        clc
        adc #LOGENT
        sta lp
        bcc :+
        inc lp+1
:       inc sock
        inc row
        lda row
        cmp #22
        bne @row
@done:  lda logn
        bne :+
        AT 6, 0, LGREEN
        PUTS s_nobad
:       lda lmore
        ora lmore+1
        beq :+
        AT 23, 20, RED
        PUTS s_and
        lda lmore+1
        jsr puthex
        lda lmore
        jsr puthex
        PUTS s_more
:       AT 23, 0, LGREY
        PUTS s_page
        lda lpage
        clc
        adc #1
        jsr putnum
        PUTS s_of
        jsr npages
        jsr putnum
        jsr npages
        cmp #2
        bcc :+
        lda #<s_nextpage
        ldx #>s_nextpage
        jmp bar
:       lda #<s_anykey
        ldx #>s_anykey
        jmp bar
; Goes to row `row`, column X, in colour Y, and keeps A.
list_at:
        pha
        sty curcol
        txa
        tay
        ldx row
        jsr setpos
        pla
        rts

; A := the list's pages, at least one.
npages: lda logn
        clc
        adc #15
        lsr a
        lsr a
        lsr a
        lsr a
        bne :+
        lda #1
:       rts

; A := the key held down, or 0.  Each column of CIA1's port A in turn is an output driven low, so none is ever driven
; high.  The joined lines of the keyboard plug would read as keys, so with it there is no scan.
key_scan:
        lda plugs
        and #PLUG_KEYB
        beq :+
        lda #0
        rts
:       lda #0
        sta ksc
        sta CIA1+PRA
        tay                     ; the key's place in `keys`
        ldx #1
@col:   stx CIA1+DDRA
        lda CIA1+PRB            ; the first read lets the rows settle
        lda CIA1+PRB
        eor #$FF
        sta ksr
@row:   lsr ksr
        bcc @up
        lda keys,y              ; a key the program uses replaces any other
        cmp #K_OTHER
        bne :+
        lda ksc
        bne @up
        lda #K_OTHER
        bne @set
:       lda ksc
        beq @take
        cmp #K_OTHER
        bne @up
@take:  lda keys,y
@set:   sta ksc
@up:    iny
        tya
        and #7
        bne @row
        txa
        asl a
        tax
        bne @col
        stx CIA1+DDRA
        lda ksc
        rts

; A := the key just pressed, or 0.  A press counts only after KEY_UP_FRAMES frames with every key up, when two frames
; in a row see the same key.
key_poll:
        jsr key_scan
        beq @up
        ldx keywait
        bne @down
        cmp keyprev
        sta keyprev
        bne @none               ; a second must agree
        ldx #KEY_UP_FRAMES
        stx keywait
        ora #0
        rts
@down:  ldx #KEY_UP_FRAMES
        stx keywait
        sta keyprev
@none:  lda #0
        rts
@up:    sta keyprev
        ldx keywait
        beq @none
        dec keywait
        lda #0
        rts

; Waits for a frame.  Both waits are bounded, so a dead VIC can't hang the run.
wait_frame:
        ldx #0
        ldy #0
:       lda VIC_D012
        cmp #$80
        beq :+
        inx
        bne :-
        iny
        bne :-
:       ldx #0
        ldy #0
:       lda VIC_D012
        cmp #$80
        bne :+
        inx
        bne :-
        iny
        bne :-
:       rts

        .segment "UDATA"
rowlo:  .repeat 25, i
        .byte <(SCREEN + i * 40)
        .endrepeat
rowhi:  .repeat 25, i
        .byte >(SCREEN + i * 40)
        .endrepeat

; A row for each column of CIA1's port A.
keys:
        .byte K_DEL, K_RET, K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER
        .byte '3', 'W', 'A', '4', 'Z', 'S', 'E', K_OTHER
        .byte '5', 'R', 'D', '6', 'C', 'F', 'T', 'X'
        .byte '7', 'Y', 'G', '8', 'B', 'H', 'U', 'V'
        .byte '9', 'I', 'J', '0', 'M', 'K', 'O', 'N'
        .byte K_OTHER, 'P', 'L', K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER
        .byte K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER, K_OTHER
        .byte '1', K_OTHER, K_OTHER, '2', ' ', K_OTHER, 'Q', K_OTHER
        .assert * - keys = 64, error, "the keyboard matrix is not 64 keys"

.macro T r, c, colour, str
        .byte r, c, colour, str, 0
.endmacro

s_name:  .asciiz " CIAGNOSTICS V1.1.1A"
s_machine: .byte 0
s_loghead: .asciiz " PCT40    RESULTS"
s_pal:   .asciiz "PAL"
s_ntsc:  .asciiz "NTSC"
s_hz:    .asciiz "HZ"
s_qq:    .asciiz "??HZ"
s_picocia: .asciiz "PICOCIA"
s_6526:  .asciiz "6526"
s_bad:   .asciiz "BAD"
s_kinds: .byte "OLD NEW ?   "
timing_lo: .byte <s_old, <s_new, <s_unknown
timing_hi: .byte >s_old, >s_new, >s_unknown
s_old:   .asciiz "OLD TIMING"
s_new:   .asciiz "NEW TIMING"
s_unknown: .asciiz "TIMING ?"
s_change: .asciiz " CHANGE"
s_led:   .asciiz "LED"
s_on:    .asciiz "ON"
s_off:   .asciiz "OFF"
s_mixed: .asciiz "MIXED"
s_reads: .asciiz "NOT SEEN"
s_restart: .asciiz "SAVED: RESTARTING THE C64"
s_norestart: .asciiz "NO RESTART: SWITCH IT OFF AND ON"

p_splash:
        T 14, 10, WHITE, "CIAGNOSTICS V1.1.1A"
        T 22, 4, LGREY, "STARTS BY ITSELF IN"
        T 22, 24, WHITE, "10"
        .assert WAIT_SECS = 10, error, "the count doesn't start where the screen says"
        .byte $FF
p_go:   T 20, 4, WHITE, "D OR SPACE"
        T 20, 16, LGREY, "START THE DIAGNOSTICS"
        .byte $FF
p_save: T 20, 4, RED, "S  SAVE"
        T 20, 17, YELLOW, "A  ABORT"
        .byte $FF

sockcol: .byte 0, 21
p_menu: T 4, 0, WHITE, "RUN EVERYTHING"
        T 6, 1, CYAN, "S"
        T 6, 4, WHITE, "SINGLE PASS"
        T 7, 1, CYAN, "M"
        T 7, 4, WHITE, "MULTIPLE"
        T 7, 24, LGREY, "PASSES"
        T 9, 0, WHITE, "RUN SINGLE TEST"
        T 20, 0, YELLOW, "*"
        T 20, 2, LGREY, "REQUIRES HARNESS"
        T 22, 0, LGREY, "TEST NUMBER"
        T 22, 20, LGREY, "PASSES"
        .byte 5, 0, GREY
        .res 40, RULE
        .byte 0, 10, 0, GREY
        .res 40, RULE
        .byte 0, $FF
s_menubar: .asciiz " S SINGLE   M MULTIPLE   T SINGLE TEST"

p_page: T 2, 0, LGREY, "HARNESS"
        .byte $FF
pl_bit: .byte PLUG_USER, PLUG_KEYB, PLUG_CTRL, PLUG_CASS, PLUG_SER
pl_col: .byte 9, 15, 21, 27, 33
pl_lo:  .byte <s_user, <s_keyb, <s_ctrl, <s_cass, <s_serial
pl_hi:  .byte >s_user, >s_keyb, >s_ctrl, >s_cass, >s_serial
s_user:  .asciiz "USER"
s_keyb:  .asciiz "KEYB"
s_ctrl:  .asciiz "CTRL"
s_cass:  .asciiz "CASS"
s_serial: .asciiz "SERIAL"
s_test:  .asciiz "TEST"
p_all:  T 22, 0, LGREY, "TOD"
        .byte $FF
p_one:  .byte 5, 0, GREY
        .res 40, RULE
        .byte 0, $FF
p_lastbad:
        T 16, 0, LGREY, "LAST BAD"
        T 17, 0, LGREY, "CASE"
        T 17, 20, WHITE, "$"
        T 18, 0, LGREY, "READ"
        T 18, 20, RED, "$"
        T 19, 0, LGREY, "EXPECTED"
        T 19, 20, LGREEN, "$"
        .byte $FF
s_am:    .asciiz " AM"
s_pm:    .asciiz " PM"
s_pass:  .asciiz "PASS "
s_of:    .asciiz " OF "
s_badpass: .asciiz "BAD PASSES "
s_running:  .asciiz "RUNNING"
s_finished: .asciiz "FINISHED"
s_stopped:  .asciiz "STOPPED"
s_runbar: .asciiz " SPACE STOP    R RESULTS    Q MENU"
s_overbar: .asciiz " SPACE AGAIN   R RESULTS    Q MENU"
s_nokeys: .asciiz " KEYBOARD PLUG FITTED: NO KEYS"

; By state, from S_NONE to S_INFO, eight places each.
s_states: .byte "--      ...     OK      PART    INFO    "
st_col: .byte GREY, WHITE, LGREEN, YELLOW, YELLOW
s_badsp: .asciiz "BAD "
s_infosp: .asciiz "INFO "

p_list: T 2, 0, LGREY, "PASSES"
        T 2, 13, LGREY, "ENTRIES"
        T 2, 24, LGREY, "OF 80"
        .assert LOGMAX = 80, error, "the list's length is not the one shown"
        T 3, 0, LGREY, "SPURIOUS    IRQ"
        T 3, 23, LGREY, "NMI"
        T 5, 0, WHITE, "PASS  U   TEST              CASE RD  EX"
        .byte $FF
s_nobad: .asciiz "NO BAD READINGS"
s_and:   .asciiz "AND "
s_more:  .asciiz " NOT KEPT"
s_page:  .asciiz "PAGE "
s_nextpage: .asciiz " SPACE NEXT PAGE    OTHER KEYS BACK"
s_anykey: .asciiz " ANY KEY BACK"

; By place in the order they run: the names, the plugs an area needs on U1 and then on U2, its first test and how many
; follow it, and its first check of many tries and how many.
anames: .word an0, an1, an2, an3, an4, an5, an6, an7, an8, an9, an10, an11, an12, an13, an14, an15
        .assert (* - anames) / 2 = AREAS, error, "an area has no name"
an0:    .asciiz "RESET STATE"
an1:    .asciiz "REGISTERS"
an2:    .asciiz "TIMER A"
an3:    .asciiz "TIMER B"
an4:    .asciiz "ONE-SHOT"
an5:    .asciiz "CASCADE/CNT"
an6:    .asciiz "PB6/PB7 OUT"
an7:    .asciiz "ICR/MASK"
an8:    .asciiz "IRQ/NMI"
an9:    .asciiz "$0D POLL"
an10:   .asciiz "TOD"
an11:   .asciiz "TOD ALARM"
an12:   .asciiz "SERIAL PORT"
an13:   .asciiz "PORTS"
an14:   .asciiz "CNT TIMING"
an15:   .asciiz "INT TIMING"
needs:  .byte 0, 0, 0, 0, 0, PLUG_USER, PLUG_KEYB, 0, 0, PLUG_USER, 0, 0, PLUG_USER, PLUG_KEYB | PLUG_CTRL | PLUG_CASS, PLUG_USER, 0
        .byte 0, 0, 0, 0, 0, PLUG_USER, PLUG_USER, 0, 0, PLUG_USER, 0, PLUG_USER, PLUG_USER, PLUG_USER | PLUG_SER, PLUG_USER, 0
t_first: .byte 27, 1, 6, 10, 14, 20, 24, 29, 34, 37, ID_TD, ID_AL, ID_SP, ID_PO, ID_CT, ID_IT
t_count: .byte 2, 5, 4, 4, 6, 4, 3, 5, 3, 8, 7, 3, 4, 8, CT_TESTS, IT_TESTS
t_extra: .byte $FF, $FF, $FF, $FF, $FF, ID_XPAIR, $FF, ID_TY, $FF, $FF, $FF, ID_XALARM, ID_XFLAG, $FF, $FF, $FF
t_xcount: .byte 0, 0, 0, 0, 0, 3, 0, 1, 0, 0, 0, 2, 1, 0, 0, 0

; By ID, from 1.
.macro NAME16 str
        .byte str
        .res 16 - .strlen(str), ' '
.endmacro
tnames:
        NAME16 "RG1 DDR WALK"
        NAME16 "RG2 TIMER LATCH"
        NAME16 "RG3 FORCE LOAD"
        NAME16 "RG4 MIRRORS"
        NAME16 "RG5 SDR READBACK"
        NAME16 "TA1 START READ"
        NAME16 "TA2 CONTINUOUS"
        NAME16 "TA3 ICR FLAG"
        NAME16 "TA4 LATCH WRITE"
        NAME16 "TB1 START READ"
        NAME16 "TB2 CONTINUOUS"
        NAME16 "TB3 ICR FLAG"
        NAME16 "TB4 LATCH WRITE"
        NAME16 "OS1 ONE-SHOT TA"
        NAME16 "OS1 ONE-SHOT TB"
        NAME16 "OS2 SWITCH TA"
        NAME16 "OS2 SWITCH TB"
        NAME16 "OS3 RESTART TA"
        NAME16 "OS3 RESTART TB"
        NAME16 "CC1 CASCADE"
        NAME16 "CC2 CASCADE CNT"
        NAME16 "CC3 COUNT CNT"
        NAME16 "CC4 NARROW CNT"
        NAME16 "PB1 PULSE"
        NAME16 "PB2 TOGGLE"
        NAME16 "PB3 PRB IN PBON"
        NAME16 "RS1 RESET REGS"
        NAME16 "RS2 RESET TIMERS"
        NAME16 "IC1 FLAG SET"
        NAME16 "IC2 READ CLEARS"
        NAME16 "IC3 MASK"
        NAME16 "IC4 FLAG AT UF"
        NAME16 "IC5 MASK CLEAR"
        NAME16 "IR1 INT TIMER A"
        NAME16 "IR2 NO 2ND NMI"
        NAME16 "IR3 INT TIMER B"
        NAME16 "Q1 TIMER A POLL"
        NAME16 "Q2 TIMER B POLL"
        NAME16 "Q3 SERIAL OUT"
        NAME16 "Q4 SERIAL IN"
        NAME16 "Q5 ALARM"
        NAME16 "Q6 /FLAG2 PC2"
        NAME16 "Q7 TWO FLAGS"
        NAME16 "Q8 WRITE AND CNT"
        NAME16 "TD1 RATE"
        NAME16 "TD2 READ LATCH"
        NAME16 "TD3 WRITE HALT"
        NAME16 "TD4 CARRIES"
        NAME16 "TD5 12 HOUR WRAP"
        NAME16 "TD6 TODIN WRONG"
        NAME16 "TD7 NON-BCD"
        NAME16 "AL1 ALARM AHEAD"
        NAME16 "AL2 WRITE EQUAL"
        NAME16 "AL3 SECONDS WRAP"
        NAME16 "SP1 U1 TO U2"
        NAME16 "SP2 U2 TO U1"
        NAME16 "SP3 BACK TO BACK"
        NAME16 "SP4 CNT EDGES"
        NAME16 "PO1 OWN PINS"
        NAME16 "PO2 USER PORT"
        NAME16 "PO3 KEYBOARD"
        NAME16 "PO4 SERIAL BUS"
        NAME16 "PO5 PC2 TO FLAG2"
        NAME16 "PO6 LINE RISE"
        NAME16 "PO7 CONTROL PORT"
        NAME16 "PO8 CASSETTE"
        NAME16 "XT1 INC AND DEC"
        NAME16 "XT4 READS"
        NAME16 "XT5 CNT TO PHI2"
        NAME16 "XT2 ALARM NOW"
        NAME16 "XT6 ALARM MASK"
        NAME16 "XT3 SP AND FLAG"
        NAME16 "TY1 AS SET"
        NAME16 "CT1 OWN CNT"
        NAME16 "CT2 OTHER CNT"
        NAME16 "CT3 TB CNT GATE"
        NAME16 "CT4 SERIAL CLOCK"
        NAME16 "CT5 TWO WRITES"
        NAME16 "CT6 TIMER A HELD"
        NAME16 "CT7 SERIAL INT"
        NAME16 "CT8 SP INT RACES"
        NAME16 "CT9 BYTES"
        NAME16 "IT1 TIMER A"
        NAME16 "IT2 TIMER B"
        NAME16 "IT3 TB ON TA"
        NAME16 "IT4 TB ON 1-SHOT"
        .assert (* - tnames) / 16 = IDS - 1, error, "a test has no name"

; 32 by 12 characters from code 64.  The logo is reserved (LICENCE.md).
logo_map: .incbin "logo.map"
        .assert * - logo_map = 32 * 12, error, "the logo's map is the wrong size"
logo_chr: .incbin "logo.chr"
LOGO_LEN = * - logo_chr
        .assert LOGO_LEN <= (256 - 64) * 8, error, "the logo has too many characters"
