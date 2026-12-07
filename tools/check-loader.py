#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""check-loader.py - build-time checks for n64boot (DESIGN.md 6.2).

    check-loader.py n64boot.elf n64boot.z64 [--reserve BYTES]

Fails unless
  - the loader image ends (symbol `end`) at least RESERVE bytes below the
    kernel load address 0x80101000, leaving room for libdragon's heap
    (the console alone allocates two 640x240x16-bit framebuffers); and
  - the loader ROM fits below the payload directory at 0x100000.
The run-time checks in n64boot.c (invariants L1, L2) remain authoritative.
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import romlib  # noqa: E402

KERNEL_LOAD = romlib.KSEG0 + romlib.KERNEL_PHYS_MIN
# Console framebuffers (614,400 B) + console text buffer + allocator
# overhead + libdragon's own allocations, rounded up generously.
DEFAULT_RESERVE = 0xA8000


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("elf")
    ap.add_argument("rom")
    ap.add_argument("--reserve", type=lambda s: int(s, 0), default=DEFAULT_RESERVE)
    args = ap.parse_args(argv)

    with open(args.elf, "rb") as f:
        end = romlib.elf32_symbol(f.read(), "end")
    rom_size = os.path.getsize(args.rom)
    problems = []
    if end is None:
        problems.append("%s has no `end` symbol" % args.elf)
    elif end > KERNEL_LOAD - args.reserve:
        problems.append("loader ends at 0x%08x; with a 0x%x heap reserve it must end "
                        "below 0x%08x" % (end, args.reserve, KERNEL_LOAD - args.reserve))
    if rom_size > romlib.DIR_OFFSET:
        problems.append("loader ROM is %d bytes; it must fit below the directory at 0x%x"
                        % (rom_size, romlib.DIR_OFFSET))
    for p in problems:
        print("check-loader: error: " + p, file=sys.stderr)
    if not problems:
        print("check-loader: loader ends at 0x%08x (0x%x below the kernel), ROM %d bytes"
              % (end, KERNEL_LOAD - end, rom_size))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
