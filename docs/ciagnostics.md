# CIAgnostics

CIAgnostics is our own test cartridge for the Commodore 64.  It tests the two CIAs and nothing else, and it works with original 6526s as well as with PicoCIA.

**[Read the CIAgnostics user guide](https://picocia.com/ciagnostics/)** to find out how to run it, what everything on the screen means and what to do if something's `BAD`.

## Getting it

You can download it from [picocia.com](https://picocia.com/#ciagnostics) or from the [latest release](https://github.com/theretroloft/rhd-picocia/releases/latest).  The file is `CIAgnostics_v1.1.1.crt`, and its SHA-256 is:

    764cc8f81a87aa2886ebe19c2f06f6eebb69d4e5b8c4f8247c80d402f8508014

Its version number matches the firmware's, so use CIAgnostics v1.1.1 to test firmware v1.1.1.  The opening screen says `V1.1.1A`.  If yours says `V1.1.1`, it's an earlier copy, so download it again to get the newest tests.

It's a cartridge file in the EasyFlash format, so you'll need something that can run those.  We use a Kung Fu Flash.

## The source code

The source code is in [`test/cartridge`](../test/cartridge/README.md), with the steps to build it yourself and what to know before you change it.
