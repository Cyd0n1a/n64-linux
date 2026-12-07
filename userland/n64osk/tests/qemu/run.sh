#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# End-to-end test of n64osk under QEMU (x86-64).
#
# Boots the project's pinned kernel source, configured for x86-64 with the
# same console stack as the N64 kernel (tests/qemu/x86.config), on a
# 320x240 virtual framebuffer. A fake controller (fakepad) with the name
# and buttons n64joy gives a real one plays tests/qemu/scenario.txt into
# n64osk, which types into an interactive shell on tty1. check.py then
# compares results and saves screenshots.
#
# This tests n64osk's behaviour against a real kernel (font query,
# framebuffer, uinput, VT keyboard, /dev/vcsa), not the N64 drivers.
#
# Needs: qemu-system-x86_64, a static busybox at /bin/busybox, libelf
# headers (the x86 kernel build needs them for objtool), a host C
# compiler with static libc, and the kernel source fetched by `make kernel`
# (out/linux-src). Outputs in out/build/osk-qemu/.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
OSK="$(cd "$HERE/../.." && pwd)"
TOP="$(cd "$OSK/../.." && pwd)"
OUT="${OUT:-$TOP/out}"
SRC="$OUT/linux-src"
K="$OUT/build/kernel-x86"
W="$OUT/build/osk-qemu"
CC="${HOSTCC:-cc}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"

die() { echo "run.sh: $*" >&2; exit 1; }
command -v qemu-system-x86_64 >/dev/null || die "qemu-system-x86_64 not found"
if [ ! -x /bin/busybox ] || ! file -L /bin/busybox | grep -q 'statically linked'; then
    die "need a static busybox at /bin/busybox (Debian/Ubuntu: busybox-static)"
fi
[ -f "$SRC/Makefile" ] || die "no kernel source at $SRC (run make kernel first)"

# --- Kernel ------------------------------------------------------------------
BZ="$K/arch/x86/boot/bzImage"
if [ ! -f "$BZ" ] || [ "$HERE/x86.config" -nt "$BZ" ]; then
    mkdir -p "$K"
    make -C "$SRC" O="$K" ARCH=x86_64 tinyconfig >/dev/null
    "$SRC/scripts/kconfig/merge_config.sh" -m -O "$K" "$K/.config" "$HERE/x86.config" >/dev/null
    make -C "$SRC" O="$K" ARCH=x86_64 olddefconfig >/dev/null
    while IFS= read -r l; do
        case "$l" in CONFIG_*) grep -qxF "$l" "$K/.config" || die "x86.config: $l did not apply";; esac
    done < "$HERE/x86.config"
    make -C "$SRC" O="$K" ARCH=x86_64 -j"$JOBS" bzImage >"$K/build.log" 2>&1 \
        || { tail -20 "$K/build.log"; die "kernel build failed"; }
fi

# --- Programs and initramfs ----------------------------------------------------
rm -rf "$W"
R="$W/root"
mkdir -p "$R/bin" "$R/sbin" "$R/usr/bin" "$R/usr/sbin" "$R/etc/init.d" \
    "$R/proc" "$R/sys" "$R/dev" "$R/tmp" "$R/run" "$R/var" "$R/shots"
CFLAGS="-std=gnu11 -O2 -Wall -Wextra -Werror"
# shellcheck disable=SC2086
$CC $CFLAGS -static -I"$OSK" -o "$R/usr/sbin/n64osk" "$OSK/main.c" "$OSK/osk.c" "$OSK/font8x8.c"
# shellcheck disable=SC2086
$CC $CFLAGS -static -o "$R/bin/fakepad" "$HERE/fakepad.c"
# shellcheck disable=SC2086
$CC $CFLAGS -I"$OSK" -o "$W/plan" "$HERE/plan.c" "$OSK/osk.c"
"$W/plan" < "$HERE/scenario.txt" > "$R/script"
cp /bin/busybox "$R/bin/busybox"
install -m 0755 "$HERE/init" "$R/init"
install -m 0755 "$HERE/test.sh" "$R/test.sh"
# The real start-up files from the rootfs overlay, plus the test runner.
OVL="$TOP/rootfs/overlay"
install -m 0644 "$OVL/etc/fstab" "$R/etc/fstab"
install -m 0755 "$OVL/etc/init.d/rcS" "$R/etc/init.d/rcS"
{ cat "$OVL/etc/inittab"; echo "::once:/test.sh"; } > "$R/etc/inittab"
echo n64 > "$R/etc/hostname"
(cd "$R" && find . | cpio -o -H newc --quiet) > "$W/initramfs.cpio"

# --- Run -------------------------------------------------------------------------
echo "run.sh: booting (serial log: $W/serial.log)"
timeout 300 qemu-system-x86_64 -nodefaults -display none -no-reboot \
    -m 256 -kernel "$BZ" -initrd "$W/initramfs.cpio" \
    -append "console=ttyS0 video=vfb:320x240-16 panic=-1" \
    -serial "file:$W/serial.log" || true

python3 "$HERE/check.py" "$W/serial.log" "$HERE/scenario.txt" "$W"
