# SPDX-License-Identifier: MIT
# The reference build environment for this firmware: the toolchain that built the released image's SHA-256
# (README.md), as Ubuntu 26.04 packages it. Its newlib and libstdc++ are what make the exact bytes: Arm's own
# 14.2.Rel1 toolchain, on any host, builds a working image with other bytes. Any host CPU works (x86_64 and arm64
# give the same image). Run it with container/run.sh; BUILDING.md.
#
# Pinned three ways, so a rebuild next year gets the same tools: the base image by digest, the apt archive by
# snapshot (snapshot.ubuntu.com, the day the packages were checked), and each package that reaches the image's
# bytes by version.
FROM ubuntu:26.04@sha256:d66b366dac61b575bee2aef07e9c26e8070096fbe84a3d4d3eb0da069b5d76db

ARG APT_SNAPSHOT=20261116T000000Z
# The snapshot server drops connections now and then: retry, or a missing index fails the install.
RUN echo 'Acquire::Retries "8";' > /etc/apt/apt.conf.d/80-retries
# snapshot.ubuntu.com is HTTPS, and the base image has no CA certificates: those come from the live archive first
# (they reach no byte of the image).
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends ca-certificates \
    && apt-get update --snapshot "$APT_SNAPSHOT" \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends --snapshot "$APT_SNAPSHOT" \
        gcc-arm-none-eabi=15:14.2.rel1-1 \
        libnewlib-arm-none-eabi=4.6.0.20260123-1 \
        libstdc++-arm-none-eabi-newlib=15:14.2.rel1-1+29 \
        cmake=4.2.3-2ubuntu2 ninja-build=1.13.2-1 \
        build-essential git ca-certificates python3 pkg-config libusb-1.0-0-dev \
    && rm -rf /var/lib/apt/lists/*

# pico-sdk 2.2.0 at the manifest's commit, with its submodules (TinyUSB is in the image).
ARG PICO_SDK_COMMIT=a1438dff1d38bd9c65dbd693f0e5db4b9ae91779
RUN git clone --quiet https://github.com/raspberrypi/pico-sdk.git /opt/pico-sdk \
    && git -C /opt/pico-sdk checkout --quiet "$PICO_SDK_COMMIT" \
    && git -C /opt/pico-sdk submodule update --quiet --init --depth 1
ENV PICO_SDK_PATH=/opt/pico-sdk

# picotool 2.2.0, installed, so the SDK neither fetches nor builds one at configure time.
ARG PICOTOOL_COMMIT=a7eb3988f0645239185fadb4e25d8279478c2dbb
RUN git clone --quiet https://github.com/raspberrypi/picotool.git /tmp/picotool \
    && git -C /tmp/picotool checkout --quiet "$PICOTOOL_COMMIT" \
    && cmake -S /tmp/picotool -B /tmp/picotool/build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null \
    && cmake --build /tmp/picotool/build >/dev/null && cmake --install /tmp/picotool/build >/dev/null \
    && rm -rf /tmp/picotool

# The repository is bind-mounted, owned by someone else: let git read it.
RUN git config --system --add safe.directory '*'
