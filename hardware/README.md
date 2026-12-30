# The board

This folder holds the design files for the PicoCIA v1.1 board, which has `Rev 1.1` printed on it.  It's 53 mm long and 18 mm wide, and it has the same 40 pins in the same places as the original chip.

![The front of the bare board, with the PicoCIA logo, the pads for the main chip in the middle and the USB-C connector on the right](../docs/images/picocia-board-front.svg)

![The back of the bare board, with the part numbers and the designers' names](../docs/images/picocia-board-back.svg)

The files are in [`pcb/rev-1-1/`](https://github.com/theretroloft/rhd-picocia/tree/main/hardware/pcb/rev-1-1):

| File | What it's for |
| --- | --- |
| `picocia-rev-1-1-Gerber.zip` | Making the board |
| `picocia-rev-1-1-BOM.csv` | The parts list, with LCSC part numbers |
| `picocia-rev-1-1-PickAndPlace.csv` | Where each part goes |
| `picocia-rev-1-1-Schematics.pdf` | The circuit |
| `picocia-rev-1-1-EasyEDAStd-Project.zip` | The project, if you'd like to change it in EasyEDA |

## Ordering boards

The easiest way is through our [PCBWay shared project](https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html).  If you'd rather use another supplier, ask for:

- a 4-layer board, 1.6 mm thick
- a lead-free HASL finish
- assembly, unless you're very comfortable with small parts, because the main chip has 80 connections only 0.4 mm apart.  They'll need the parts list and the placement file
- the A4 version of the main chip, the RP2354B.  Its pins are connected straight to the machine's 5 V signals, and the part number on its own doesn't tell you which version you're getting

The pins that go into the machine's socket aren't on the parts list, because [how you mount it](../docs/getting-started.md#choose-how-to-fit-it) is up to you.

## Changing the design

The firmware is written for this board and expects each signal to be on the same pin of the main chip.  If you move one, the firmware has to change with it.
