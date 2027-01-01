; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; The ports, read through a harness of five plugs.  Ports are only driven low, and every line joined to an output is an
; input.  CIA2's PA0 and PA1 hold the VIC's bank.

        .include "hw.inc"

; P3 of the 6510's port, the cassette's WRITE line, must never be an output here: with the motor on it would sink about
; 40 mA.  The cassette board takes it high from MOTOR through 150 ohm, which selects the control ports' path, and low
; through 330 ohm, which selects the keyboard's.
CPUDDR  = $00
CPUPORT = $01
WRITE_BIT = $08
SENSE_BIT = $10
MOTOR_BIT = $20
MOTOR_WAIT = 16         ; about 20 ms, for WRITE to rise or fall

VIC_D011 = $D011
VIC_D012 = $D012
BORDER_LINE = 250       ; in the lower border, where no badline follows

        .bss
psv:    .res 5          ; as found: $00, $01, CIA1's DDRA and DDRB, CIA2's DDRA
pbit:   .res 1
pmask:  .res 1
pdd:    .res 1          ; pdetect: the driving DDR bit, the partner's PRB bit and the DDR
pdm:    .res 1
pdy:    .res 1
preg:   .res 1          ; PRA or PRB, with its DDR at preg + 2
pother: .res 1          ; where its partners are read

        .segment "TCODE"

; Makes every port an input with its latch at 0, releases the serial bus and turns the motor off.
pstart: lda CPUDDR
        sta psv
        lda CPUPORT
        sta psv+1
        lda CIA1+DDRA
        sta psv+2
        lda CIA1+DDRB
        sta psv+3
        lda CIA2+DDRA
        sta psv+4
        lda #0
        sta CIA1+DDRA
        sta CIA1+DDRB
        sta CIA1+PRA
        sta CIA1+PRB
        sta CIA2+DDRB
        sta CIA2+PRB
        lda #$03                ; the VIC's bank, and the serial bus released
        sta CIA2+PRA
        lda #$38
        sta CIA2+DDRA
        jsr pmotor
        lda CPUDDR
        and #<~SENSE_BIT
        sta CPUDDR
        ; fall through
        ; Waits 100 cycles, for the serial bus to rise.
pbus:   ldx #20
:       dex
        bne :-
        rts

; Turns the motor off, then makes WRITE an input.  A read of the port gives an input's pin, so each write clears its
; latch.
pmotor: lda CPUPORT
        ora #MOTOR_BIT
        and #<~WRITE_BIT
        sta CPUPORT
        lda CPUDDR
        ora #MOTOR_BIT
        and #<~WRITE_BIT
        sta CPUDDR
        rts

; Turns the motor on with WRITE an input: the control ports' path.
pmotor_on:
        jsr pmotor
        lda CPUPORT
        and #<~(MOTOR_BIT | WRITE_BIT)
        sta CPUPORT
        jmp pmwait
; Turns the motor off and waits for WRITE to fall: the keyboard's path.
pmotor_off:
        jsr pmotor
pmwait: ldy #MOTOR_WAIT
        ldx #0
:       dex
        bne :-
        dey
        bne :-
        rts

pend:   lda #0
        sta CIA1+DDRA
        sta CIA1+DDRB
        sta CIA2+DDRB
        sta CIA2+PRB
        sta CIA1+PRA
        sta CIA1+PRB
        lda psv+2
        sta CIA1+DDRA
        lda psv+3
        sta CIA1+DDRB
        lda #$03
        sta CIA2+PRA
        lda psv+4
        sta CIA2+DDRA
        lda psv+1
        sta CPUPORT
        lda psv
        sta CPUDDR
        rts

; Waits past a port line's rise with its pull-up.
psettle:
        ldx #4                  ; 28 cycles with the RTS
:       dex
        bne :-
        rts

; U1: 16 readings.  U2: 18.
po_a:   lda #0
        sta tbi
        jsr pstart
        lda chip
        bne @u2
        lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        lda #PRA
        jsr po1
        lda #PRB
        jsr po1
        jmp pend
@u2:    lda #<CIA2
        sta cia
        lda #>CIA2
        sta cia+1
        lda #PRB
        jsr po1
        jsr po1a2
        jsr po2
        jmp pend

; U1: 35 readings.  U2: 21.
po_b:   lda #0
        sta tbi
        jsr pstart
        lda chip
        bne @u2
        lda #<CIA1
        sta cia
        lda #>CIA1
        sta cia+1
        jsr po3
        lda plugs               ; the motor runs only with the control ports' plug, but
        and #PLUG_CTRL          ; the readings are taken all the same
        beq :+
        jsr pmotor_on
:       jsr po3
        jsr pmotor_off
        jsr po8
        jmp pend
@u2:    lda #<CIA2
        sta cia
        lda #>CIA2
        sta cia+1
        jsr po4
        jsr po5
        jsr po6
        jmp pend

; PO1: each bit of port register A alone driven low, and the register read.
po1:    sta preg
        lda #0
        sta pbit
        lda #1
        sta pmask
@b:     ldy preg
        lda #0
        sta (cia),y
        iny
        iny
        lda pmask
        sta (cia),y
        jsr psettle
        ldy preg
        lda (cia),y
        jsr sput
        iny
        iny
        lda #0
        sta (cia),y
        asl pmask
        inc pbit
        lda pbit
        cmp #8
        bne @b
        rts

; PO1 on CIA2's PA2, which the user-port plug joins to ATN.
po1a2:  lda #$03
        sta CIA2+PRA
        lda #$3C
        sta CIA2+DDRA
        jsr psettle
        lda CIA2+PRA
        jsr sput
        lda #$38
        sta CIA2+DDRA
        jmp pbus

; PO2: each bit of CIA2's PB alone driven low, then all released.
po2:    lda #1
        sta pmask
@b:     lda #0
        sta CIA2+PRB
        lda pmask
        sta CIA2+DDRB
        jsr psettle
        lda CIA2+PRB
        jsr sput
        lda #0
        sta CIA2+DDRB
        asl pmask
        bne @b
        jsr psettle
        lda CIA2+PRB
        jmp sput

; PO3, and PO7 with the motor on: each bit of CIA1's PA driven low and PB read, then PB driven and PA read.  The harness
; joins bits of the same number.
po3:    lda #PRA
        sta preg
        lda #PRB
        sta pother
        jsr po3s
        lda #PRB
        sta preg
        lda #PRA
        sta pother
po3s:   lda #1
        sta pmask
@b:     ldy preg
        lda #0
        sta (cia),y
        iny
        iny
        lda pmask
        sta (cia),y
        jsr psettle
        ldy pother
        lda (cia),y
        jsr sput
        ldy preg
        iny
        iny
        lda #0
        sta (cia),y
        asl pmask
        bne @b
        rts

; PO8: SENSE, P4 of the 6510's port, driven low and released.  The cassette board joins it to CIA1's /FLAG.
po8:    lda CIA1+ICR
        lda CPUPORT
        and #<~SENSE_BIT
        sta CPUPORT
        lda CPUDDR
        ora #SENSE_BIT
        sta CPUDDR
        jsr psettle
        lda CIA1+ICR
        jsr sput
        lda CIA1+ICR
        jsr sput
        lda CPUDDR
        and #<~SENSE_BIT
        sta CPUDDR
        jsr psettle
        lda CIA1+ICR
        jmp sput

; PO4: ATN, CLK and DATA each asserted alone.  A line is asserted by making its PA bit an input, whose pull-up takes the
; C64's inverter high.  The plugs join ATN to PA2 and CLK, and DATA to CIA1's /FLAG.
po4:    jsr pbus
        lda CIA2+PRA
        jsr sput
        lda #$30                ; ATN
        jsr po4a
        lda #$28                ; CLK
        jsr po4a
        lda #$18                ; DATA
        jsr po4a
        lda #$38
po4a:   sta CIA2+DDRA
        jsr pbus
        lda CIA2+PRA
        jmp sput

; PO5: /FLAG2, joined to /PC2, after a PRB read, nothing, a PRB write, a PRA read, a PRA write and a read-modify-write
; of PRB, whose bits all read 0 so that it writes 0 twice.
po5:    lda CIA2+ICR
        lda CIA2+PRB
        jsr p5icr
        jsr p5icr
        lda #0
        sta CIA2+PRB
        jsr p5icr
        lda CIA2+PRA
        jsr p5icr
        lda #$03
        sta CIA2+PRA
        jsr p5icr
        lda #$F0                ; PB4 to PB7 low, and PB0 to PB3 with them through the plug
        sta CIA2+DDRB
        jsr psettle
        lda CIA2+ICR
        lsr CIA2+PRB
        jsr p5icr
        lda #0
        sta CIA2+DDRB
        rts
p5icr:  jsr psettle
        lda CIA2+ICR
        jmp sput

; PO6: PRB read 4, 5, 6, 8 and 16 cycles after PB4 is released, then PB0 (MOS 6510 datasheet, the instruction timings).
po6:    lda #<(CIA2 + PRB)
        sta ptr
        lda #>(CIA2 + PRB)
        sta ptr+1
        lda #$10
        jsr p6side
        lda #$01
p6side: sta pmask
        ldx #0
@c:     stx pbit
        lda #0
        sta CIA2+PRB
        lda pmask
        sta CIA2+DDRB
        jsr psettle
        jsr pgate
        ldy #0
        ldx pbit
        lda #0
        cpx #0
        beq @k4
        cpx #1
        beq @k5
        cpx #2
        beq @k6
        cpx #3
        beq @k8
        sta CIA2+DDRB
        nop
        nop
        nop
        nop
        nop
        nop
        lda CIA2+PRB
        jmp @got
@k4:    sta CIA2+DDRB
        lda CIA2+PRB
        jmp @got
@k5:    sta CIA2+DDRB
        lda (ptr),y
        jmp @got
@k6:    sta CIA2+DDRB
        nop
        lda CIA2+PRB
        jmp @got
@k8:    sta CIA2+DDRB
        nop
        nop
        lda CIA2+PRB
@got:   jsr sput
        jsr psettle
        ldx pbit
        inx
        cpx #5
        bne @c
        rts

; Finds each plug by one of its wires: one end is driven low, and the other must follow and rise again.
pdetect:
        lda CIA2+DDRA
        sta psv+4
        lda #0
        sta plugs
        sta CIA1+DDRA           ; a running KERNAL leaves PA all outputs
        sta CIA1+DDRB
        sta CIA2+DDRB
        sta CIA2+PRB
        sta CIA1+PRA
        lda #<CIA2
        sta ptr
        lda #>CIA2
        sta ptr+1
        lda #$01                ; the user port: PB0 to PB4
        ldx #$10
        ldy #DDRB
        jsr pdwire
        bcc :+
        lda #PLUG_USER
        jsr pdfound
:       lda #<CIA1
        sta ptr
        lda #>CIA1
        sta ptr+1
        lda #$80                ; the keyboard: PA7 to PB7
        ldx #$80
        ldy #DDRA
        jsr pdwire
        bcc :+
        lda #PLUG_KEYB
        jsr pdfound
:       jsr pmotor_on
        lda CPUPORT
        and #WRITE_BIT
        clc
        beq @nw                 ; WRITE didn't rise, so the keyboard's path is still closed
        lda #$01                ; the control ports: PA0 to PB0
        ldx #$01
        ldy #DDRA
        jsr pdwire
@nw:    php
        jsr pmotor_off
        plp
        bcc :+
        lda #PLUG_CTRL
        jsr pdfound
:       lda #$03
        sta CIA2+PRA
        lda #$38
        sta CIA2+DDRA
        jsr pbus
        lda CIA1+ICR            ; the cassette: SENSE to CIA1's /FLAG
        lda $01
        and #<~$10
        sta $01
        lda $00
        ora #$10
        sta $00
        jsr pbus
        lda CIA1+ICR
        pha
        lda $00
        and #<~$10
        sta $00
        pla
        and #$10
        beq :+
        lda #PLUG_CASS
        jsr pdfound
:       lda CIA2+PRA            ; the serial plug: ATN to CLK, read at PA6
        and #$40
        beq @ns
        lda #$30
        sta CIA2+DDRA
        jsr pbus
        lda CIA2+PRA
        and #$40
        php
        lda #$38
        sta CIA2+DDRA
        plp
        bne @ns
        lda #PLUG_SER
        jsr pdfound
@ns:    lda psv+4
        sta CIA2+DDRA
        jsr pbus
        lda CIA1+ICR
        rts

pdfound:
        ora plugs
        sta plugs
        rts

; Drives bit A of the DDR at (ptr),Y low and looks for the PRB bit X.  Sets the carry if it followed.
pdwire:
        sta pdd
        stx pdm
        sty pdy
        jsr pdrd
        beq @no                 ; already low: stuck, not a plug
        ldy pdy
        lda pdd
        sta (ptr),y
        jsr pbus
        jsr pdrd
        php
        ldy pdy
        lda #0
        sta (ptr),y
        jsr pbus
        plp
        bne @no
        jsr pdrd
        beq @no
        sec
        rts
@no:    clc
        rts
pdrd:  ldy #PRB
        lda (ptr),y
        and pdm
        rts
pgate:  ldx #0
        ldy #0
@l:     lda VIC_D011
        bmi @n
        lda VIC_D012
        cmp #BORDER_LINE
        beq @r
@n:     dex
        bne @l
        dey
        bne @l
@r:     rts
