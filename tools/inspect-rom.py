#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""inspect-rom.py - decode and validate an N64 Linux ROM (DESIGN.md 5.2, 6.3).

    inspect-rom.py n64linux.z64 [--libdragon DIR]

Prints the header title, which libdragon IPL3 the ROM carries, the payload
directory, the kernel's load segments and the argv the loader will pass.
Exit status: 0 valid, 1 problems found, 2 unreadable input.
"""

from __future__ import annotations

import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import romlib  # noqa: E402

DEFAULT_LIBDRAGON = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                 "..", "third_party", "libdragon")


def inspect(rom: bytes, ipl3_images: dict, out=sys.stdout) -> list:
    problems = []

    def say(*a):
        print(*a, file=out)

    say("ROM:        %d bytes (0x%x)" % (len(rom), len(rom)))
    if len(rom) < romlib.DIR_OFFSET + romlib.DIR_SIZE:
        return ["ROM too small to hold the payload directory"]
    if struct.unpack_from(">I", rom)[0] != romlib.Z64_MAGIC:
        problems.append("not a big-endian (.z64) N64 ROM")
    say("title:      %r" % romlib.rom_title(rom))
    ipl3 = romlib.identify_ipl3(rom, ipl3_images) if ipl3_images else None
    if not ipl3_images:
        problems.append("no libdragon IPL3 images found to check against")
    elif ipl3 is None:
        problems.append("IPL3 is not a libdragon IPL3 (DESIGN.md G2)")
    say("IPL3:       %s" % ("libdragon " + ipl3 if ipl3 else "not libdragon"))

    d, dp = romlib.unpack_directory(rom[romlib.DIR_OFFSET:romlib.DIR_OFFSET + romlib.DIR_SIZE])
    problems += ["directory: " + x for x in dp]
    if d is None:
        return problems
    say("directory:  0x%06x  version %d, CRC %s" % (
        romlib.DIR_OFFSET, romlib.DIR_VERSION, "bad" if any("CRC" in x for x in dp) else "ok"))
    say("kernel:     0x%06x  %d bytes" % (d.kernel_offset, d.kernel_size))
    say("rootfs:     0x%06x  %d bytes (n64cart window 0x%x)"
        % (d.rootfs_offset, d.rootfs_size, d.rootfs_window()))
    say("cmdline:    %r" % d.cmdline)
    problems += ["layout: " + x for x in romlib.check_layout(d, len(rom))]

    kernel = rom[d.kernel_offset:d.kernel_offset + d.kernel_size]
    info, kp = romlib.parse_kernel_elf(kernel)
    problems += ["kernel: " + x for x in kp]
    if info:
        say("entry:      0x%08x" % info.entry)
        for s in info.segments:
            say("  PT_LOAD   phys 0x%06x-0x%06x  file %d, memory %d bytes"
                % (s.phys, s.phys + s.memsz, s.filesz, s.memsz))
        say("free RAM above kernel: 0x%06x-0x%06x (%d KiB)" % (
            info.phys_end, romlib.RAM_SIZE, (romlib.RAM_SIZE - info.phys_end) >> 10))
    rootfs = rom[d.rootfs_offset:d.rootfs_offset + d.rootfs_size]
    problems += ["rootfs: " + x for x in romlib.check_rootfs(rootfs)]
    say("argv:       %s" % " ".join(d.argv()))
    return problems


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Decode and validate an N64 Linux ROM.")
    ap.add_argument("rom")
    ap.add_argument("--libdragon", default=DEFAULT_LIBDRAGON,
                    help="libdragon tree, for the IPL3 check (default: the submodule)")
    args = ap.parse_args(argv)
    try:
        with open(args.rom, "rb") as f:
            rom = f.read()
    except OSError as exc:
        print("inspect-rom: %s" % exc, file=sys.stderr)
        return 2
    problems = inspect(rom, romlib.libdragon_ipl3_images(args.libdragon))
    for p in problems:
        print("problem: " + p)
    print("result:     %s" % ("valid" if not problems else "%d problem(s)" % len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
