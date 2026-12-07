#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Build the libdragon bare-metal toolchain (mips64-elf) used only by the
# loader (DESIGN.md 6.1, toolchain 1).
#
# The compiler is built by libdragon's own tools/build-toolchain.sh at the
# pinned commit. This wrapper adds what that script lacks:
#   - checks the submodule is at LIBDRAGON_COMMIT;
#   - checks the versions inside the script match versions.lock;
#   - downloads the source tarballs itself and verifies their sha256
#     (libdragon's script verifies nothing), then lets the script find
#     them already present in DOWNLOAD_PATH;
#   - smoke-tests the installed compiler.
#
# Environment:
#   PREFIX       install prefix (default: out/toolchains/libdragon)
#   GNU_MIRROR   GNU mirror base URL (default: https://ftpmirror.gnu.org)
#   NEWLIB_URL   newlib download base (default: https://sourceware.org/pub/newlib)
#   DL_DIR       download cache (default: out/dl/libdragon)
#   JOBS         parallel jobs
#   STRICT_HASHES=1  fail instead of recording an unpinned hash

# shellcheck source=toolchains/lib.sh
source "$(dirname "$0")/lib.sh"

PREFIX="${PREFIX:-$OUT/toolchains/libdragon}"
GNU_MIRROR="${GNU_MIRROR:-https://ftpmirror.gnu.org}"
NEWLIB_URL="${NEWLIB_URL:-https://sourceware.org/pub/newlib}"
DL_DIR="${DL_DIR:-$OUT/dl/libdragon}"
BUILD_DIR="$OUT/build/libdragon-toolchain"
LD_TREE="$TOP/third_party/libdragon"
LD_SCRIPT="$LD_TREE/tools/build-toolchain.sh"

need git curl sha256sum tar make gcc g++ bison flex makeinfo

# --- 1. Submodule at the pinned commit -------------------------------
[ -f "$LD_SCRIPT" ] || die "libdragon submodule missing; run: git submodule update --init"
head="$(git -C "$LD_TREE" rev-parse HEAD)"
[ "$head" = "$LIBDRAGON_COMMIT" ] || die "third_party/libdragon is at $head, versions.lock pins $LIBDRAGON_COMMIT"

# --- 2. Versions in libdragon's script must match versions.lock -------
script_var() {
    # Extract VAR=value from the script (plain assignments only).
    sed -n "s/^$1=\([0-9][0-9A-Za-z.]*\)\$/\1/p" "$LD_SCRIPT" | head -n1
}
check_ver() {
    local var="$1" lock="$2" got
    got="$(script_var "$var")"
    [ -n "$got" ] || die "could not read $var from $LD_SCRIPT"
    [ "$got" = "$lock" ] || die "$var: libdragon script says $got, versions.lock says $lock"
}
check_ver GCC_V      "$LIBDRAGON_GCC_VERSION"
check_ver BINUTILS_V "$LIBDRAGON_BINUTILS_VERSION"
check_ver NEWLIB_V   "$LIBDRAGON_NEWLIB_VERSION"
check_ver GMP_V      "$LIBDRAGON_GMP_VERSION"
check_ver MPC_V      "$LIBDRAGON_MPC_VERSION"
check_ver MPFR_V     "$LIBDRAGON_MPFR_VERSION"
log "libdragon script versions match versions.lock"

# --- 3. Sources, verified ---------------------------------------------
# File names and compression must be exactly what libdragon's script
# tests for in DOWNLOAD_PATH, or it will download again unverified.
fetch "$GNU_MIRROR/binutils/binutils-$LIBDRAGON_BINUTILS_VERSION.tar.gz" "$DL_DIR"
fetch "$GNU_MIRROR/gcc/gcc-$LIBDRAGON_GCC_VERSION/gcc-$LIBDRAGON_GCC_VERSION.tar.gz" "$DL_DIR"
fetch "$NEWLIB_URL/newlib-$LIBDRAGON_NEWLIB_VERSION.tar.gz" "$DL_DIR"
fetch "$GNU_MIRROR/gmp/gmp-$LIBDRAGON_GMP_VERSION.tar.bz2" "$DL_DIR"
fetch "$GNU_MIRROR/mpc/mpc-$LIBDRAGON_MPC_VERSION.tar.gz" "$DL_DIR"
fetch "$GNU_MIRROR/mpfr/mpfr-$LIBDRAGON_MPFR_VERSION.tar.gz" "$DL_DIR"

# --- 4. Build ----------------------------------------------------------
if [ -f "$(stamp libdragon-toolchain)" ] && [ -x "$PREFIX/bin/mips64-elf-gcc" ]; then
    log "already built ($PREFIX); remove $(stamp libdragon-toolchain) to rebuild"
else
    mkdir -p "$BUILD_DIR" "$PREFIX"
    log "building libdragon toolchain into $PREFIX (this takes a while)"
    # ZLIB_V and MAKE_V empty: use host zlib and make (Linux host).
    env N64_INST="$PREFIX" BUILD_PATH="$BUILD_DIR" DOWNLOAD_PATH="$DL_DIR" \
        JOBS="$JOBS" ZLIB_V= MAKE_V= \
        bash "$LD_SCRIPT"
fi

# --- 5. Smoke test -----------------------------------------------------
CC="$PREFIX/bin/mips64-elf-gcc"
[ -x "$CC" ] || die "compiler not installed at $CC"
ver="$("$CC" -dumpversion)"
[ "$ver" = "$LIBDRAGON_GCC_VERSION" ] || die "mips64-elf-gcc reports $ver, expected $LIBDRAGON_GCC_VERSION"

smoke="$OUT/build/smoke-libdragon"
mkdir -p "$smoke"
cat > "$smoke/t.c" <<'EOF'
double f(double a, double b, long long c, long long d) { return a * b + (double)(c * d); }
int main(void) { return (int)f(1.5, 2.0, 3, 4); }
EOF
"$CC" -march=vr4300 -mtune=vr4300 -O2 -c "$smoke/t.c" -o "$smoke/t.o"
python3 "$TOP/tools/check-isa.py" "$smoke/t.o"
touch "$(stamp libdragon-toolchain)"
log "libdragon toolchain OK: $("$CC" --version | head -n1)"
