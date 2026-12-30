# Getting started

PicoCIA goes in the place of the original CIA chip, a 6526 or the later 8521.  You put the firmware on the board, take the old chip out and fit PicoCIA instead.  If the old chip is in a socket, that's a fairly quick job.  If it's soldered in, it has to be desoldered first, and that's where most of the work is.

Ordering a board, choosing how to fit it and putting the firmware on are the same whichever machine it's for, so they come first.  After that, there's a section for each machine:

- [Commodore 64](#commodore-64)

That's the only one for now, and we'll add the others as PicoCIA is ready for them.  [Where it works](../README.md#where-it-works-and-where-were-going-next) says how far along each one is, so please check there before you fit it in anything else.

You'll need:

- a PicoCIA v1.1 board for each chip you're replacing
- a computer with a USB port, and a USB-C cable that carries data as well as power

Apart from the CIA fault, the machine should be in good health.  Do the basic checks first, such as whether it powers on, because a new CIA won't fix a fault somewhere else.

You fit PicoCIA at your own risk.  A board that's built or fitted incorrectly could damage itself, the machine it's in or something connected to it.  If you're not sure about a step, please ask in the PicoCIA channel on the [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9) before you turn it on.

## Order a board

The easiest way is through our [PCBWay shared project](https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html).  You can also send the design files to a supplier of your choice, and [the board's page](../hardware/README.md) lists the files and what to ask for.

The pins that go into the socket aren't on the parts list, because there's more than one way to fit PicoCIA.  It's worth deciding on that before you order.

## Choose how to fit it

How you mount PicoCIA is up to you.  On the board, you can use:

- turned pin headers, which are round and close to the size of a chip's own legs
- square pin headers, as long as they're thin enough for your socket, because thicker ones can stretch the contacts

In the machine, it can go in:

- the existing socket
- a new socket, if the old one is worn or the original chip was soldered in
- the machine's own board, soldered directly

If you don't have a preference, we'd suggest turned pin headers and a turned pin socket.

If you're keeping the existing socket, check it first, particularly if it's an original single wipe socket.  Those only grip one side of each pin, and after forty years they don't always grip it very well.  A bad contact can look just like a faulty chip.

Soldering PicoCIA straight in doesn't stop you from updating it, because it can be flashed where it is as long as the machine is off.

## Put the firmware on the board

Each machine needs the firmware that was made for it.  The [latest firmware](https://github.com/theretroloft/rhd-picocia/releases/latest) is v1.1.1, and it's for the Commodore 64.

It's easiest to do this before the board is fitted.  If it's already in, turn the machine off first, and don't turn it on again until you've unplugged the USB cable.

1. Download the firmware.  It's the file ending in `.uf2`.
2. Hold down the BOOTSEL button while you plug the board into your computer.  It's the only button on the board, near the PicoCIA logo.
3. A drive called RP2350 appears.  Copy the `.uf2` file onto it.
4. The drive disappears when it's finished, and you can unplug the cable.  Your computer may complain that the drive wasn't ejected properly, but that's normal.

If the drive doesn't appear, make sure BOOTSEL is held down before the cable goes in.  If it is, try a different cable, because a lot of them only carry power.

Once the firmware is on, plugging the board into a computer again won't appear to do anything.  PicoCIA doesn't use USB while it's running, so the drive only comes back if you hold BOOTSEL as you plug it in.

## Commodore 64

The C64 has two CIAs, the 40-pin chips marked U1 and U2.  U1 reads the keyboard and joysticks and listens to the cassette deck, and U2 handles the disk drive and most of the user port.  You can replace either of them or both, and they both use the same firmware, so it doesn't matter which board goes in which socket.

On a long board, both CIAs are in the top left corner as you look at it from the front.  On a short board they're apart, with one in the bottom left and the other over on the right, next to the keyboard connector.

Use a power supply that you trust, because a faulty one can damage a new board just as easily as an old chip.

### Take the old chip out

Turn the C64 off and unplug everything from it.  These chips are easily damaged by static, so touch something earthed before you start.

If the chip you're replacing still works, keep it.  Being able to put a known good chip back is very useful when you're trying to track down a fault.

If the chip is in a socket, you may find that a squirt of contact cleaner makes it easier to remove, but let it dry before you turn the C64 back on.  With a suitable lever, lift the chip a little at each end in turn so that the legs come out straight, and take care not to scratch the board underneath.

If the chip is soldered in, **take your time**.  We'd recommend reflowing the old solder and using a desoldering gun at a suitable temperature.  Forty pins on an old board is a lot to get wrong, so if you haven't done this before, or you're unsure, it's worth seeing if you can find some help locally.

Your local community may also have scrap boards you can practise on, which is a great way to learn without damaging anything.

### Put PicoCIA in

The USB connector points to the back of the C64, so you can always tell which way round the board goes.  Pin 1 also has a square marking around its hole.

Line up all the pins before you press down, and check that the board isn't one hole along in the socket, as that's easily done (ask me how I know).  Press it down evenly and make sure it isn't touching any of the parts around it.

If you're fitting two, fit one and test it before you fit the second.

### Turn it on

You should get the usual blue screen with `READY.` and a blinking cursor.

The LED on the board is off by default, so don't worry if it doesn't light up.  You can turn it on from the CIAgnostics opening screen.

If PicoCIA is in U1, try the keyboard, both joystick ports and a tape if you have one.  If it's in U2, load something from disk and try anything you normally use on the user port.

If you have a cartridge that can run other cartridges, such as a Kung Fu Flash, you can also run CIAgnostics.  It's our own test cartridge, and it checks both CIAs much more thoroughly.  The [CIAgnostics guide](https://picocia.com/ciagnostics/) tells you where to get it and how to use it.

If it all works, please [let us know](../CONTRIBUTING.md#if-it-does-work) which C64 you've fitted it in, because we can only test in the machines we have.

### If something isn't right

**If the screen is blank,** turn the C64 off straight away.  Check that the USB connector points to the back, that the board isn't one hole along and that the socket is making contact.  If all of that looks right, flash the firmware again in case it didn't copy properly.  Then try a 6526 that you know works in the same socket.  If the C64 still doesn't start, the problem is probably somewhere else.

**If the C64 starts but something doesn't work,** check the [known issues](../README.md#known-issues).  If it isn't there, please [open an issue](https://github.com/theretroloft/rhd-picocia/issues), and [CONTRIBUTING.md](../CONTRIBUTING.md#if-something-doesnt-work) says what to tell us.
