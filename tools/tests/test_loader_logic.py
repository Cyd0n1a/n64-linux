# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""Cross-check n64boot's C checks (loader/bootlogic.c) against tools/romlib.py.

Builds loader/tests/romcheck.c for the host, then feeds both the same ROMs,
valid and damaged: both must accept or both must reject, and for accepted
ROMs the load plan and argv must match exactly.
"""

import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
TOP = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
sys.path.insert(0, HERE)
import romlib  # noqa: E402
from test_rom import kernel_elf, squashfs  # noqa: E402

LOADER = os.path.join(TOP, "loader")
CC = shutil.which(os.environ.get("HOSTCC", "cc"))


def python_verdict(rom: bytes):
    """romlib's view, restricted to what the loader can check at run time
    (it cannot see the ROM size)."""
    d, p = romlib.unpack_directory(rom[romlib.DIR_OFFSET:romlib.DIR_OFFSET + romlib.DIR_SIZE])
    if d is None or p:
        return None
    p = [x for x in romlib.check_layout(d, len(rom))
         if "past the end of the ROM" not in x and "power of two" not in x
         and "rootfs window" not in x]
    if p or d.kernel_offset + d.kernel_size > len(rom):
        return None
    info, kp = romlib.parse_kernel_elf(rom[d.kernel_offset:d.kernel_offset + d.kernel_size])
    if info is None or kp:
        return None
    lines = ["entry 0x%08x" % info.entry]
    lines += ["seg 0x%x 0x%x 0x%x 0x%x" % (s.offset, s.phys, s.filesz, s.memsz)
              for s in info.segments]
    lines += ["arg " + a for a in d.argv()]
    return lines


def make_rom(kernel, rootfs, cmdline="", directory=None):
    d = directory or romlib.Directory(
        0x110000, len(kernel),
        romlib.align_up(0x110000 + len(kernel), 0x10000), len(rootfs), 0, cmdline)
    end = max(d.rootfs_offset + romlib.align_up(len(rootfs), 4096), 0x200000)
    size = 1
    while size < end:
        size <<= 1
    rom = bytearray(size)
    rom[romlib.DIR_OFFSET:romlib.DIR_OFFSET + romlib.DIR_SIZE] = romlib.pack_directory(d)
    rom[d.kernel_offset:d.kernel_offset + len(kernel)] = kernel
    rom[d.rootfs_offset:d.rootfs_offset + len(rootfs)] = rootfs
    return bytes(rom)


def reseal(rom):
    """Recompute the directory CRC after editing directory fields."""
    rom = bytearray(rom)
    block = bytes(rom[romlib.DIR_OFFSET:romlib.DIR_OFFSET + romlib.DIR_SIZE])
    struct.pack_into(">I", rom, romlib.DIR_OFFSET + 12, romlib.directory_crc(block))
    return bytes(rom)


@unittest.skipUnless(CC, "no host C compiler")
class LoaderLogicTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.exe = os.path.join(cls.tmp, "romcheck")
        subprocess.run([CC, "-std=gnu11", "-O1", "-Wall", "-Wextra", "-Werror",
                        "-I", LOADER, "-o", cls.exe,
                        os.path.join(LOADER, "tests", "romcheck.c"),
                        os.path.join(LOADER, "bootlogic.c")], check=True)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def c_verdict(self, rom):
        path = os.path.join(self.tmp, "rom.z64")
        with open(path, "wb") as f:
            f.write(rom)
        r = subprocess.run([self.exe, path], capture_output=True, text=True)
        self.assertIn(r.returncode, (0, 1), r.stderr)
        return r.stdout.splitlines() if r.returncode == 0 else None

    def agree(self, rom, expect_valid=None, label=""):
        py, c = python_verdict(rom), self.c_verdict(rom)
        self.assertEqual(py, c, label)
        if expect_valid is not None:
            self.assertEqual(c is not None, expect_valid, label)

    def test_valid(self):
        self.agree(make_rom(kernel_elf(), squashfs()), True)
        self.agree(make_rom(kernel_elf(), squashfs(5000), "  quiet  loglevel=4 init=/sbin/init"),
                   True)
        two = ((0x80101000, 0x80101000, 0x100, 0x1000),
               (0x80200000, 0x80200000, 0x2000, 0x8000))
        self.agree(make_rom(kernel_elf(segments=two), squashfs()), True)

    @unittest.skipUnless(os.path.exists(os.path.join(TOP, "out", "kernel", "vmlinux.32")),
                         "no built kernel (make kernel)")
    def test_real_kernel(self):
        with open(os.path.join(TOP, "out", "kernel", "vmlinux.32"), "rb") as f:
            self.agree(make_rom(f.read(), squashfs(), "quiet"), True)

    def test_directory_damage(self):
        base = make_rom(kernel_elf(), squashfs(), "quiet")
        D = romlib.DIR_OFFSET
        cases = {
            "magic": (D + 0, b"X"), "version": (D + 8, b"\0\0\0\2"),
            "crc": (D + 12, b"\0\0\0\0"), "unsealed field": (D + 20, b"\xff"),
            "reserved": (D + 3000, b"\1"),
        }
        for name, (off, data) in cases.items():
            rom = bytearray(base)
            rom[off:off + len(data)] = data
            self.agree(bytes(rom), False, name)

    def test_directory_fields(self):
        k, r = kernel_elf(), squashfs()
        ro = romlib.align_up(0x110000 + len(k), 0x10000)
        cases = {
            "flags": romlib.Directory(0x110000, len(k), ro, len(r), 1, ""),
            "kernel align": romlib.Directory(0x118000, len(k), ro + 0x10000, len(r), 0, ""),
            "kernel low": romlib.Directory(0x100000, len(k), ro, len(r), 0, ""),
            "rootfs align": romlib.Directory(0x110000, len(k), ro + 8, len(r), 0, ""),
            "overlap": romlib.Directory(0x110000, len(k), 0x110000, len(r), 0, ""),
            "kernel zero": romlib.Directory(0x110000, 0, ro, len(r), 0, ""),
            "rootfs zero": romlib.Directory(0x110000, len(k), ro, 0, 0, ""),
            "n64cart token": romlib.Directory(0x110000, len(k), ro, len(r), 0,
                                              "a n64cart.start=1"),
        }
        for name, d in cases.items():
            self.agree(make_rom(k, r, directory=d), False, name)
        # A token that merely contains the text is fine.
        self.agree(make_rom(k, r, directory=romlib.Directory(
            0x110000, len(k), ro, len(r), 0, "x.n64cart.start=1")), True)

    def test_cmdline_bytes(self):
        base = make_rom(kernel_elf(), squashfs(), "quiet")
        for name, data in (("tab", b"a\tb"), ("high", b"caf\xe9"), ("unterminated", b"x" * 1024)):
            rom = bytearray(base)
            rom[romlib.DIR_OFFSET + 36:romlib.DIR_OFFSET + 36 + 1024] = data.ljust(1024, b"\0")
            self.agree(reseal(rom), False, name)
        rom = bytearray(base)
        rom[romlib.DIR_OFFSET + 36 + 10] = ord("z")     # junk after the terminator
        self.agree(reseal(rom), False, "after terminator")

    def test_kernel_damage(self):
        variants = {
            "elf64": kernel_elf(ei_class=2), "little": kernel_elf(ei_data=1),
            "machine": kernel_elf(machine=3), "type": kernel_elf(etype=3),
            "entry kseg1": kernel_elf(entry=0xA0101000),
            "entry outside": kernel_elf(entry=0x80300000),
            "low": kernel_elf(segments=((0x80100000, 0x80100000, 0x10, 0x10),), entry=0x80100000),
            "high": kernel_elf(segments=((0x807F0000, 0x807F0000, 0x10, 0x10),), entry=0x807F0000),
            "filesz": kernel_elf(segments=((0x80101000, 0x80101000, 0x20, 0x10),)),
            "odd": kernel_elf(segments=((0x80101001, 0x80101001, 0x10, 0x10),), entry=0x80101001),
            "overlap": kernel_elf(segments=((0x80101000, 0x80101000, 0x10, 0x2000),
                                            (0x80102000, 0x80102000, 0x10, 0x10))),
            "nine": kernel_elf(segments=tuple((0x80101000 + i * 0x10000,) * 2 + (2, 2)
                                              for i in range(9))),
            "not elf": b"\0" * 4096,
        }
        for name, k in variants.items():
            self.agree(make_rom(k, squashfs()), False, name)

    def test_random_mutations(self):
        """Random byte changes in the directory and ELF headers: the two
        implementations must always reach the same verdict."""
        rng = random.Random(1234)
        base = make_rom(kernel_elf(segments=((0x80101000, 0x80101000, 0x100, 0x1000),
                                             (0x80200000, 0x80200000, 0x200, 0x800))),
                        squashfs(), "quiet loglevel=4")
        k = 0x110000
        regions = [(romlib.DIR_OFFSET + 16, 40), (k, 52), (k + 52, 64)]
        for i in range(300):
            rom = bytearray(base)
            off, n = rng.choice(regions)
            for _ in range(rng.randint(1, 3)):
                rom[off + rng.randrange(n)] = rng.randrange(256)
            self.agree(reseal(rom), label="mutation %d" % i)


@unittest.skipUnless(CC, "no host C compiler")
class LoaderBorderTests(unittest.TestCase):
    """The loader's overscan border logic (loader/tests/bordertest.c)."""

    def test_bordertest(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = os.path.join(tmp, "bordertest")
            subprocess.run([CC, "-std=gnu11", "-O1", "-Wall", "-Wextra", "-Werror",
                            "-I", LOADER, "-o", exe,
                            os.path.join(LOADER, "tests", "bordertest.c"),
                            os.path.join(LOADER, "bootlogic.c")], check=True)
            r = subprocess.run([exe], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr + r.stdout)
            self.assertIn(" 0 failures", r.stdout)


if __name__ == "__main__":
    unittest.main()
