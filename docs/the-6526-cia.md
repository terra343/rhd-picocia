# The 6526 Complex Interface Adapter

## What is a 6526?

The MOS 6526 Complex Interface Adapter, or CIA, is a chip that connects a computer to the world around it.  Commodore used it in the C64 and the C128, and in the 1571 disk drive.  The Amiga and the 1581 disk drive have a close relative, the 8520.

A processor spends its time working through a program, so it needs help with everything outside.  The CIA does several of those jobs in one chip:

- **Two 8-bit ports**, for reading and driving things like keys, joysticks and cables, with a handshake output and input called /PC and /FLAG.
- **Two 16-bit timers**, for anything that has to happen at the right moment.
- **A time-of-day clock** with an alarm, which keeps time from a 50 or 60 Hz signal.
- **An 8-bit serial port**, which sends or receives a byte one bit at a time.
- **An interrupt output**, for telling the processor that one of these needs attention.

What each of them is used for depends on the machine.  The first part of this page describes the chip itself, register by register, and the [Commodore 64](#commodore-64) section covers what its two CIAs do.

This page covers the 6526 and the 6526A.  The 8521 and the 8520 are mentioned where they differ.  [Where this comes from](#where-this-comes-from), at the end, has the measurements and documents behind it.

## The chip and its registers

The 6526 comes in a 40-pin DIP package.  The two ports, A and B, run down one side, and the data bus, the register select lines and the control inputs run down the other.

![The 6526 has its ports on one side and the bus on the other](images/6526/figure-1-pins.svg)

Figure 1: the 6526's pins, DIP-40 from above

To the CPU, the chip looks like 16 registers, picked by the four register select lines, RS0–RS3.  The chip responds only while its /CS line is low, and a register is read or written while φ2 is high.  Its /IRQ output is open drain: it can only pull the line low, and a pull-up on the board takes it high again.

A stock 6526 answers a read quickly.  The bits of an interrupt-register read reach 2.4 V 58–82 ns after /CS falls.

Behind the registers are six functional blocks, shown in Figure 2.  The timers feed port B and the serial port, and the interrupt control gathers five sources into one line.

![Six blocks sit behind the 6526 registers](images/6526/figure-2-blocks.svg)

Figure 2: the blocks inside the 6526 and the pins each one uses

### The register map

Each register's offset is counted from the chip's base address, which depends on the machine.

| Offset | Name | Read | Write |
| --- | --- | --- | --- |
| `$0` | PRA | port A's pins | port A's output register |
| `$1` | PRB | port B's pins | port B's output register |
| `$2` | DDRA | port A's directions | 1 makes a bit an output |
| `$3` | DDRB | port B's directions | 1 makes a bit an output |
| `$4` | TA LO | Timer A's count, low byte | Timer A's latch, low byte |
| `$5` | TA HI | Timer A's count, high byte | Timer A's latch, high byte |
| `$6` | TB LO | Timer B's count, low byte | Timer B's latch, low byte |
| `$7` | TB HI | Timer B's count, high byte | Timer B's latch, high byte |
| `$8` | TOD 10THS | tenths of a second; ends a latch | tenths; starts the clock |
| `$9` | TOD SEC | seconds | seconds |
| `$A` | TOD MIN | minutes | minutes |
| `$B` | TOD HR | hours and PM; latches the clock | hours and PM; stops the clock |
| `$C` | SDR | the serial data register | the serial data register |
| `$D` | ICR | the interrupt flags, then clears them | the interrupt mask |
| `$E` | CRA | control register A | control register A |
| `$F` | CRB | control register B | control register B |

Several registers do one thing when they are read and another when they are written: the timers, the time-of-day clock and the interrupt control.  The sections that follow explain each one.

### The control registers

Two control registers, CRA and CRB, set how the timers, the serial port and the clock behave.

| Bit | CRA (`$E`) | CRB (`$F`) |
| --- | --- | --- |
| 0 | START: 1 runs Timer A | START: 1 runs Timer B |
| 1 | PBON: Timer A's output on PB6 | PBON: Timer B's output on PB7 |
| 2 | OUTMODE: 0 a one-cycle pulse, 1 a toggle | as CRA, for PB7 |
| 3 | RUNMODE: 0 continuous, 1 one-shot | as CRA, for Timer B |
| 4 | LOAD: 1 forces the latch into the counter; always reads 0 | as CRA, for Timer B |
| 5 | INMODE: 0 counts φ2, 1 counts rising CNT edges | INMODE, with bit 6: φ2, CNT, Timer A's underflows, or Timer A's underflows while CNT is high |
| 6 | SPMODE: 0 serial input, 1 serial output | (INMODE's second bit) |
| 7 | TODIN: 0 a 60 Hz TOD input, 1 a 50 Hz input | ALARM: 0 TOD writes set the clock, 1 they set the alarm |

## Ports, /PC and /FLAG

### Data and direction

Each port has two registers: a data register, and a data direction register that says which bits are outputs.  A 1 in DDRA or DDRB makes that bit an output, driven from the data register; a 0 makes it an input.  Reading PRA or PRB returns the levels actually on the pins, for output bits as well as inputs.  Each line also has a pull-up inside the chip, so an input that nothing drives reads as 1.

A write takes effect at the end of its cycle.  After a write to DDRA, the pin moves 48–64 ns after /CS rises when the bit becomes an output at 0.  When it becomes an input and the pull-up takes the line high, that's 112–128 ns.

### PB6 and PB7 as timer outputs

Each timer can also drive a port B pin directly.  With PBON set in CRA, Timer A drives PB6; with PBON set in CRB, Timer B drives PB7, whatever DDRB says, and a read of PRB returns the timer's output.  OUTMODE chooses between a pulse one cycle long at each underflow and a level that flips at each underflow, and in toggle mode the output goes high when the timer starts.

### /PC

/PC is a handshake line.  It goes low for one cycle after each read or write of PRB, so a device on port B can take it as "data ready" or "data taken".  For a 16-bit transfer, software accesses port A first and port B second.

The pulse always begins in the cycle after the port B access.  After a single read of PRB, /PC falls 123.5–125.5 ns after the φ2 fall that ended the read, and rises 101.7–103.7 ns after the next φ2 fall.

When port B is accessed in consecutive cycles, the pulses merge into one unbroken low.  It starts in the cycle after the first access and lasts at most two cycles.  A read then a write (STA (zp),Y), a read and two writes (INC abs), and two reads and two writes (INC abs,X) each give one low of two cycles.

### /FLAG

/FLAG is the matching input.  A falling edge on it sets the FLAG bit in the interrupt register, so it can take another 6526's /PC, or any device's strobe.

## The timers

Each CIA has two timers, Timer A and Timer B.  Each one counts down from a value that software sets, and when it passes zero it can interrupt the processor, change a port line, and start again or stop.  Programs use them for anything that has to happen on time.

### Counter and latch

A timer is really two registers: a 16-bit counter that counts down, and a 16-bit latch that holds the value it starts from.  Reading a timer gives the counter, and writing one sets the latch.  The latch is copied into the counter when the timer underflows, when LOAD is written as 1, and when the high byte is written while the timer is stopped, but never by a write to the low byte.

At each underflow the timer sets its flag in the interrupt register and, with PBON set, drives PB6 or PB7.  In continuous mode it reloads and carries on; in one-shot mode it reloads and stops, clearing START.

Timer A counts φ2 cycles or rising edges on CNT.  Timer B can count either of those, or Timer A's underflows, or Timer A's underflows only while CNT is high.  Counting Timer A's underflows chains the two into one 32-bit timer.

### Cycle by cycle

A timer doesn't start the moment START is written.  It begins counting two cycles after the write, and switching its count source between φ2 and CNT takes the same two cycles.

Reloading costs a count.  At an underflow the reload takes the place of the next count, so a timer counting φ2 in continuous mode with a latch of N underflows every N + 1 cycles, not every N.  A forced load takes the place of a count in the same way.

In one-shot mode the timer stops in the cycle it underflows: a read of CRA in that cycle already shows START cleared, and a read one cycle earlier still shows it set.  Switching to one-shot in the cycle before an underflow still stops the timer there, but switching back to continuous has to happen two cycles before.

When nothing drives CNT, it sits high.

A write just before an interrupt is due doesn't stop it.  A write to Timer B's latch in the cycle before /IRQ is due to fall, and a write to CRB that stops Timer B in that same cycle, both leave /IRQ falling on time.

## Interrupts: the ICR and /IRQ

### Flags and mask

Five things can interrupt the processor: Timer A, Timer B, the TOD alarm, the serial port and a falling edge on /FLAG.  The interrupt control register, the ICR at offset `$D`, is really two registers that share one address.

Reading it returns the data register: a flag for each source, and IR in bit 7, which is set when a flagged source is also enabled in the mask.  Writing it sets the mask.  With bit 7 written as 1, each 1 bit sets that mask bit; with bit 7 written as 0, each 1 bit clears it; and 0 bits leave the mask alone.  /IRQ goes low when IR is set, and a read clears every flag and IR and releases /IRQ.

| Bit | Read: the data register | Write: the mask |
| --- | --- | --- |
| 0 | TA: Timer A underflowed | Timer A |
| 1 | TB: Timer B underflowed | Timer B |
| 2 | ALRM: the clock matched the alarm | the alarm |
| 3 | SP: the serial port filled or emptied | the serial port |
| 4 | FLG: a falling edge on /FLAG | /FLAG |
| 5, 6 | always 0 | not used |
| 7 | IR: an enabled flag is set | 1 sets, 0 clears, the bits written as 1 |

Because the mask can't be read back, a read-modify-write of `$D` doesn't preserve it.

### When /IRQ falls

The timing matters here, so it helps to count cycles from a timer's underflow, in cycle U.  The timer's flag reads as set from U + 1, and if its mask bit is set, /IRQ is low from U + 2.  What the CPU does around that moment decides whether /IRQ goes low at all, and for how long, shown in Figure 3.

A read of the ICR in cycle U finds nothing yet, and the interrupt follows as usual.  A read in U + 1 is the awkward case: it returns the flag without IR, clears it, and the interrupt never happens.  A read in U + 2 or U + 3 returns the flag with IR and releases /IRQ from the next cycle, so the line is low for one cycle or for two.

The mask has a similar edge.  Clearing the mask bit in U cancels the interrupt, but clearing it in U + 1 is too late: /IRQ falls in U + 2 and stays low until the ICR is read, because clearing a mask bit never clears IR once it is set.  Setting a mask bit while its flag is already set brings /IRQ low two cycles after the write.

Any other access in U + 1 leaves the fall where it was.  That covers a write to `$D` that changes no mask bit or sets another source's, a write to Timer B's latch, a read of its counter, and a CRB write that stops Timer B.

![Read the ICR in the cycle after the underflow and the interrupt never comes](images/6526/figure-3-irq.svg)

Figure 3: /IRQ around a timer underflow in cycle U, drawn by cycle, not to scale within a cycle

### Timer B's lost interrupt

Some 6526s lose Timer B's flag when the ICR is read in the cycle in which Timer B underflows.  Only a read in the very next cycle still sees the flag, and that read stops the interrupt.  Without one, the interrupt still comes if the mask bit is set.

Others keep it.  It comes down to a race inside the chip, so 6526s differ, and even one that normally keeps the flag can lose it now and then.  Of five we compared in the same C64, three lost it and two kept it.

So both are normal for a 6526.  PicoCIA follows the chips that lose the flag, unless you've set it to the later timing, which keeps it.

## The time-of-day clock

### Registers, latch and alarm

The time-of-day clock keeps tenths of a second (`$8`, bits 0–3), seconds (`$9`, bits 0–6), minutes (`$A`, bits 0–6) and hours (`$B`, bits 0–4, 1 to 12, with PM in bit 7), all in BCD.  Bits that don't exist read as 0.  The clock counts cycles on the TOD pin: CRA bit 7 says whether that signal is 50 Hz or 60 Hz, and the tenths advance once every 5 or 6 of its cycles.

Reading the clock takes some care, because it keeps running while a program reads it.  Reading the hours latches all four registers while the clock runs on underneath, and the latch holds until the tenths are read.  So a program that reads the hours must then read the tenths.

Setting it works the other way round: writing the hours stops the clock, and writing the tenths starts it again.

The alarm uses the same registers.  With CRB bit 7 set, those writes set the alarm instead of the time.  The alarm can't be read back, since a read always returns the time, and when the time equals the alarm, ALRM sets in the ICR.

The PM bit changes as the hours go from 11 to 12.  It also flips when a program writes 12 to the hours, so `$12` reads back as `$92`, and `$92` as `$12`.

### What the data sheet leaves out

After power-on, the clock is stopped, and it usually reads 1:00:00.0 AM with the alarm at 0:00:00.0.  Now and then a chip comes up at PM or with its minutes at 1, so a program should always set the clock before using it.

The clock counts rising edges of the TOD pin.

The divider that turns TOD cycles into tenths starts with the clock.  In 60 Hz mode the tenths first advance on the sixth rising edge after the tenths write that starts a stopped clock, every time.  A tenths or seconds write while the clock runs doesn't restart the count.

The alarm is compared on writes as well as on ticks.  A write that changes a time or alarm register and makes the two equal sets ALRM, even with the clock stopped, but rewriting a register with the value it already holds doesn't.  An alarm write counts as much as a time write, and the tenths take part in the compare.

There is also one extra compare as the seconds wrap.  When the seconds roll over from 59 to 00, the chip compares the alarm once more against tenths 0, seconds 0 and the old minutes and hours, before the minutes advance.  So an alarm set to a whole minute fires twice, a minute apart: one set to 0:05:00.0 fires when the clock gets there, and again as it rolls over from 0:05:59.9 to 0:06:00.0.  The tenths carry and the minutes' rollover make no extra compare, and nor does the hour carry, 12 to 1 included.

### When a tick shows

A new tenths value doesn't appear straight away.  The tenths register shows it 13–16 φ2 cycles after the TOD pin's rising edge, and the figure varies with where the edge falls in the φ2 cycle, because the chip first takes the pin into its own clock.

## The serial port

The serial port sends or receives a byte one bit at a time.  Its data register, SDR at `$C`, is an 8-bit shift register with a buffer, and CRA's SPMODE bit chooses the direction.

In input mode, each rising edge on CNT shifts in the bit on SP.  After eight of them the byte moves into SDR, and the SP flag sets in the ICR.

In output mode, Timer A, running continuously, sets the rate.  The chip toggles CNT at each of Timer A's underflows, so one bit goes out for every two underflows, at most φ2 ÷ 4.  Writing to SDR starts the transmission, with CNT as an output.  Each bit is valid on SP from one falling edge of CNT to the next, and after eight CNT pulses the SP flag sets in the ICR.  If SDR was written again before then, the next byte follows without a gap; if not, CNT returns high and SP holds the last bit.

Both directions send the most significant bit first.

Each byte sent raises exactly one serial port interrupt.

At the end of an output byte, the SP flag sets four cycles after the last shift.  Changing SPMODE in the middle of an output byte abandons it, and forgets a byte still waiting in SDR.

## Reset

A low on /RES puts the chip into a known state.  The ports become inputs with their data registers at 0, though a read returns all 1s through the pull-ups.  The timer control registers go to 0 and the timer latches to all 1s, the other registers go to 0, and the PB6 and PB7 toggle outputs go low.

The time-of-day clock is the exception.  After power-on it's stopped, and it usually reads 1:00:00.0 AM.

## Old and new 6526s

Commodore changed the CIA around 1986, so there are two kinds, usually called old and new.  The old kind is the original 6526, and the new kind is the 8521.

| Part | What it is |
| --- | --- |
| 6526 | The original part, rated for 1 MHz |
| 6526A | The same function, rated for 2 MHz |
| 8521 | The later design, with the same pins |
| 8520 | The Amiga's version.  Its clock is a 24-bit binary counter in place of BCD time, so it isn't interchangeable with a 6526 |

The main difference is that a new chip's timer interrupts come one cycle sooner.  Most programs never notice, but one that counts cycles very closely can.  PicoCIA behaves like the old kind to begin with, and you can set it to behave like the new kind from [CIAgnostics](ciagnostics.md).

The marking doesn't tell you which kind you have, because some of the new chips were sold as a 6526 or a 6526A.  We have a 6526A from 1986 that's old and two from 1990 that are new.  Wolfgang Lorenz's test programs tell them apart: old chips pass all of his CIA tests, and new ones fail NMI, ICR01, IMR, CIA1TAB and CIA1TA.

## Commodore 64

A C64 has two 6526s.  The one marked U1 on the board is CIA 1, at `$DC00`, and the one marked U2 is CIA 2, at `$DD00`.

### What each one does

The two chips look after different parts of the machine, shown in Figure 4.  CIA 1 scans the keyboard, reads the joysticks, takes the cassette's read line on /FLAG and interrupts the 6510 on IRQ.  CIA 2 selects which memory bank the VIC-II sees, drives and reads the serial bus to the disk drive, serves the user port, and interrupts the 6510 on NMI.  Both chips' TOD pins take the same 50 or 60 Hz signal, made from the power supply's AC.  The KERNAL leaves the clock set for 60 Hz, so on a PAL machine it runs at five-sixths speed until a program sets bit 7 of CRA.

![CIA 1 serves the keyboard and interrupts on IRQ; CIA 2 serves the serial bus and user port and interrupts on NMI](images/6526/figure-4-wiring.svg)

Figure 4: what each CIA's pins reach in a C64; arrows show the direction of each signal

SP and CNT, the serial port's two lines, reach only the user port.  The KERNAL, the disk drive and the cassette never use them.

### How the C64 reaches them

Both CIAs sit on the 6510 processor's bus, shown in Figure 5, and the C64's address decoding picks which one a cycle is for.  The PLA decodes the top four address bits and enables a 74LS139 for the I/O area.  The 74LS139 then decodes A8–A11, giving CIA 1 its /CS for `$DC00`–`$DCFF` and CIA 2 its /CS for `$DD00`–`$DDFF`.  Only A0–A3 reach the CIAs, so each chip's 16 registers repeat every 16 bytes through its page.

![Both CIAs hang on the 6510 bus, and an address decoder gives each its chip select](images/6526/figure-5-bus.svg)

Figure 5: the bus side of the two CIAs in a C64; D0–D7 run both ways

The C64 gives a CIA a fixed time to answer a read, and in the tightest one we've measured that's 287 ns.  A stock 6526 needs less than a third of it.  [How we test](testing.md#the-read-window) has the figures for each machine.

## Where this comes from

The facts on this page come from our own measurements of 6526s in real C64s, from MOS's data sheet, and from Wolfgang Lorenz's model of the chip and his test programs, which a real 6526 passes.  Where they disagree, we go with the real chip.  The 8521's timing comes from the work of the VICE and reDIP-CIA projects, and from our own measurements of the two CIAs in a C64 made in 1990, and the 8520's details from its own data sheet.

### How we measure

We use two methods.  For timing, a Rigol DHO804 oscilloscope with 10× passive probes is connected to the pins of a stock 6526 in its socket.  A program on the C64 repeats one access pattern over and over, and each delay is read from single acquisitions, with edges taken at 1.4 or 1.5 V unless the text says otherwise.

For behaviour, we use what we call listen mode.  The stock 6526 stays in its socket and does the work, while a PicoCIA HW 1.0 board on a DIP-40 test clip watches it.  The board captures every bus cycle and every pin, steps its own model of the 6526 in step with φ2, and compares each read the CPU makes with what the model predicted.  It drives nothing.  Where the two agree exactly over millions of reads, the chip does what the model does.  Where they differ, the log records what the chip did and in which cycle.

These are the chips we've measured, in the C64s described in [how we test](testing.md#the-read-window):

| Chip | Date code | Where measured |
| --- | --- | --- |
| 6526 | week 31, 1984 | C64 #1, U1 |
| 6526 | week 31, 1984 | C64 #1, U2 |
| 6526 | week 30, 1984 | C64 #1, U1 |
| 6526 | week 30, 1984 | C64 #1, U2 |
| 6526R4 | week 24, 1983 | C64 #1, U1 |
| 6526R4 | week 24, 1983 | C64 #1, U2 |
| 6526A | week 46, 1986 | C64 #1, U1 |
| 6526A | week 46, 1986 | C64 #2, U1 |
| 6526A | week 25, 1990 | C64 #3, U1 |
| 6526A | week 25, 1990 | C64 #3, U2 |

### The documents

- **The 6526 data sheet.**  MOS Technology, 6526 Complex Interface Adapter.  [A recreated copy](https://6502.org/documents/datasheets/mos/mos_6526_cia_recreated.pdf).
- **The 8520 data sheet.**  Commodore, 8520 Complex Interface Adapter.
- **Lorenz.**  Wolfgang Lorenz, [A Software Model of the CIA6526](https://ist.uwaterloo.ca/~schepers/MJK/cia6526.html), and his C64 Emulator Test Suite, version 2.15.
- **reDIP-CIA.**  Dag Lem, [a 6526 / 8521 / 8520 in SystemVerilog](https://github.com/daglem/reDIP-CIA).  Read for its behaviour only.
- **VICE.**  [The VICE emulator](https://vice-emu.sourceforge.io/), its 6526 core, and [its own record of the serial port's timing fault](https://sourceforge.net/p/vice-emu/bugs/1219/).
- **The C64's schematic.**  Commodore, the 250407 board.
