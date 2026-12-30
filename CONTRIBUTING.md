# Contributing to PicoCIA

PicoCIA is a community project run by a few people in their spare time, and there are plenty of ways to help.  You don't have to write any code, because it's useful just to know that PicoCIA works in your machine.

The [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9) has a channel for PicoCIA, and it's the best place to ask a question or find out what's going on.  People arrive with very different amounts of experience, so please be patient and polite with each other.

## If something doesn't work

Have a look at the [known issues](README.md#known-issues) and the [fitting checks](docs/getting-started.md#if-something-isnt-right) first, in case it's something we already know about.  If it isn't, please [open an issue](https://github.com/theretroloft/rhd-picocia/issues), because a message on Discord is easily lost, and tell us:

- what you were running, what you expected and what happened, with a photo of the screen if you can
- whether it happens every time or only now and then
- which machine PicoCIA is fitted in, with the board number if you know it, and whether it's PAL or NTSC
- which socket it's in, if there's more than one, and what's in the others
- which firmware version is on the board
- anything else that's plugged in, such as cartridges, drives or something on the user port

If you still have the original chip, please put it back and try the same thing again.  If the fault is still there, it probably isn't PicoCIA, and if it goes away, we know where to look.  It also helps if you only change one thing at a time while you're trying to track it down.

We'll do our best with faults in the firmware or the board design, but we can't repair machines or help each person with building and fitting their boards.  The [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9) is a great place to ask for advice, and people there can point you in the right direction.

## If it does work

We'd like to hear about that too, with the same details about your machine.  We can only test in the machines we have, so it helps to know that PicoCIA works with a different board, or with a cartridge or a drive we don't own.

## If you'd like to change something

You're welcome to change any of it, whether that's the firmware, the board or these pages.  If you'd like your change to become part of PicoCIA, please say hello on the Discord or open an issue before you start, and tell us what you'd like to do and why.  Somebody may already be working on it, and we'd rather find that out before you've spent your evenings on it.

The firmware needs the most care, because it's very sensitive to timing.  A change to one part can move the code around it to a different place in memory, and that alone can stop a PicoCIA from working correctly.  You can't see that by reading the change, so it has to be tested in a real machine.

For anything that becomes part of PicoCIA, there are a few things we always go by:

- The original chip decides.  If a datasheet, an emulator and a real 6526 disagree, we go with the real one.
- PicoCIA must never drive a port pin or the interrupt line high, because that could damage the machine it's in.
- Please don't change what a test expects just to get it to pass.  If you think a test is wrong, tell us why.
- We can't use code copied from VICE, or from anything else that's under the GPL, because PicoCIA has a different licence.  Running VICE beside it to compare the two is fine.

Anything you contribute goes out under the same [licence](LICENCE.md) as the rest of the project, and you keep the copyright in your own work.

## Testing a change to the firmware

[Building the firmware](firmware/README.md#building-it-yourself) explains how to make a file you can put on a board.  Put it on with the machine off, and make a note of the file's SHA-256 so that there's no doubt later about what was tested.  It's best to test one change at a time, because if two go in together and something fails, you won't know which one did it.

Then run the tests for your machine, which are listed below, and use it for a while afterwards, with disks, joysticks and a few games.

If something fails, run the same test again with the original chips in the same machine before you go looking for the fault.  Please tell us about the failures as well as the passes, along with the SHA-256 of the file, which machine it was and which sockets PicoCIA was in.

We run more tests of our own before anything is released, and [how we test](docs/testing.md) gives more detail on this approach.

### Commodore 64

Run **CIAgnostics**, our own test cartridge for the C64.  It compares both chips with readings we took from original 6526s, so everyone's results can be compared with ours.  The [CIAgnostics guide](https://picocia.com/ciagnostics/) tells you where to get it, which plugs you'll need and what everything on the screen means.

On the menu, press `M` to run all the tests many times, and then `RETURN` for 20 passes.  They take about 7 minutes, and it stops by itself.  There shouldn't be a `BAD` on any row.

If you've found something that CIAgnostics doesn't check, tell us about that too.  When a fault turns up that it missed, we'd like to add a test for it, so that it's caught the next time.
