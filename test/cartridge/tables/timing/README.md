# What the timing tests expect

These are our own measurements of how real 6526s behave, to the cycle.  `tools/mktiming.py` turns them into what the cartridge expects.

They were taken on older 6526s in one PAL C64, and on the two newer ones in another from 1990.  The user-port plug was fitted for all of them.  The interrupts are the only place where the two kinds differ, so those have a file each.

| File | What it holds |
| --- | --- |
| `interrupts-early.txt` | When an interrupt shows in `$0D` and when the 6510 takes it, on the older chips |
| `interrupts-late.txt` | The same on the newer chips |
| `cnt.txt` | CNT and the serial port, by the delay from the start of a byte |
| `clock.txt` | CNT's rate for Timer A latches of 1 to 5 |
| `control.txt` | Timer B counting Timer A, and a byte sent while Timer A is held up for part of it |
| `two-writes.txt` | Two writes to the serial port's data register, one straight after the other |

The numbers in the files are hexadecimal.

## The interrupts

Each row starts with the source and the measurement.  The sources are `TA` for Timer A, `TB` for Timer B, `BA` for Timer B counting Timer A, and `SE` for the serial port.  Then come eight cells for the chip in U1 and eight for U2, with each cell a cycle later than the last.  `--` means there was no interrupt, and `**` means that an NMI came before the read.

The write that starts the source is in cycle 0, and `t` is the cell's cycle:

| Letter | What was measured |
| --- | --- |
| R | `$0D`, read at t |
| D | The second of two reads of `$0D` in successive cycles, at t |
| P | `$0D`, read at t + 4, after a read at t |
| L | When the 6510 took the interrupt, with its instructions a cycle later in each cell |
| X, Y | `$0D` read at t, then when the interrupt was taken, for two places of the instructions |
| M, N | The mask bit set at t, then when the interrupt was taken |
| S | The mask bit set at t, and `$0D` read 4 cycles later |
| C, E | The mask bit cleared at t, then when the interrupt was taken |
| K | The mask bit cleared at t, and `$0D` read 4 cycles later |

## CNT and the serial port

- **`cnt.txt`, and rows A to C of `control.txt`:** the first value read, the delays at which it changes, and the last value.  Row J has one value for each of 13 starts of Timer A.
- **`clock.txt`:** each row starts with the latch, and has a value for each of eight phases.  F is the delay of the first change of the count, S the second and E the last, and V is the final count.  A change before delay 0 isn't seen, so `mktiming.py` works out the first count from V.
- **The other rows of `control.txt`:** in pairs, with a value for each of 12 phases.  Timer A counts CNT for part of the byte in K and L and in O and P, and is stopped in Q and R.  The first of a pair is the first delay at which `$0D` shows the serial flag, and the second is how many times CNT rose.
- **`two-writes.txt`:** how many times CNT rose, the flags that the sender and the receiver saw, and the first and last byte received.

Phase 0 isn't used for a latch of 1 in `clock.txt`, or for rows K and L in `control.txt`, because it depends on what the chip was doing just before.
