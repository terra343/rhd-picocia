# SPDX-License-Identifier: BSD-3-Clause
# The reference build environment for CIAgnostics: cc65 as Ubuntu 26.04 packages it.  Release bytes come only from here.
# Run it with container/run.sh.
#
# Pinned, so that a later rebuild gets the same tools: the base image by digest, the apt archive by snapshot, and the
# packages by version.  Only cc65 reaches the bytes.  PyPy is for our own tests, and the build doesn't use it.
FROM ubuntu:26.04@sha256:d66b366dac61b575bee2aef07e9c26e8070096fbe84a3d4d3eb0da069b5d76db

ARG APT_SNAPSHOT=20261116T000000Z
# The snapshot server drops connections now and then: retry, or a missing index fails the install.
RUN echo 'Acquire::Retries "8";' > /etc/apt/apt.conf.d/80-retries
# snapshot.ubuntu.com is HTTPS, and the base image has no CA certificates: those come from the live archive first
# (they reach no byte of the build).
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends ca-certificates \
    && apt-get update --snapshot "$APT_SNAPSHOT" \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends --snapshot "$APT_SNAPSHOT" \
        cc65=2.19-2build1 python3 pypy3=7.3.20+dfsg-4 \
    && rm -rf /var/lib/apt/lists/*
