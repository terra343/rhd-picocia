# CIAgnostics: the source code

This folder holds the source code for CIAgnostics, our test cartridge for the two CIAs in a Commodore 64.  If you only want to use it, [download the finished cartridge](https://picocia.com/#ciagnostics) and read the [user guide](https://picocia.com/ciagnostics/).

This is the source of CIAgnostics V1.1.1A, and the SHA-256 of its cartridge file is below.  The results page shows its build name, `PCT40`.

    764cc8f81a87aa2886ebe19c2f06f6eebb69d4e5b8c4f8247c80d402f8508014

It's a 1 MB cartridge in the EasyFlash format, so you'll need something that can run those, such as a Kung Fu Flash.

## Building it yourself

There are two ways to build it.  Use the container if you want a file that's identical to the release, or your own tools if you're making changes.  Run the commands from the top of the repository.

### In the container

You'll need Docker or Podman.  For Podman, put `CONTAINER=podman` in front of the command.  On Windows, run it from WSL.

```bash
test/cartridge/container/run.sh test/cartridge/container/build.sh
```

The first run takes longer, because it has to download and set up the tools.  The finished file is `test/cartridge/build/cart.crt`, and the build ends with one of these:

- `MATCH`, which means your file is identical to the release
- `DIFF`, which means it isn't, followed by the SHA-256 it was expecting.  You'll see this if you've changed the source.

### With your own tools

You'll need Python 3 and [cc65](https://cc65.github.io/), which has the assembler and the linker.  The release uses version 2.19.

```bash
test/cartridge/build.sh
```

The file goes in the same place, and the build prints its SHA-256.

## How it works

The cartridge has 64 banks of 16K, and it uses the first five:

| Bank | What it holds |
| --- | --- |
| 0 | The start-up, the run, the grading, and most of the tests |
| 1 | The readings that a 6526 gives |
| 2 | The clock, alarm, serial port and port tests, and the ones that count errors over many tries |
| 3 | The screens |
| 4 | The timing tests |

It starts in Ultimax mode, without the KERNAL, so it still runs when a faulty CIA would stop the C64 from starting up.

Each test takes readings from a chip, and most of them are compared with what a real 6526 gave.  What each one should be comes from one of three places:

- **`tables/expected.inc`** is for the 1,708 readings that the main tests take in each socket.  The values were measured on two 6526s in a PAL C64, over five power-ons, and five more with the chips swapped over.  Twenty-two of them aren't graded: six vary from one run to the next, and the other 16 are the registers straight after a reset, which are only shown for information.
- **[`tables/timing`](tables/timing/README.md)** has the timing of CNT, the serial port and the interrupts, measured on older and newer chips.
- **The tests that repeat something many times** count the tries that went wrong, so they expect 0.

A few readings can be right in more than one way.  The clock is timed against the screen, so two of those may be one frame out, and in a few cases a Timer B flag can come either way on a good chip.

### The files

| File | What it does |
| --- | --- |
| `src/rom.s` | Starts the cartridge, runs the tests and grades the readings |
| `src/ui.s` | The screens and the keys |
| `src/pico.s` | Finds out what's in each socket, and changes a PicoCIA's settings |
| `src/win.s` | Switches the cartridge's banks |
| `src/rg.s`, `timers.s`, `icr.s`, `polls.s` | The register, timer and interrupt tests |
| `src/tod.s`, `sp.s`, `po.s`, `xt.s` | The clock, serial port and port tests, and the ones that count errors over many tries |
| `src/tm.s`, `tmrun.s` | The timing tests |
| `src/layout.inc` | The order of the readings |
| `rom.cfg` | Where everything goes in the banks |
| `tools/` | Three small programs that turn the tables and the banks into the cartridge file |

## Changing it

You're welcome to change it, and there are a few things that help to know first:

- **The tests depend on exact timing.**  Many of them count every cycle between two accesses, so adding or removing an instruction inside a timed sequence changes the reading.
- **The build checks the source.**  It stops if something isn't used, or if a comment is too long or names a test, a tool or a date.  `check_sources.py` says what it found and where.
- **The readings have a fixed order.**  If you add or remove one, `src/layout.inc` and `tables/expected.inc` have to change with it.
- **Test it on original chips as well as on PicoCIA.**  A test that fails on a good 6526 is a fault in the test.

If you get stuck, or you'd like your change to become part of CIAgnostics, come and find us on the [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9).

## Licence

CIAgnostics is BSD-3-Clause, and [LICENCE.md](../../LICENCE.md) has the full wording.  That doesn't include the PicoCIA logo on the opening screen, which is in `src/logo.chr` and `src/logo.map`.  If you share a changed version, please take the logo out and give it a name of its own.
