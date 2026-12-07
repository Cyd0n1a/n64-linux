#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Build n64boot (DESIGN.md 6.2).
#
#   1. Check the libdragon submodule is at LIBDRAGON_COMMIT.
#   2. Build libdragon (library, headers, n64.mk) and the host tools the
#      ROM build needs, from a copy of the submodule (so it stays clean),
#      and install them into the libdragon toolchain prefix.
#   3. Build the loader in out/build/loader.
#   4. Build-time checks: loader size and heap reserve (check-loader.py),
#      MIPS III only (check-isa.py).
#
# Outputs in out/loader/: n64boot.z64, n64boot.elf.
#
# Environment:
#   N64_INST   libdragon toolchain prefix (default: out/toolchains/libdragon)
#   JOBS       parallel jobs

# shellcheck source=toolchains/lib.sh
source "$(dirname "$0")/../toolchains/lib.sh"

N64_INST="${N64_INST:-$OUT/toolchains/libdragon}"
export N64_INST
LD_TREE="$TOP/third_party/libdragon"
LD_BUILD="$OUT/build/libdragon-src"
LB="$OUT/build/loader"
DEST="$OUT/loader"
# Host tools n64.mk's ROM rule uses.
TOOLS=(n64tool n64sym n64elfcompress ed64romconfig)

need make rsync python3
[ -x "$N64_INST/bin/mips64-elf-gcc" ] \
    || die "no libdragon toolchain at $N64_INST (run make toolchain-libdragon)"

# --- 1. Pinned libdragon -------------------------------------------------------
head="$(git -C "$LD_TREE" rev-parse HEAD)"
[ "$head" = "$LIBDRAGON_COMMIT" ] \
    || die "third_party/libdragon is at $head, versions.lock pins $LIBDRAGON_COMMIT"

# --- 2. libdragon library and tools ---------------------------------------------
# The stamp lives in the prefix, so a different toolchain prefix rebuilds.
ld_stamp="$N64_INST/.n64linux-libdragon-$LIBDRAGON_COMMIT"
if [ ! -f "$ld_stamp" ]; then
    log "building libdragon $LIBDRAGON_COMMIT into $N64_INST"
    mkdir -p "$LD_BUILD"
    rsync -a --delete --exclude .git "$LD_TREE/" "$LD_BUILD/"
    make -C "$LD_BUILD" -j"$JOBS" install
    make -C "$LD_BUILD/tools" -j"$JOBS" "${TOOLS[@]/%/-install}"
    touch "$ld_stamp"
fi

# --- 3. Loader -------------------------------------------------------------------
mkdir -p "$LB" "$DEST"
rsync -a --delete --exclude tests --exclude build --exclude '*.z64' \
    "$TOP/loader/" "$LB/"
make -C "$LB" -j"$JOBS"

# --- 4. Build-time checks ----------------------------------------------------------
python3 "$TOP/tools/check-loader.py" "$LB/build/n64boot.elf" "$LB/n64boot.z64"
python3 "$TOP/tools/check-isa.py" -q --allow "$TOP/loader/isa-allow.txt" "$LB/build/n64boot.elf"

cp "$LB/n64boot.z64" "$DEST/n64boot.z64"
cp "$LB/build/n64boot.elf" "$DEST/n64boot.elf"
log "loader built: $DEST/n64boot.z64 ($(stat -c %s "$DEST/n64boot.z64") bytes)"
