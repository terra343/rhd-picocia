<p align="center">
  <img src="docs/images/picocia-banner.svg" alt="PicoCIA" width="100%">
</p>

# PicoCIA

**A modern replacement for the MOS 6526 CIA.**

The 6526 CIA connects a machine to the world around it.  A damaged or worn-out chip needs replacing, and originals aren't getting any easier to find.  PicoCIA solves that problem by recreating the 6526 using modern, inexpensive components.  It's a small board with the same 40 pins, so it goes where the old chip was and there are no extra wires to solder.

PicoCIA is an open source project, so you can build your own and contribute to its ongoing development.  If you'd rather watch than read, Lee from More Fun Retro has made an [introduction video](https://youtu.be/Vs3sHKurgzg).

![Two red PicoCIA boards on a wooden bench, each with a USB-C connector at one end and two rows of pins underneath](docs/images/picocia-boards.jpg)

## What the CIA does

CIA stands for Complex Interface Adapter, and it's the chip that connects a computer to the world around it.  It has two ports for things like keys, joysticks and cables, two timers, a clock with an alarm and a serial port.  A lot of software depends on those timers, so when a CIA fails, the machine is in trouble.

There's a lot more about the chip, and how to tell the old ones from the new, in [the 6526 Complex Interface Adapter](docs/the-6526-cia.md).

## Where it works, and where we're going next

Several Commodore machines use the MOS 6526, or a very close relative.

### Today

- **Commodore 64:** PicoCIA works here today, and it's the machine we test in.  You can replace either of its two CIAs, or both.
- **Commodore 128:** it has two of the same chips, so PicoCIA should work in C64 mode, and in C128 mode at the normal 1 MHz speed.  We haven't tested it yet, and we're less sure about the 2 MHz FAST mode, so please let us know how you get on.

### Roadmap

- **Commodore Amiga 500:** please don't fit PicoCIA in one yet.  The Amiga's chip is the 8520, which has the same pins but talks to the computer with different timing, and has a simple counter where the 6526 has a clock.  The C64 firmware won't answer the Amiga, and it pulls on the reset line as it starts up.  Work has started on a version for the 8520.
- **Commodore 1571:** the pins are the same here too, but the drive can run its CIA at 2 MHz, which is too fast for the C64 firmware.  It only uses a few of the chip's functions, so we think a cut-down firmware for the stand-alone 1571 is possible.
- **Commodore 1581:** this one uses the 8520, so it will follow once the Amiga version is finished.

## Getting one going

If your CIAs are in sockets, this is a fairly quick job.  If they're soldered in, the old chip has to be desoldered first, and that takes a lot more care.

1. Order a v1.1 board through our [PCBWay shared project](https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html), or send the [design files](hardware/README.md) to your favourite PCB supplier.
2. Download the [latest firmware](https://github.com/theretroloft/rhd-picocia/releases/latest), which is v1.1.1 for the Commodore 64, and copy it onto the board over USB.  It's easiest to do this before the board goes into your machine.
3. Take the old chip out and fit PicoCIA in its place.

[Getting started](docs/getting-started.md) has more in-depth instructions.

## CIAgnostics

CIAgnostics is our own test cartridge for the Commodore 64, and it checks both CIAs.  It comes with the [latest release](https://github.com/theretroloft/rhd-picocia/releases/latest).  To run it, you'll need a cartridge that can run other cartridges, such as a Kung Fu Flash.  [How to use CIAgnostics](https://picocia.com/ciagnostics/) covers running it and reading the results.

## What's on the board

The main chip is a Raspberry Pi RP2354B, which is from the same family as the one on a Raspberry Pi Pico 2.  A 6526 has separate circuits for its ports, timers, clock and interrupts.  On PicoCIA, the firmware does the work of all of them, in step with the machine's own clock.

PicoCIA can use the timing of the original 6526 or the later 8521.  It's set to the original to begin with, and you can change either socket from CIAgnostics.

PicoCIA takes its power from the machine through the socket.  The USB-C connector and the button are only there for putting firmware on it, and it doesn't use USB at all once it's running.  You can update it without taking it out, as long as the machine is off.

The source code is in the [firmware](firmware/README.md) folder, if you'd like to build it yourself.  As PicoCIA is open source you can change it, and you're welcome to.  It helps to know before you start that the firmware is very sensitive to timing.  Even a small change can move other code to a different place in memory, and that alone can stop a PicoCIA from working correctly, so it's worth testing each change properly and in isolation.  We're happy to help and advise, and there's more in [how to contribute](CONTRIBUTING.md).

## How PicoCIA has been tested

PicoCIA has had a lot of testing, and it started before there was any firmware.  We listened first, by measuring how the original chips behave inside a C64.  Then we built something, tested it, learned from it and went round again, and that's still how we work.

There's more information in [how we test](docs/testing.md).

## Questions, faults and ideas

PicoCIA has its own channel on the [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9).  It's the best place to ask questions, find out more about how it works, or suggest a change you'd like to see become part of PicoCIA.

If you've found a fault, please [open an issue](https://github.com/theretroloft/rhd-picocia/issues) so that it doesn't get lost.

### Known issues

The faults we've confirmed but haven't released a fix for are in our [list of known issues](https://github.com/theretroloft/rhd-picocia/issues?q=is%3Aissue%20state%3Aopen%20type%3ABug%20label%3Aconfirmed), where you can read more, or tell us you've seen them too.

## Credits

[More Fun Retro](https://www.youtube.com/@MoreFunRetro) set the challenge that started the project.  [sodiumlightbaby](https://github.com/sodiumlb) designed the board.  [theretroloft](https://github.com/theretroloft) writes and tests the firmware.  PicoCIA builds on the approach of [PIVIC and OCULA](https://github.com/sodiumlb/ocula-pivic-firmware), sodiumlightbaby's replacements for the VIC-20's video chip and the Oric's ULA.

## Licence

The firmware and the board are BSD-3-Clause and the documentation is CC BY 4.0, so you can change PicoCIA, and make and sell your own boards.  The PicoCIA name and logo aren't part of that.  You may use them for an unmodified PicoCIA that isn't for profit, such as a group buy for your retro community.  If you've changed it, or you're selling it for profit, you may say that it's "based on PicoCIA" or "compatible with PicoCIA", but you may not call it PicoCIA, or use a name or logo that could be mistaken for it.

Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord).  The full wording is in [LICENCE.md](LICENCE.md).
