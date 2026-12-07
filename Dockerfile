# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Pinned host environment for the N64 Linux build (DESIGN.md 6.6).
#
# Build with `make docker-image`; it passes BASE from versions.lock
# (DOCKER_BASE_IMAGE, plus DOCKER_BASE_DIGEST once `make docker-pin` has
# recorded it). Run any make target inside with `make docker-<target>`.
#
# The base image digest pins the OS; Debian packages still float within
# trixie. If bit-for-bit reproducible host tools become necessary, point
# apt at snapshot.debian.org for a fixed date.

ARG BASE=debian:trixie-slim
FROM ${BASE}

ARG DEBIAN_FRONTEND=noninteractive

# Host packages needed by:
#   libdragon tools/build-toolchain.sh: build-essential bison flex texinfo
#     zlib1g-dev curl (GMP/MPC/MPFR are built from source by the script)
#   Buildroot: build-essential bc cpio file patch perl rsync unzip wget
#     bzip2 xz-utils diffutils findutils libncurses-dev (menuconfig)
#   this repository: python3 git
#   phase 1 onwards: squashfs-tools
RUN apt-get update && apt-get install -y --no-install-recommends \
        bc bison build-essential bzip2 ca-certificates cpio curl diffutils \
        file findutils flex gawk git libncurses-dev patch perl python3 \
        rsync squashfs-tools texinfo unzip wget xz-utils zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*

# Optional extra CA certificates (for TLS-intercepting proxies): place
# *.crt files in docker/ca/ before building. The directory may be empty.
COPY docker/ca/ /usr/local/share/ca-certificates/extra/
RUN update-ca-certificates

# Build as an unprivileged user matching the host UID/GID, so files in
# the bind-mounted checkout stay owned by the host user. Some Buildroot
# packages refuse to configure as root.
ARG UID=1000
ARG GID=1000
RUN groupadd -g "${GID}" builder 2>/dev/null || true \
    && useradd -m -u "${UID}" -g "${GID}" -s /bin/bash builder
USER builder
WORKDIR /work
