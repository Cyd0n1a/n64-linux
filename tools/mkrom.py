#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""mkrom.py - assemble the N64 Linux ROM (DESIGN.md 5.2).

    mkrom.py --loader n64boot.z64 --kernel vmlinux.32 --rootfs rootfs.squashfs \\
             [--cmdline "TOKENS"] -o n64linux.z64

Layout: the loader ROM (libdragon header + IPL3 + compressed n64boot ELF)
from offset 0, the payload directory at 0x100000, the kernel ELF at
0x110000, the rootfs at the next 64 KiB boundary, then padding to a power
of two. Everything is validated with the rules the loader applies at run
time; any problem is fatal and nothing is written.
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


def build(loader: bytes, kernel: bytes, rootfs: bytes, cmdline: str,
          ipl3_images: dict):
    """Return (rom bytes, Directory, problems). rom is None on problems."""
    problems = []

    if len(loader) < romlib.IPL3_START or struct.unpack_from(">I", loader)[0] != romlib.Z64_MAGIC:
        problems.append("loader is not a big-endian (.z64) N64 ROM")
    elif ipl3_images and romlib.identify_ipl3(loader, ipl3_images) is None:
        problems.append("loader ROM does not carry a libdragon IPL3 (DESIGN.md G2)")
    if not ipl3_images:
        problems.append("no libdragon IPL3 images found to check against")

    _info, kp = romlib.parse_kernel_elf(kernel)
    problems += ["kernel: " + x for x in kp]
    problems += ["rootfs: " + x for x in romlib.check_rootfs(rootfs)]

    kernel_offset = romlib.KERNEL_MIN_OFFSET
    rootfs_offset = romlib.align_up(kernel_offset + len(kernel), romlib.PAYLOAD_ALIGN)
    d = romlib.Directory(kernel_offset, len(kernel), rootfs_offset, len(rootfs),
                         0, " ".join(cmdline.split()))
    end = rootfs_offset + d.rootfs_window()
    rom_size = 1
    while rom_size < end:
        rom_size <<= 1
    problems += romlib.check_layout(d, rom_size, loader_end=len(loader))
    if problems:
        return None, d, problems

    rom = bytearray(rom_size)
    rom[:len(loader)] = loader
    rom[romlib.DIR_OFFSET:romlib.DIR_OFFSET + romlib.DIR_SIZE] = romlib.pack_directory(d)
    rom[kernel_offset:kernel_offset + len(kernel)] = kernel
    rom[rootfs_offset:rootfs_offset + len(rootfs)] = rootfs
    return bytes(rom), d, []


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Assemble the N64 Linux ROM.")
    ap.add_argument("--loader", required=True, help="n64boot.z64 from the loader build")
    ap.add_argument("--kernel", required=True, help="vmlinux.32")
    ap.add_argument("--rootfs", required=True, help="rootfs.squashfs")
    ap.add_argument("--cmdline", default="", help="extra kernel command-line tokens")
    ap.add_argument("--libdragon", default=DEFAULT_LIBDRAGON,
                    help="libdragon tree, for the IPL3 check (default: the submodule)")
    ap.add_argument("-o", "--output", required=True)
    args = ap.parse_args(argv)

    def read(path):
        with open(path, "rb") as f:
            return f.read()

    rom, d, problems = build(read(args.loader), read(args.kernel), read(args.rootfs),
                             args.cmdline, romlib.libdragon_ipl3_images(args.libdragon))
    if problems:
        for p in problems:
            print("mkrom: error: " + p, file=sys.stderr)
        return 1

    tmp = args.output + ".tmp"
    with open(tmp, "wb") as f:
        f.write(rom)
    os.replace(tmp, args.output)

    print("mkrom: %s, %d bytes (%d MiB)" % (args.output, len(rom), len(rom) >> 20))
    print("  loader     0x000000  %8d bytes" % len(read(args.loader)))
    print("  directory  0x%06x  %8d bytes" % (romlib.DIR_OFFSET, romlib.DIR_SIZE))
    print("  kernel     0x%06x  %8d bytes" % (d.kernel_offset, d.kernel_size))
    print("  rootfs     0x%06x  %8d bytes (window 0x%x)" % (d.rootfs_offset, d.rootfs_size,
                                                          d.rootfs_window()))
    print("  argv       %s" % " ".join(d.argv()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
