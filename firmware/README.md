# The firmware

This folder holds the source code for the firmware that runs on the PicoCIA v1.1 board.  If you only want to use PicoCIA, [download the finished file](https://github.com/theretroloft/rhd-picocia/releases/latest) and follow [getting started](../docs/getting-started.md).

Each machine has its own firmware, so please use the correct one.

## Commodore 64

The current release is v1.1.1, and the file is `PicoCIA_FW_v1.1.1_HW_v1.1.uf2`.  The same file is used for both sockets.

If you'd like to check your download, this is its SHA-256:

    842e574f19910134a0f77718ca3bcf1614bf1d7f79c6680655c6bb32c8be0b5f

## Building it yourself

There are two ways to build it, and both work on Linux, macOS and Windows.  Use the container if you want a file that's identical to the release, or your own tools if you're making changes.

Run all of these commands from the top of the repository.

### In the container

The container has the same tools that the release was built with, so all you need is something to run it:

- **Linux:** Docker Engine or Podman.  For Podman, put `CONTAINER=podman` in front of the command.
- **macOS:** Docker Desktop or OrbStack.
- **Windows:** Docker Desktop.  Run the command from Git Bash or WSL, because it won't work in PowerShell or the Command Prompt.

Then run:

```bash
firmware/container/run.sh firmware/container/build.sh
```

The first run can take up to 20 minutes, because it has to download and set up the tools.  If it fails partway through a download, run it again.  After that, a build takes about 15 seconds.

The finished file is `firmware/build/picocia_ls.uf2`, and the build ends with one of these:

- `MATCH`, which means your file is identical to the release
- `DIFF`, which means it isn't, followed by the SHA-256 it was expecting.  You'll see this if you've changed the source.

The build date is part of the file, so the script uses the release's date and then compares the result with the SHA-256 above.  The date is:

```bash
export SOURCE_DATE_EPOCH=1793444400
```

### With your own tools

You'll need CMake 3.13 or later, Ninja, version 2.2.0 of the Raspberry Pi Pico SDK, and the `arm-none-eabi` GCC compiler with a library called newlib.  The release uses GCC 14.2.1, and versions 13 and 15 work too.  Version 12 is too old, and version 16 is too new for now.

#### Linux

On Debian 13, or Ubuntu 24.04 or later:

```bash
sudo apt install cmake ninja-build gcc-arm-none-eabi libnewlib-arm-none-eabi \
    libstdc++-arm-none-eabi-newlib build-essential git python3
```

On Fedora:

```bash
sudo dnf install cmake ninja-build arm-none-eabi-gcc-cs arm-none-eabi-gcc-cs-c++ \
    arm-none-eabi-newlib gcc gcc-c++ git python3
```

On Arch, the packaged compiler is version 16, so install everything else and then get the compiler from Arm:

```bash
sudo pacman -Syu cmake ninja base-devel git python
curl -fL -o arm-gcc.tar.xz "https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-$(uname -m)-arm-none-eabi.tar.xz"
mkdir -p ~/arm-gcc
tar -C ~/arm-gcc --strip-components=1 -xf arm-gcc.tar.xz
export PATH=~/arm-gcc/bin:$PATH
```

The last four lines also work on any other system where the packaged compiler is too old or too new, such as Debian 12.  You'll need to run the `export` line again in each new terminal.

#### macOS

```bash
xcode-select --install
brew install cmake ninja
```

Get the compiler from [Arm's website](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads), because Homebrew's `arm-none-eabi-gcc` doesn't include newlib.  You want version 14.2.Rel1 for `arm-none-eabi`, and its `bin` folder has to be on your `PATH`.

#### Windows

The simplest way is to install WSL 2 with Ubuntu, and then follow the Linux steps inside it.  Keep the repository in your Linux home folder and not under `/mnt/c`, because it's a lot slower there.

If you'd rather use VS Code, the Raspberry Pi Pico extension installs the SDK, the compiler, CMake and Ninja for you.

#### Getting the SDK

This is the same on every system, and you can skip it if the VS Code extension has done it for you.

```bash
git clone -b 2.2.0 https://github.com/raspberrypi/pico-sdk.git ~/pico-sdk
git -C ~/pico-sdk submodule update --init
export PICO_SDK_PATH=~/pico-sdk
```

#### Building it

```bash
cmake -S firmware -B build-fw -G Ninja
cmake --build build-fw --target picocia_ls
```

The finished file is `build-fw/picocia_ls.uf2`.  It goes in a different folder from the container's so that the two don't get mixed up.

This will usually give you a different SHA-256 from the release, even if you haven't changed anything, because the file includes its build date, and the compiler and its libraries vary from one system to another.

## Changing it

The source code is here so that you can change it, and you're welcome to.  It helps to know before you start that the firmware is very sensitive to timing.  Even a small change can move other code to a different place in memory, and that alone can stop a PicoCIA from working correctly, so it's worth testing each change properly and in isolation.

[CONTRIBUTING.md](../CONTRIBUTING.md#testing-a-change-to-the-firmware) explains how we do that.  If you get stuck, or you'd like your change to become part of PicoCIA, come and find us on the [Retro Hardware Discord](https://discord.gg/tsAbuAfqf9).
