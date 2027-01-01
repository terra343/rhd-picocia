# How we test

A 6526 can look as if it's working and still be wrong.  The keyboard works and a game loads, and then one program misbehaves because an interrupt arrived a few cycles late.  To find that sort of fault, you have to check the chip much more closely than normal use does.

This page covers the C64s we've measured, the tests we run and what the results were.  If you'd like to run the tests yourself, [CONTRIBUTING.md](../CONTRIBUTING.md#testing-a-change-to-the-firmware) explains how.

## The read window

When the C64 wants something from a CIA, such as which key is being pressed, it selects the chip and gives it a fixed amount of time to answer.  It doesn't check that the answer has arrived.  It takes whatever is there when the time is up, so a chip that's too slow gets read wrongly.  That amount of time is what we call the read window, and on a C64 it's around 300 nanoseconds, or 300 billionths of a second.

The original 6526 was made for this.  PicoCIA's answers come from firmware, so we had to know exactly how long it has, and that depends on the C64.  We put an oscilloscope on both CIA sockets of eleven machines, with their original chips fitted, and timed thousands of reads.

| No. | Board | PLA | Video | Read window |
| --- | --- | --- | --- | --- |
| 1 | 250407 | Original | PAL | 287 ns |
| 2 | 250425 | GAL | PAL | 303 ns |
| 3 | 250469, from a C64C | SuperPLA | PAL | 346 ns |
| 4 | KU-14194HB | Original, a 93459 | PAL | 301 ns |
| 5 | 326298 Rev A | Original, an 82S100N | PAL | 310 ns |
| 6 | 250407 Rev C | GAL | PAL | 292 ns |
| 7 | 250407 | GAL | PAL | 317 ns |
| 8 | 250407 | Original | PAL | 306 ns |
| 9 | 250407 Rev B | GAL | PAL | 320 ns |
| 10 | 250407 Rev B | GAL | PAL | 317 ns |
| 11 | 250425, made by Drean in Argentina | Original | PAL-N | 289 ns |

Each figure is the shortest time we saw on the tighter of the two sockets.  The processor needs the answer to be ready 100 nanoseconds before it takes it, and we've already allowed for that.  The PLA is the chip that selects the CIA, and a GAL is a modern replacement for it.

You can't tell from the board number how tight a C64 will be, because the six 250407s are anywhere from 287 to 320.  Number 1 is the tightest of them all, so it's the one we do most of our testing on.  If PicoCIA answers quickly enough for number 1, it's quick enough for the other ten.

The slowest answer we've timed with v1.1.1's read code in number 1 is 272.5 nanoseconds.

## The VICE tests

VICE is a C64 emulator, and its developers keep a large collection of small programs for checking that it behaves like the real thing.  We don't run them in the emulator.  They're ordinary C64 programs with the right answers built in, so they work just as well on a real C64 with PicoCIA fitted.

We've put 54 of them on one cartridge, which runs them in turn and lists the results.  The results in the full list are for v1.1.1 in number 1, with a PicoCIA in each socket, set to the timing of the original 6526.  All 54 passed.

| Part of the chip | Programs | What they check |
| --- | --- | --- |
| Timers | 9 | That both timers count and set their flags in the right cycle, including when one is counting the other |
| Interrupts | 4 | That an interrupt arrives in the right cycle, and that reading the interrupt register clears it properly |
| Serial port | 31 | That a byte takes the right time to send, over a range of speeds, on both chips |
| Clock and alarm | 10 | That the clock counts correctly, changes between AM and PM at the right time and sets off the alarm |

The numbers in the full list are our own, and they skip the programs in the collection that we don't run every time.  Two that we leave out altogether are `ciaports` and `ghosting`, because they need a chip that can drive its port pins high.  PicoCIA never does that, because two chips driving the same wire in opposite directions can damage each other.

The programs are in the CIA folder of [VICE's test programs](https://github.com/libsidplayfp/VICE-testprogs/tree/master/CIA), and you can load any of them yourself.

The programs with `sdr-icr` in their names read the interrupt register on every cycle while a chip sends a byte.  The timer value sets how fast the byte goes, and 0 is the fastest.  The generic ones leave out the cycles where one good chip can differ from another.

| Our number | Program | What it checks | Result |
| --- | --- | --- | --- |
| 006 | `irqdelay-cia1-4-old` | A timer interrupt on CIA 1 arrives in the cycle an original 6526 would give, and not the one a later chip would | Pass |
| 007 | `irqdelay-cia1-oneshot-4-old` | The same, with the timer set to run once | Pass |
| 020 | `cia-sdr-delay` | How long the serial flag takes to set, with the byte written at different points in the timer's count | Pass |
| 021 | `cia1-sdr-icr-0` | CIA 1 sends a byte, timer value 0 | Pass |
| 022 | `cia1-sdr-icr-0_7f` | CIA 1 sends a byte, every timer value from 0 to 127 | Pass |
| 023 | `cia1-sdr-icr-19` | CIA 1 sends a byte, timer value 19 | Pass |
| 024 | `cia1-sdr-icr-1_7f` | CIA 1 sends a byte, every timer value from 1 to 127 | Pass |
| 025 | `cia1-sdr-icr-3` | CIA 1 sends a byte, timer value 3 | Pass |
| 026 | `cia1-sdr-icr-39` | CIA 1 sends a byte, timer value 39 | Pass |
| 034 | `cia1-sdr-icr-4_7f` | CIA 1 sends a byte, every timer value from 4 to 127 | Pass |
| 035 | `cia1-sdr-icr-generic-0` | CIA 1 sends a byte, timer value 0, generic | Pass |
| 036 | `cia1-sdr-icr-generic-0_7f` | CIA 1 sends a byte, every timer value from 0 to 127, generic | Pass |
| 037 | `cia1-sdr-icr-generic-19` | CIA 1 sends a byte, timer value 19, generic | Pass |
| 038 | `cia1-sdr-icr-generic-1_7f` | CIA 1 sends a byte, every timer value from 1 to 127, generic | Pass |
| 039 | `cia1-sdr-icr-generic-3` | CIA 1 sends a byte, timer value 3, generic | Pass |
| 040 | `cia1-sdr-icr-generic-39` | CIA 1 sends a byte, timer value 39, generic | Pass |
| 041 | `cia1-sdr-icr-generic-4_7f` | CIA 1 sends a byte, every timer value from 4 to 127, generic | Pass |
| 042 | `cia1-sdr-icr-test2-0_7f` | CIA 1 sends a byte, every timer value from 0 to 127, second version | Pass |
| 043 | `cia2-sdr-icr-0` | CIA 2 sends a byte, timer value 0 | Pass |
| 044 | `cia2-sdr-icr-0_7f` | CIA 2 sends a byte, every timer value from 0 to 127 | Pass |
| 045 | `cia2-sdr-icr-19` | CIA 2 sends a byte, timer value 19 | Pass |
| 046 | `cia2-sdr-icr-1_7f` | CIA 2 sends a byte, every timer value from 1 to 127 | Pass |
| 047 | `cia2-sdr-icr-3` | CIA 2 sends a byte, timer value 3 | Pass |
| 048 | `cia2-sdr-icr-39` | CIA 2 sends a byte, timer value 39 | Pass |
| 056 | `cia2-sdr-icr-4_7f` | CIA 2 sends a byte, every timer value from 4 to 127 | Pass |
| 057 | `cia2-sdr-icr-generic-0` | CIA 2 sends a byte, timer value 0, generic | Pass |
| 058 | `cia2-sdr-icr-generic-0_7f` | CIA 2 sends a byte, every timer value from 0 to 127, generic | Pass |
| 059 | `cia2-sdr-icr-generic-19` | CIA 2 sends a byte, timer value 19, generic | Pass |
| 060 | `cia2-sdr-icr-generic-1_7f` | CIA 2 sends a byte, every timer value from 1 to 127, generic | Pass |
| 061 | `cia2-sdr-icr-generic-3` | CIA 2 sends a byte, timer value 3, generic | Pass |
| 062 | `cia2-sdr-icr-generic-39` | CIA 2 sends a byte, timer value 39, generic | Pass |
| 063 | `cia2-sdr-icr-generic-4_7f` | CIA 2 sends a byte, every timer value from 4 to 127, generic | Pass |
| 064 | `cia2-sdr-icr-test2-0_7f` | CIA 2 sends a byte, every timer value from 0 to 127, second version | Pass |
| 069 | `dd0dtest` | What `$DD0D` gives when it's read before, during and after an NMI, by several different instructions | Pass |
| 070 | `dd0drw` | A write to the interrupt register also reads it a cycle earlier, and that read clears the flag.  The game Bounty Bob relies on it | Pass |
| 073 | `cia-timer-oldcias` | Both timers on both chips: the interrupt register around the moment each timer runs out, with interrupts off and on | Pass |
| 074 | `cia-timer-alt-oldcias` | The same tests as 073, showing the values that were read | Pass |
| 084 | `4todcia1` | Starting the clock at the alarm time over and over: the alarm goes off every time except the second | Pass |
| 085 | `5tod` | The same, setting the clock back after each run with no alarm, so that the alarm goes off every other time | Pass |
| 086 | `6tod` | The same, setting the clock back after every run, so that the alarm always goes off | Pass |
| 088 | `hour-test` | All 24 hours, and when AM changes to PM | Pass |
| 089 | `fix-hour` | What the hours do when they're set to a value that isn't a real time | Pass |
| 090 | `fix-min` | The same for the minutes | Pass |
| 091 | `fix-sec` | The same for the seconds | Pass |
| 092 | `fix-tsec` | The same for the tenths of a second | Pass |
| 102 | `hzsync6` | Switching the clock between 50 and 60 Hz while it's running.  It's for PAL machines only | Pass |
| 109 | `cia3` | The interrupt flags of both timers | Pass |
| 110 | `cia3a` | More on the interrupt flags of both timers | Pass |
| 111 | `cia4` | More on the interrupt flags of both timers | Pass |
| 113 | `cia6` | One timer counting the other | Pass |
| 114 | `cia7` | More on one timer counting the other | Pass |
| 115 | `cia8` | The interrupt flags when one timer is counting the other | Pass |
| 121 | `cia14` | The values of both timers when one is counting the other | Pass |
| 122 | `cia15` | The clock's registers and how it counts | Pass |

## Lorenz's test suite

Wolfgang Lorenz wrote his test suite to help people who were making C64 emulators, and it covers a lot more than the CIAs.  We run the twenty programs that test the CIAs, one after another in a loop.  They cover the timers, the interrupts and the signals that the timers can send out on the port pins.

| Program | What it checks |
| --- | --- |
| `irq` | A timer interrupt from CIA 1, arriving at each cycle of every kind of instruction |
| `nmi` | The same for CIA 2, whose interrupt is the NMI |
| `cia1ta` | CIA 1's Timer A, counting system clock cycles |
| `cia1tb` | CIA 1's Timer B, counting system clock cycles |
| `cia2ta` | CIA 2's Timer A, counting system clock cycles |
| `cia2tb` | CIA 2's Timer B, counting system clock cycles |
| `cia1tb123` | CIA 1's Timer B in the first three cycles after its control register is written |
| `cia2tb123` | The same for CIA 2 |
| `cia1pb6` | The signal that CIA 1's Timer A sends out on PB6 |
| `cia1pb7` | The signal that CIA 1's Timer B sends out on PB7 |
| `cia2pb6` | The signal that CIA 2's Timer A sends out on PB6 |
| `cia2pb7` | The signal that CIA 2's Timer B sends out on PB7 |
| `cia1tab` | Both timers, their two port pins and the interrupt register, cycle by cycle, when Timer B is counting Timer A |
| `loadth` | Writing a timer's high byte loads the timer only when it's stopped |
| `cnto2` | Switching a timer between the system clock and the CNT pin takes effect two cycles later |
| `icr01` | Reading the interrupt register just before, during and just after a timer runs out |
| `imr` | Turning on an interrupt whose flag is already set makes it happen, and only reading the interrupt register clears it |
| `flipos` | Turning one-shot mode on or off around the cycle when the timer runs out |
| `oneshot` | A timer set to run once shows that it's stopped in the right cycle |
| `cntdef` | The CNT pin is high when nothing is using it |

## CIAgnostics

[CIAgnostics](ciagnostics.md) is our own test cartridge.  It checks both CIAs and nothing else, and it compares each one with readings we took from original 6526s in number 1, over ten separate power-ons.  For the later chip, it uses readings from the two CIAs in a C64 made in 1990.  It works with original chips as well, so it isn't only for PicoCIA.

Some of its tests send a signal out of one port and check that it arrives at another, so we fit the loopback plugs from a Commodore 586220 diagnostic harness.  With firmware v1.1.1 in both sockets, every test passed with all of the plugs fitted, and then 20 times in a row without the keyboard plug.  Since then, we've added two tests that check the CNT pin, the serial port and the interrupts to the cycle.  With those in, it's passed five times in a row with the old timing and five with the new.

## What we haven't tested

Millions of C64s were made, in a lot of different versions, and people plug all sorts of things into them.  We've measured eleven and do most of our testing in one, so we can't promise that PicoCIA will work in every machine, or with every cartridge, drive and program.

If you're using PicoCIA in something that isn't on our list, we'd like to [hear how you got on](../CONTRIBUTING.md#if-it-does-work).  If something doesn't work, please [open an issue](https://github.com/theretroloft/rhd-picocia/issues).
