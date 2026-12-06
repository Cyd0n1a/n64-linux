#!/usr/bin/env bash
# Build the Linux toolchain (mips64-buildroot-linux-musl, N32 default
# ABI, -march=vr4300) with Buildroot (DESIGN.md 6.1, toolchain 2).
#
# Steps: fetch Buildroot at the pinned commit, apply
# rootfs/buildroot-patches/, check the defconfig agrees with
# versions.lock, `make toolchain`, smoke-test the compiler.
#
# Environment:
#   BUILDROOT_GIT_MIRROR  alternative clone URL (commit is still verified)
#   BR2_DL_DIR            download cache (default: out/dl/buildroot)
#   JOBS                  parallel jobs

# shellcheck source=toolchains/lib.sh
source "$(dirname "$0")/lib.sh"

BR_SRC="$OUT/buildroot-src"
BR_OUT="$OUT/build/br-toolchain"
DEFCONFIG=n64_toolchain_defconfig
export BR2_DL_DIR="${BR2_DL_DIR:-$OUT/dl/buildroot}"
export BR2_EXTERNAL="$TOP/rootfs"
TUPLE=mips64-buildroot-linux-musl

need git make gcc g++ patch perl python3 rsync bc cpio unzip file wget

# --- 1. Buildroot at the pinned commit, patched once --------------------
git_fetch_commit "${BUILDROOT_GIT_MIRROR:-$BUILDROOT_GIT_URL}" \
    "$BUILDROOT_GIT_TAG" "$BUILDROOT_GIT_COMMIT" "$BR_SRC"

patch_stamp="$(stamp buildroot-patched)"
if [ ! -f "$patch_stamp" ]; then
    for p in "$TOP"/rootfs/buildroot-patches/*.patch; do
        [ -e "$p" ] || continue
        log "applying $(basename "$p")"
        git -C "$BR_SRC" apply "$p" || die "patch failed: $p"
    done
    touch "$patch_stamp"
fi

# --- 2. Defconfig must agree with versions.lock --------------------------
check_br() {
    local pkgmk="$1" var="$2" lock="$3" got
    got="$(sed -n "s/^$var = \(.*\)\$/\1/p" "$BR_SRC/$pkgmk" | head -n1)"
    [ "$got" = "$lock" ] || die "$var in $pkgmk is '$got', versions.lock says '$lock'"
}
check_br package/musl/musl.mk MUSL_VERSION "$BR_MUSL_VERSION"
check_br package/busybox/busybox.mk BUSYBOX_VERSION "$BR_BUSYBOX_VERSION"

# --- 3. Configure and build ----------------------------------------------
mkdir -p "$BR_OUT" "$BR2_DL_DIR"
make -C "$BR_SRC" O="$BR_OUT" "$DEFCONFIG" >/dev/null

# Resolved versions from the generated .config.
cfg() { sed -n "s/^$1=\"\(.*\)\"\$/\1/p" "$BR_OUT/.config"; }
[ "$(cfg BR2_GCC_VERSION)" = "$BR_GCC_VERSION" ] \
    || die "Buildroot selects GCC $(cfg BR2_GCC_VERSION), versions.lock says $BR_GCC_VERSION"
[ "$(cfg BR2_BINUTILS_VERSION)" = "$BR_BINUTILS_VERSION" ] \
    || die "Buildroot selects binutils $(cfg BR2_BINUTILS_VERSION), versions.lock says $BR_BINUTILS_VERSION"
[ "$(cfg BR2_DEFAULT_KERNEL_HEADERS)" = "$BR_KERNEL_HEADERS_VERSION" ] \
    || die "Buildroot selects headers $(cfg BR2_DEFAULT_KERNEL_HEADERS), versions.lock says $BR_KERNEL_HEADERS_VERSION"
[ "$(cfg BR2_GCC_TARGET_ARCH)" = vr4300 ] \
    || die "BR2_GCC_TARGET_ARCH is '$(cfg BR2_GCC_TARGET_ARCH)'; is the VR4300 Buildroot patch applied?"
[ "$(cfg BR2_GCC_TARGET_ABI)" = n32 ] \
    || die "BR2_GCC_TARGET_ABI is '$(cfg BR2_GCC_TARGET_ABI)', expected n32"
grep -qx '# BR2_MIPS_SOFT_FLOAT is not set' "$BR_OUT/.config" \
    || die "toolchain is configured for soft float; DESIGN.md 6.1 expects hard float"

log "building Buildroot toolchain in $BR_OUT"
make -C "$BR_SRC" O="$BR_OUT" -j"$JOBS" toolchain

# --- 4. Smoke test ---------------------------------------------------------
CC="$BR_OUT/host/bin/$TUPLE-gcc"
[ -x "$CC" ] || die "compiler not installed at $CC"
ver="$("$CC" -dumpversion)"
[ "$ver" = "$BR_GCC_VERSION" ] || die "$TUPLE-gcc reports $ver, expected $BR_GCC_VERSION"

smoke="$OUT/build/smoke-linux"
mkdir -p "$smoke"
cat > "$smoke/t.c" <<'EOF'
#include <stdio.h>
double f(double a, double b, long long c, long long d) { return a * b + (double)(c * d); }
int main(void) { printf("%d\n", (int)f(1.5, 2.0, 3, 4)); return 0; }
EOF
"$CC" -O2 -static "$smoke/t.c" -o "$smoke/t"
# The ABI must be N32 by default.
file "$smoke/t" | grep -q 'N32' || die "smoke binary is not N32: $(file "$smoke/t")"
# Whole static binary, including musl and libgcc, must be MIPS III.
python3 "$TOP/tools/check-isa.py" "$smoke/t"
touch "$(stamp linux-toolchain)"
log "Linux toolchain OK: $("$CC" --version | head -n1)"
