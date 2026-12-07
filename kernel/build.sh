#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Build the N64 kernel (DESIGN.md 6.4).
#
#   1. Fetch Linux at LINUX_GIT_COMMIT (versions.lock).
#   2. Apply kernel/patches/ in the order given by kernel/patches/series.
#   3. tinyconfig + kernel/n64.config, then verify every fragment option.
#   4. Build vmlinux and vmlinux.32; write a size report.
#
# Outputs in out/kernel/: vmlinux, vmlinux.32, System.map, config,
# size-report.txt.
#
# Environment:
#   CROSS_COMPILE      default: the Buildroot toolchain from
#                      `make toolchain-linux`
#   LINUX_GIT_MIRROR   alternative clone URL (commit is still verified)
#   JOBS               parallel jobs

# shellcheck source=toolchains/lib.sh
source "$(dirname "$0")/../toolchains/lib.sh"

SRC="$OUT/linux-src"
KO="$OUT/build/kernel"
DEST="$OUT/kernel"
FRAGMENT="$TOP/kernel/n64.config"
PATCHDIR="$TOP/kernel/patches"
CROSS_COMPILE="${CROSS_COMPILE:-$OUT/build/buildroot/host/bin/mips64-buildroot-linux-musl-}"
export CROSS_COMPILE
KMAKE=(make -C "$SRC" O="$KO" ARCH=mips -j"$JOBS")

need git make flex bison bc python3
[ -x "${CROSS_COMPILE}gcc" ] || die "no compiler at ${CROSS_COMPILE}gcc (run make toolchain-linux, or set CROSS_COMPILE)"

# --- 1. Source at the pinned commit ----------------------------------------
git_fetch_commit "${LINUX_GIT_MIRROR:-$LINUX_GIT_URL}" \
    "$LINUX_GIT_TAG" "$LINUX_GIT_COMMIT" "$SRC"

# --- 2. Patch series ---------------------------------------------------------
# The applied set is identified by a hash of the series file and patches;
# if it changes, the tree is reset to the pinned commit and re-patched.
# Patch names from the series file, in order (comments and blanks skipped).
series_list() {
    [ -f "$PATCHDIR/series" ] || return 0
    sed -e 's/#.*//' -e 's/[[:space:]]*$//' -e '/^$/d' "$PATCHDIR/series"
}
series_hash() {
    { cat "$PATCHDIR/series" 2>/dev/null || true
      series_list | while read -r p; do cat "$PATCHDIR/$p"; done
    } | sha256sum | cut -d' ' -f1
}
want="$(series_hash)"
have="$(cat "$(stamp kernel-patched)" 2>/dev/null || true)"
if [ "$want" != "$have" ]; then
    log "resetting kernel tree and applying patch series"
    git -C "$SRC" reset --quiet --hard "$LINUX_GIT_COMMIT"
    git -C "$SRC" clean --quiet -fdx
    series_list | while read -r p; do
        log "applying $p"
        git -C "$SRC" apply --whitespace=error-all "$PATCHDIR/$p" || die "patch failed: $p"
    done
    echo "$want" > "$(stamp kernel-patched)"
fi

# --- 3. Configuration ----------------------------------------------------------
mkdir -p "$KO" "$DEST"
"${KMAKE[@]}" tinyconfig >/dev/null
"$SRC/scripts/kconfig/merge_config.sh" -m -O "$KO" "$KO/.config" "$FRAGMENT" >/dev/null
"${KMAKE[@]}" olddefconfig >/dev/null

# Every option in the fragment must have survived dependency resolution.
verify_config "$FRAGMENT" "$KO/.config"

# --- 4. Build -------------------------------------------------------------------
"${KMAKE[@]}" vmlinux
"${KMAKE[@]}" vmlinux.32
cp "$KO/vmlinux" "$KO/vmlinux.32" "$KO/System.map" "$DEST/"
cp "$KO/.config" "$DEST/config"

{
    echo "# Kernel size report"
    echo "kernel:      Linux $LINUX_VERSION ($LINUX_GIT_COMMIT)"
    echo "patches:     $(series_list | wc -l)"
    echo "config sha256: $(sha256sum "$DEST/config" | cut -d' ' -f1)"
    echo "compiler:    $("${CROSS_COMPILE}gcc" --version | head -n1)"
    echo "binutils:    $("${CROSS_COMPILE}ld" --version | head -n1)"
    echo
    echo "## size vmlinux"
    "${CROSS_COMPILE}size" "$DEST/vmlinux"
    echo
    echo "## Sections (size -A vmlinux)"
    "${CROSS_COMPILE}size" -A "$DEST/vmlinux"
    echo
    echo "## Program headers (readelf -lW vmlinux.32)"
    "${CROSS_COMPILE}readelf" -lW "$DEST/vmlinux.32"
} > "$DEST/size-report.txt"
log "kernel built: $DEST/vmlinux.32"
"${CROSS_COMPILE}size" "$DEST/vmlinux" | tail -n1 >&2
