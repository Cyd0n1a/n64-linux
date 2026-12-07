# Working rules for Claude Code

DESIGN.md is the specification. This file is the short version of its
section 15 plus practical notes. If the two disagree, DESIGN.md wins.

## Rules

- Work through the phases in DESIGN.md section 9 in order. Do not start a
  phase until the previous one's acceptance criteria are met or the human
  lead waives them. Do not add features outside the current phase without
  asking.
- Read the relevant kernel and libdragon source before relying on any fact
  in DESIGN.md section 4. If a fact is wrong, correct DESIGN.md in the same
  change.
- libdragon never runs alongside the kernel: it is never linked into the
  kernel or into userland (DESIGN.md section 2).
- Respect the licence gates (DESIGN.md section 10). When unsure, stop and
  ask. Project code is GPL-3.0-or-later and kernel patches GPL-2.0-only;
  new project files get the SPDX and copyright header lines. Do not copy
  from libcart until D5 is made, nor from any GPL-3.0 source into kernel
  patches.
- Kernel changes: small, separately reviewable patches in kernel/patches/,
  upstream-style commit messages, GPL-2.0, `checkpatch.pl --strict` clean.
- Never commit built ROMs, Nintendo boot code, CIC data or anything taken
  from a retail cartridge.
- When a step needs an emulator or hardware, stop and hand over with exact
  instructions: what to run and what output to capture (DESIGN.md 11).
- Documentation and comments: UK English, plain hyphens, no em-dashes.

## Practical notes

- All pins live in `versions.lock`. Scripts read it and fail on any
  disagreement (libdragon's toolchain script, Buildroot package versions,
  resolved Buildroot `.config`, git commits).
- `make test` runs the Python unit tests; `make check` also ISA-checks
  whatever has been built. Run `make test` after touching `tools/`.
- `tools/check-isa.py` is the MIPS III gate. Any new ELF the build
  produces (kernel, loader, rootfs) must be added to `check` in the
  Makefile. Exemptions go in an allow-list file, restricted to the
  categories found and with a comment per entry, never by weakening the
  decoder. `kernel/isa-allow.txt` is generated from a real build (see its
  header); regenerate it after kernel or config changes, do not widen it.
- `kernel/n64.config` and `rootfs/configs/n64_defconfig` are verified
  line by line after Kconfig resolution (`verify_config` in
  `toolchains/lib.sh`); add any prerequisite an option needs explicitly.
- Toolchain source hashes: `toolchains/sources.sha256` (libdragon
  toolchain, trust on first use; commit the file after the first
  successful download) and Buildroot's own `.hash` files (Linux
  toolchain). `STRICT_HASHES=1` makes an unpinned download an error.
- Patches to Buildroot itself go in `rootfs/buildroot-patches/`. Patches
  to Buildroot packages go in `rootfs/patches/<package>/<version>/`
  (`BR2_GLOBAL_PATCH_DIR`).
- ROM rules exist twice, on purpose: `tools/romlib.py` (mkrom, inspect)
  and `loader/bootlogic.c` (the loader at run time). Change both together;
  `tools/tests/test_loader_logic.py` fails if they disagree.
- `userland/` holds project-written target programs, built by local
  Buildroot packages in `rootfs/package/`. `make test` runs their host
  unit tests; `make osk-qemu-test` runs the on-screen keyboard end to end
  under QEMU (needs qemu-system-x86_64, busybox-static and libelf headers).
- `tools/ares/` runs ares headless (Xvfb), types through n64osk with the
  QEMU test's planner and reads dmesg through ares's gdb server. ares is
  not pinned or built by the project; set `ARES` to a binary. Use it
  before handing a boot test to the human lead, and say so.
- The libdragon submodule URL points at upstream until the D1 mirror
  exists. Repoint with `git submodule set-url third_party/libdragon <url>`;
  the pinned commit does not change.
