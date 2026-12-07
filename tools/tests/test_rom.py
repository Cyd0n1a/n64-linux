# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""Tests for tools/romlib.py, mkrom.py and inspect-rom.py."""

import contextlib
import importlib.util
import io
import os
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
import romlib  # noqa: E402


def _load(name, file):
    spec = importlib.util.spec_from_file_location(name, os.path.join(TOOLS, file))
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


mkrom = _load("mkrom", "mkrom.py")
inspect_rom = _load("inspect_rom", "inspect-rom.py")

LIBDRAGON = os.path.join(TOP, "third_party", "libdragon")
IPL3 = romlib.libdragon_ipl3_images(LIBDRAGON)


def kernel_elf(segments=((0x80101000, 0x80101000, 0x2000, 0x3000),), entry=0x80101400,
               ei_class=1, ei_data=2, machine=8, etype=2):
    """ELF32 image with PT_LOAD (vaddr, paddr, filesz, memsz) segments."""
    phoff = 52
    data_off = phoff + 32 * len(segments)
    data_off = (data_off + 0xFFF) & ~0xFFF
    ident = b"\x7fELF" + bytes([ei_class, ei_data, 1]) + b"\0" * 9
    e = ">" if ei_data == 2 else "<"
    hdr = ident + struct.pack(e + "HHIIIIIHHHHHH", etype, machine, 1, entry, phoff, 0,
                              0x20000000, 52, 32, len(segments), 40, 0, 0)
    phdrs = b""
    off = data_off
    blobs = b""
    for vaddr, paddr, filesz, memsz in segments:
        phdrs += struct.pack(e + "IIIIIIII", 1, off, vaddr, paddr, filesz, memsz, 7, 0x1000)
        blobs += bytes((i * 7) & 0xFF for i in range(filesz))
        off += filesz
    return (hdr + phdrs).ljust(data_off, b"\0") + blobs


def squashfs(size=20000):
    img = bytearray(size)
    img[:4] = romlib.SQUASHFS_MAGIC
    struct.pack_into("<Q", img, 40, size)
    return bytes(img)


def loader_rom(size=0x8000):
    rom = bytearray(size)
    with open(os.path.join(LIBDRAGON, "boot", "bin", "ipl3_prod.z64"), "rb") as f:
        prod = f.read()
    rom[:len(prod)] = prod
    rom[0x20:0x34] = b"N64 LINUX".ljust(20)
    return bytes(rom)


class DirectoryTests(unittest.TestCase):
    D = romlib.Directory(0x110000, 3_000_000, 0x3F0000, 5_000_001, 0, "quiet loglevel=4")

    def test_round_trip(self):
        block = romlib.pack_directory(self.D)
        self.assertEqual(len(block), romlib.DIR_SIZE)
        self.assertEqual(block[:8], b"N64LNXD1")
        d, problems = romlib.unpack_directory(block)
        self.assertEqual(problems, [])
        self.assertEqual(d, self.D)

    def test_field_offsets(self):
        block = romlib.pack_directory(self.D)
        # Offsets mirrored in loader/n64boot.h.
        self.assertEqual(struct.unpack_from(">I", block, 8)[0], 1)
        self.assertEqual(struct.unpack_from(">IIIII", block, 16),
                         (0x110000, 3_000_000, 0x3F0000, 5_000_001, 0))
        self.assertEqual(block[36:36 + 16], b"quiet loglevel=4")
        self.assertEqual(struct.unpack_from(">I", block, 12)[0], romlib.directory_crc(block))

    def test_crc_detects_any_single_bit_flip(self):
        block = romlib.pack_directory(self.D)
        for pos in list(range(16, 64)) + [500, 1059, 2000, 4095]:
            for bit in (0, 7):
                bad = bytearray(block)
                bad[pos] ^= 1 << bit
                _d, problems = romlib.unpack_directory(bytes(bad))
                self.assertTrue(any("CRC" in p for p in problems), (pos, bit))

    def test_bad_magic_and_version(self):
        block = bytearray(romlib.pack_directory(self.D))
        block[0] = ord("X")
        d, problems = romlib.unpack_directory(bytes(block))
        self.assertIsNone(d)
        self.assertIn("magic", problems[0])
        block = bytearray(romlib.pack_directory(self.D))
        struct.pack_into(">I", block, 8, 2)
        d, problems = romlib.unpack_directory(bytes(block))
        self.assertIsNone(d)
        self.assertIn("version", problems[0])

    def test_unterminated_and_reserved(self):
        block = bytearray(romlib.pack_directory(self.D))
        block[36:36 + 1024] = b"a" * 1024
        struct.pack_into(">I", block, 12, romlib.directory_crc(bytes(block)))
        _d, problems = romlib.unpack_directory(bytes(block))
        self.assertTrue(any("NUL" in p for p in problems))
        block = bytearray(romlib.pack_directory(self.D))
        block[4000] = 1
        struct.pack_into(">I", block, 12, romlib.directory_crc(bytes(block)))
        _d, problems = romlib.unpack_directory(bytes(block))
        self.assertTrue(any("reserved" in p for p in problems))

    def test_truncated(self):
        d, problems = romlib.unpack_directory(b"N64LNXD1")
        self.assertIsNone(d)
        self.assertIn("truncated", problems[0])

    def test_long_cmdline_rejected(self):
        with self.assertRaises(ValueError):
            romlib.pack_directory(romlib.Directory(0x110000, 1, 0x120000, 1, 0, "x" * 1024))

    def test_argv(self):
        self.assertEqual(self.D.rootfs_window(), 5_001_216)  # rounded to 4 KiB
        self.assertEqual(self.D.argv(), ["n64boot", "n64cart.start=0x3f0000",
                                         "n64cart.size=0x4c5000", "quiet", "loglevel=4"])


class LayoutTests(unittest.TestCase):
    def check(self, **kw):
        base = dict(kernel_offset=0x110000, kernel_size=0x300000,
                    rootfs_offset=0x410000, rootfs_size=0x100000, flags=0, cmdline="")
        base.update(kw)
        rom_size = base.pop("rom_size", 0x800000)
        loader_end = base.pop("loader_end", 0x20000)
        return romlib.check_layout(romlib.Directory(**base), rom_size, loader_end)

    def assertProblem(self, problems, text):
        self.assertTrue(any(text in p for p in problems), problems)

    def test_valid(self):
        self.assertEqual(self.check(), [])

    def test_alignment(self):
        self.assertProblem(self.check(kernel_offset=0x118000), "not 64 KiB aligned")
        self.assertProblem(self.check(rootfs_offset=0x418000), "not 64 KiB aligned")

    def test_overlaps(self):
        self.assertProblem(self.check(kernel_offset=0x100000), "overlaps the loader or directory")
        self.assertProblem(self.check(rootfs_offset=0x400000), "overlaps the kernel")
        self.assertProblem(self.check(loader_end=0x100001), "past the directory")

    def test_rom_bounds(self):
        self.assertProblem(self.check(rom_size=0x400000), "past the end of the ROM")
        self.assertProblem(self.check(rom_size=0x600000), "not a power of two")
        self.assertProblem(self.check(rom_size=128 << 20, rootfs_size=1), "not a power of two")
        # Exactly filling the ROM is fine; one byte more is not.
        self.assertEqual(self.check(rootfs_offset=0x7F0000, rootfs_size=0x10000), [])
        self.assertProblem(self.check(rootfs_offset=0x7F0000, rootfs_size=0x10001),
                           "rootfs window")

    def test_sizes_and_flags(self):
        self.assertProblem(self.check(kernel_size=0), "kernel size is zero")
        self.assertProblem(self.check(rootfs_size=0), "rootfs size is zero")
        self.assertProblem(self.check(flags=1), "flags")

    def test_cmdline(self):
        self.assertProblem(self.check(cmdline="n64cart.start=0x0"), "the loader sets it")
        self.assertProblem(self.check(cmdline="quiet n64cart.size=4096"), "the loader sets it")
        self.assertProblem(self.check(cmdline="café"), "printable ASCII")
        self.assertProblem(self.check(cmdline="a\tb"), "printable ASCII")
        self.assertEqual(self.check(cmdline="quiet loglevel=3 init=/sbin/init"), [])


class KernelElfTests(unittest.TestCase):
    def problems(self, **kw):
        _info, p = romlib.parse_kernel_elf(kernel_elf(**kw))
        return p

    def test_valid(self):
        info, p = romlib.parse_kernel_elf(kernel_elf())
        self.assertEqual(p, [])
        self.assertEqual((info.phys_start, info.phys_end), (0x101000, 0x104000))

    def test_container(self):
        self.assertIn("ELF32", self.problems(ei_class=2)[0])
        self.assertIn("big-endian", self.problems(ei_data=1)[0])
        self.assertIn("not MIPS", self.problems(machine=3)[0])
        self.assertTrue(any("ET_EXEC" in x for x in self.problems(etype=3)))
        self.assertIn("not an ELF", romlib.parse_kernel_elf(b"hello")[1][0])

    def test_entry(self):
        self.assertTrue(any("KSEG0" in x for x in self.problems(entry=0x00101400)))
        self.assertTrue(any("outside every" in x for x in self.problems(entry=0x80200000)))

    def test_load_range(self):
        low = ((0x80100000, 0x80100000, 0x100, 0x2000),)
        self.assertTrue(any("outside" in x for x in self.problems(segments=low, entry=0x80100000)))
        high = ((0x807E0000, 0x807E0000, 0x100, 0x20000),)
        self.assertTrue(any("outside" in x for x in self.problems(segments=high, entry=0x807E0000)))
        kseg1 = ((0xA0101000, 0xA0101000, 0x100, 0x100),)
        self.assertTrue(any("KSEG0" in x for x in self.problems(segments=kseg1, entry=0x80101000)))

    def test_segments(self):
        bad = ((0x80101000, 0x80101000, 0x200, 0x100),)
        self.assertTrue(any("exceeds" in x for x in self.problems(segments=bad)))
        overlap = ((0x80101000, 0x80101000, 0x100, 0x2000),
                   (0x80102000, 0x80102000, 0x100, 0x100))
        self.assertTrue(any("overlap" in x for x in self.problems(segments=overlap)))
        two = ((0x80101000, 0x80101000, 0x100, 0x1000),
               (0x80110000, 0x80110000, 0x100, 0x100))
        self.assertEqual(self.problems(segments=two), [])
        truncated = kernel_elf()[:-10]
        self.assertTrue(any("past the end" in x for x in romlib.parse_kernel_elf(truncated)[1]))
        many = tuple((0x80101000 + i * 0x10000, 0x80101000 + i * 0x10000, 2, 2)
                     for i in range(9))
        self.assertTrue(any("more than 8" in x for x in self.problems(segments=many)))
        odd = ((0x80101001, 0x80101001, 0x100, 0x100),)
        self.assertTrue(any("odd/even" in x for x in self.problems(segments=odd,
                                                                   entry=0x80101001)))

    def test_phdrs_beyond_head(self):
        elf = bytearray(kernel_elf())
        struct.pack_into(">I", elf, 28, 4096 - 16)     # e_phoff
        elf[4096 - 16:4096 + 16] = elf[52:84]
        _info, p = romlib.parse_kernel_elf(bytes(elf))
        self.assertTrue(any("first 4096 bytes" in x for x in p), p)

    def test_symbol_lookup(self):
        sys.path.insert(0, HERE)
        from elfgen import make_elf
        elf = make_elf([0, 0], symbols=[("end", 4, 0), ("main", 0, 8)])
        self.assertEqual(romlib.elf32_symbol(elf, "end"), 0x80101004)
        self.assertIsNone(romlib.elf32_symbol(elf, "missing"))
        self.assertIsNone(romlib.elf32_symbol(b"junk", "end"))

    @unittest.skipUnless(os.path.exists(os.path.join(TOP, "out", "kernel", "vmlinux.32")),
                         "no built kernel (make kernel)")
    def test_real_kernel(self):
        with open(os.path.join(TOP, "out", "kernel", "vmlinux.32"), "rb") as f:
            info, p = romlib.parse_kernel_elf(f.read())
        self.assertEqual(p, [])
        self.assertEqual(info.phys_start, romlib.KERNEL_PHYS_MIN)


class RootfsTests(unittest.TestCase):
    def test_magic_and_size(self):
        self.assertEqual(romlib.check_rootfs(squashfs()), [])
        self.assertIn("not a squashfs", romlib.check_rootfs(b"\0" * 100)[0])
        img = bytearray(squashfs(100))
        struct.pack_into("<Q", img, 40, 200)
        self.assertIn("bytes_used", romlib.check_rootfs(bytes(img))[0])

    @unittest.skipUnless(shutil.which("mksquashfs"), "mksquashfs not installed")
    def test_real_squashfs(self):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        os.makedirs(os.path.join(tmp, "root", "etc"))
        with open(os.path.join(tmp, "root", "etc", "hostname"), "w") as f:
            f.write("n64\n")
        img = os.path.join(tmp, "r.squashfs")
        subprocess.run(["mksquashfs", os.path.join(tmp, "root"), img, "-comp", "xz",
                        "-b", "65536", "-noappend", "-quiet"], check=True, capture_output=True)
        with open(img, "rb") as f:
            self.assertEqual(romlib.check_rootfs(f.read()), [])


@unittest.skipUnless("prod" in IPL3, "libdragon submodule not checked out")
class MkromTests(unittest.TestCase):
    def build(self, loader=None, kernel=None, rootfs=None, cmdline=""):
        return mkrom.build(loader or loader_rom(), kernel or kernel_elf(),
                           rootfs or squashfs(), cmdline, IPL3)

    def test_layout(self):
        k = kernel_elf()
        rom, d, problems = self.build(kernel=k, cmdline="  quiet   loglevel=4 ")
        self.assertEqual(problems, [])
        self.assertEqual(d.kernel_offset, 0x110000)
        self.assertEqual(d.rootfs_offset, romlib.align_up(0x110000 + len(k), 0x10000))
        self.assertTrue(romlib.is_power_of_two(len(rom)))
        self.assertEqual(rom[0x110000:0x110000 + len(k)], k)
        self.assertEqual(rom[d.rootfs_offset:d.rootfs_offset + 4], b"hsqs")
        self.assertEqual(d.cmdline, "quiet loglevel=4")
        out = io.StringIO()
        self.assertEqual(inspect_rom.inspect(rom, IPL3, out), [])
        self.assertIn("libdragon prod", out.getvalue())
        self.assertIn("n64cart.start=0x%x" % d.rootfs_offset, out.getvalue())

    def test_rejects(self):
        _rom, _d, p = self.build(loader=b"\0" * 0x8000)
        self.assertTrue(any(".z64" in x for x in p))
        other = bytearray(loader_rom())
        other[0x100] ^= 0xFF                       # not libdragon's IPL3
        _rom, _d, p = self.build(loader=bytes(other))
        self.assertTrue(any("libdragon IPL3" in x for x in p))
        _rom, _d, p = self.build(loader=loader_rom(0x100100))
        self.assertTrue(any("past the directory" in x for x in p))
        _rom, _d, p = self.build(kernel=kernel_elf(ei_class=2))
        self.assertTrue(any(x.startswith("kernel:") for x in p))
        _rom, _d, p = self.build(rootfs=b"\0" * 100)
        self.assertTrue(any(x.startswith("rootfs:") for x in p))
        _rom, _d, p = self.build(cmdline="n64cart.size=1")
        self.assertTrue(any("loader sets" in x for x in p))
        rom, _d, p = self.build(rootfs=squashfs(70 << 20))
        self.assertIsNone(rom)
        self.assertTrue(any("64 MiB" in x for x in p))

    def test_inspect_finds_damage(self):
        rom, d, _p = self.build()
        bad = bytearray(rom)
        bad[romlib.DIR_OFFSET + 20] ^= 1          # kernel_size, CRC now wrong
        self.assertTrue(any("CRC" in x for x in inspect_rom.inspect(bytes(bad), IPL3, io.StringIO())))
        bad = bytearray(rom)
        bad[d.kernel_offset] = 0                    # kernel ELF magic
        self.assertTrue(any(x.startswith("kernel:")
                            for x in inspect_rom.inspect(bytes(bad), IPL3, io.StringIO())))
        bad = bytearray(rom)
        bad[romlib.IPL3_START + 8] ^= 1
        self.assertTrue(any("G2" in x for x in inspect_rom.inspect(bytes(bad), IPL3, io.StringIO())))
        self.assertIn("too small", inspect_rom.inspect(rom[:0x1000], IPL3, io.StringIO())[0])

    def test_cli(self):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        paths = {}
        for name, data in (("l.z64", loader_rom()), ("k.elf", kernel_elf()), ("r.sq", squashfs())):
            paths[name] = os.path.join(tmp, name)
            with open(paths[name], "wb") as f:
                f.write(data)
        out = os.path.join(tmp, "o.z64")
        with contextlib.redirect_stdout(io.StringIO()):
            rc = mkrom.main(["--loader", paths["l.z64"], "--kernel", paths["k.elf"],
                             "--rootfs", paths["r.sq"], "--cmdline", "quiet", "-o", out,
                             "--libdragon", LIBDRAGON])
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(out + ".tmp"))
        with contextlib.redirect_stdout(io.StringIO()) as s:
            self.assertEqual(inspect_rom.main([out, "--libdragon", LIBDRAGON]), 0)
        self.assertIn("result:     valid", s.getvalue())
        # Failure writes nothing.
        with contextlib.redirect_stderr(io.StringIO()):
            rc = mkrom.main(["--loader", paths["k.elf"], "--kernel", paths["k.elf"],
                             "--rootfs", paths["r.sq"], "-o", out + "2",
                             "--libdragon", LIBDRAGON])
        self.assertEqual(rc, 1)
        self.assertFalse(os.path.exists(out + "2"))
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(inspect_rom.main([os.path.join(tmp, "missing")]), 2)


if __name__ == "__main__":
    unittest.main()
