#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Build the root filesystem (DESIGN.md 6.5).
#
# Runs toolchains/build-linux-toolchain.sh first (idempotent: it fetches
# and patches Buildroot, checks the configuration against versions.lock
# and builds the toolchain if needed), then builds the rest of the same
# Buildroot configuration.
#
# Outputs in out/rootfs/: rootfs.squashfs, size-report.txt.
# The unpacked tree stays in out/build/buildroot/target (ISA-checked).

# shellcheck source=toolchains/lib.sh
source "$(dirname "$0")/../toolchains/lib.sh"

BR_SRC="$OUT/buildroot-src"
BR_OUT="$OUT/build/buildroot"
DEST="$OUT/rootfs"
export BR2_DL_DIR="${BR2_DL_DIR:-$OUT/dl/buildroot}"
export BR2_EXTERNAL="$TOP/rootfs"

"$TOP/toolchains/build-linux-toolchain.sh"

log "building root filesystem in $BR_OUT"
make -C "$BR_SRC" O="$BR_OUT" -j"$JOBS"

IMG="$BR_OUT/images/rootfs.squashfs"
[ -f "$IMG" ] || die "Buildroot did not produce $IMG"

# The overlay must have landed (and replaced Buildroot's own inittab).
for f in etc/inittab etc/fstab etc/init.d/rcS; do
    cmp -s "$TOP/rootfs/overlay/$f" "$BR_OUT/target/$f" \
        || die "target/$f does not match rootfs/overlay/$f"
done
[ -x "$BR_OUT/target/etc/init.d/rcS" ] || die "target/etc/init.d/rcS is not executable"

mkdir -p "$DEST"
cp "$IMG" "$DEST/rootfs.squashfs"

{
    echo "# Root filesystem report"
    echo "buildroot:   $BUILDROOT_VERSION ($BUILDROOT_GIT_COMMIT)"
    echo "image:       $(stat -c %s "$DEST/rootfs.squashfs") bytes"
    echo "image sha256: $(sha256sum "$DEST/rootfs.squashfs" | cut -d' ' -f1)"
    echo
    echo "## Superblock"
    "$BR_OUT/host/bin/unsquashfs" -s "$DEST/rootfs.squashfs"
    echo
    echo "## Largest files in target/"
    (cd "$BR_OUT/target" && find . -type f -printf '%s %p\n' | sort -rn | head -n 15)
} > "$DEST/size-report.txt"

python3 "$TOP/tools/check-isa.py" -q "$BR_OUT/target"
log "rootfs built: $DEST/rootfs.squashfs ($(stat -c %s "$DEST/rootfs.squashfs") bytes)"
