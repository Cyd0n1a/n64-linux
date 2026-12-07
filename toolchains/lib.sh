# shellcheck shell=bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Shared helpers for the toolchain build scripts. Source, do not execute.

set -euo pipefail

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-$TOP/out}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)}"
SOURCES_SHA256="$TOP/toolchains/sources.sha256"

# shellcheck source=versions.lock
source "$TOP/versions.lock"

log() { printf '[%s] %s\n' "$(basename "$0")" "$*" >&2; }
die() { printf '[%s] error: %s\n' "$(basename "$0")" "$*" >&2; exit 1; }

need() {
    local t
    for t in "$@"; do
        command -v "$t" >/dev/null 2>&1 || die "required host tool not found: $t"
    done
}

# verify_sha256 FILE
#
# Checks FILE against toolchains/sources.sha256. If the file has no entry
# yet, the hash is recorded (trust on first use) and a warning is printed
# asking for the updated sources.sha256 to be committed. With
# STRICT_HASHES=1 a missing entry is an error instead.
verify_sha256() {
    local file="$1" name expected actual
    name="$(basename "$file")"
    actual="$(sha256sum "$file" | cut -d' ' -f1)"
    expected="$(awk -v n="$name" '$2 == n { print $1 }' "$SOURCES_SHA256" 2>/dev/null || true)"
    if [ -n "$expected" ]; then
        [ "$expected" = "$actual" ] || die "sha256 mismatch for $name: expected $expected, got $actual"
        log "sha256 ok: $name"
    elif [ "${STRICT_HASHES:-0}" = 1 ]; then
        die "no pinned sha256 for $name in toolchains/sources.sha256 (STRICT_HASHES=1)"
    else
        printf '%s  %s\n' "$actual" "$name" >> "$SOURCES_SHA256"
        log "WARNING: recorded new sha256 for $name (trust on first use); commit toolchains/sources.sha256"
    fi
}

# fetch URL DEST_DIR - download once into DEST_DIR, then verify.
fetch() {
    local url="$1" dir="$2" name tmp
    name="$(basename "$url")"
    mkdir -p "$dir"
    if [ ! -f "$dir/$name" ]; then
        log "downloading $url"
        tmp="$dir/.$name.part"
        curl --fail --location --retry 3 --retry-delay 5 --output "$tmp" "$url" \
            || die "download failed: $url"
        mv "$tmp" "$dir/$name"
    fi
    verify_sha256 "$dir/$name"
}

# git_fetch_commit URL TAG COMMIT DEST
#
# Shallow-clones TAG into DEST (or reuses DEST) and verifies that HEAD is
# exactly COMMIT. A mismatch is fatal: a tag moved, or the mirror is wrong.
git_fetch_commit() {
    local url="$1" tag="$2" commit="$3" dest="$4" head
    if [ ! -d "$dest/.git" ]; then
        log "cloning $url ($tag) into $dest"
        git clone --quiet --depth 1 --branch "$tag" "$url" "$dest" \
            || die "git clone failed: $url $tag"
    fi
    head="$(git -C "$dest" rev-parse HEAD)"
    [ "$head" = "$commit" ] || die "$dest is at $head, expected $commit ($tag)"
    log "verified $dest at $commit"
}

# stamp NAME - path of a completion stamp in $OUT/stamps
stamp() { mkdir -p "$OUT/stamps"; printf '%s/stamps/%s' "$OUT" "$1"; }

# verify_config FRAGMENT CONFIG
#
# Kconfig tools silently drop options whose dependencies are not met (or
# that do not exist). Fail unless every "OPT=value" line of FRAGMENT is
# present verbatim in the resolved CONFIG, and every "# OPT is not set"
# line has no "OPT=" in CONFIG.
verify_config() {
    local fragment="$1" config="$2" line opt bad=0
    while IFS= read -r line; do
        case "$line" in
            [A-Z]*=*)
                grep -qxF "$line" "$config" || {
                    log "config: wanted '$line', got '$(grep -E "^(# )?${line%%=*}[= ]" "$config" || echo unset)'"
                    bad=1; }
                ;;
            "# "*" is not set")
                opt="${line#\# }"; opt="${opt%% *}"
                if grep -qE "^${opt}=" "$config"; then
                    log "config: wanted '$opt' unset, got '$(grep -E "^${opt}=" "$config")'"
                    bad=1
                fi
                ;;
        esac
    done < "$fragment"
    [ "$bad" = 0 ] || die "$(basename "$fragment") did not apply cleanly (see above)"
    log "configuration verified against $(basename "$fragment")"
}
