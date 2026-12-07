# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""romlib.py - N64 Linux ROM layout, payload directory and validation.

Shared by tools/mkrom.py and tools/inspect-rom.py (DESIGN.md 5.2, 6.3).
The loader (loader/) applies the same rules at run time; keep the two in
step (constants are mirrored in loader/n64boot.h).

All validators return a list of problem strings; an empty list means valid.
"""

from __future__ import annotations

import os
import struct
import zlib
from dataclasses import dataclass, field

# --- ROM layout (DESIGN.md 5.2) -------------------------------------------

DIR_OFFSET = 0x100000          # payload directory, cartridge offset
DIR_SIZE = 4096
PAYLOAD_ALIGN = 0x10000        # kernel and rootfs offsets
KERNEL_MIN_OFFSET = 0x110000   # first aligned offset after the directory
MAX_ROM_SIZE = 64 * 1024 * 1024
N64CART_BLOCK = 4096           # n64cart.size must be a multiple of this
Z64_MAGIC = 0x80371240         # big-endian (.z64) ROM header word 0
IPL3_START = 0x40              # IPL3 code follows the 64-byte header

# --- Memory map (DESIGN.md 5.3) ---------------------------------------------

RAM_SIZE = 0x800000            # 8 MiB, Expansion Pak required
KERNEL_PHYS_MIN = 0x101000     # arch/mips/n64/Platform load address
LOADER_STACK_RESERVE = 0x10000  # libdragon stack at the top of RDRAM
KERNEL_PHYS_MAX = RAM_SIZE - LOADER_STACK_RESERVE
KSEG0 = 0x80000000
KSEG1 = 0xA0000000
PHYS_MASK = 0x1FFFFFFF

# --- Payload directory (DESIGN.md 6.3) ----------------------------------------

DIR_MAGIC = b"N64LNXD1"
DIR_VERSION = 1
CMDLINE_SIZE = 1024
# magic, version, crc32, kernel_offset, kernel_size, rootfs_offset,
# rootfs_size, flags, cmdline
_DIR_FMT = ">8sIIIIIII%ds" % CMDLINE_SIZE
_DIR_FIXED = struct.calcsize(_DIR_FMT)
CRC_OFFSET = 12
assert _DIR_FIXED <= DIR_SIZE
# Tokens the loader adds itself; the directory command line must not set them.
LOADER_TOKENS = ("n64cart.start=", "n64cart.size=")
SQUASHFS_MAGIC = b"hsqs"       # little-endian 0x73717368


def align_up(value: int, align: int) -> int:
    return (value + align - 1) // align * align


def is_power_of_two(n: int) -> bool:
    return n > 0 and (n & (n - 1)) == 0


@dataclass
class Directory:
    kernel_offset: int
    kernel_size: int
    rootfs_offset: int
    rootfs_size: int
    flags: int = 0
    cmdline: str = ""

    def rootfs_window(self) -> int:
        """n64cart.size: the rootfs rounded up to whole 4 KiB blocks."""
        return align_up(self.rootfs_size, N64CART_BLOCK)

    def loader_tokens(self) -> list:
        """The argv entries the loader adds before the cmdline tokens."""
        return ["n64cart.start=0x%x" % self.rootfs_offset,
                "n64cart.size=0x%x" % self.rootfs_window()]

    def argv(self) -> list:
        return ["n64boot"] + self.loader_tokens() + self.cmdline.split()


def directory_crc(block: bytes) -> int:
    """CRC-32 (IEEE, as zlib) over the whole block with the CRC field zero."""
    b = bytearray(block[:DIR_SIZE])
    b[CRC_OFFSET:CRC_OFFSET + 4] = b"\0\0\0\0"
    return zlib.crc32(bytes(b)) & 0xFFFFFFFF


def pack_directory(d: Directory) -> bytes:
    cmd = d.cmdline.encode("ascii")
    if len(cmd) >= CMDLINE_SIZE:
        raise ValueError("cmdline longer than %d bytes" % (CMDLINE_SIZE - 1))
    fixed = struct.pack(_DIR_FMT, DIR_MAGIC, DIR_VERSION, 0, d.kernel_offset,
                        d.kernel_size, d.rootfs_offset, d.rootfs_size, d.flags,
                        cmd)  # struct pads the cmdline with NULs
    block = bytearray(fixed + b"\0" * (DIR_SIZE - len(fixed)))
    struct.pack_into(">I", block, CRC_OFFSET, directory_crc(bytes(block)))
    return bytes(block)


def unpack_directory(block: bytes):
    """Return (Directory or None, problems)."""
    if len(block) < DIR_SIZE:
        return None, ["directory truncated: %d bytes" % len(block)]
    (magic, version, crc, koff, ksize, roff, rsize, flags,
     cmd) = struct.unpack_from(_DIR_FMT, block)
    if magic != DIR_MAGIC:
        return None, ["bad directory magic %r (expected %r)" % (magic, DIR_MAGIC)]
    problems = []
    if version != DIR_VERSION:
        return None, ["unsupported directory version %d (expected %d)" % (version, DIR_VERSION)]
    want = directory_crc(block)
    if crc != want:
        problems.append("directory CRC mismatch: stored 0x%08x, computed 0x%08x" % (crc, want))
    nul = cmd.find(b"\0")
    if nul < 0:
        problems.append("cmdline is not NUL-terminated")
        nul = len(cmd)
    elif any(cmd[nul:]):
        problems.append("bytes after the cmdline terminator are not zero")
    if any(block[_DIR_FIXED:DIR_SIZE]):
        problems.append("reserved bytes are not zero")
    try:
        text = cmd[:nul].decode("ascii")
    except UnicodeDecodeError:
        problems.append("cmdline is not ASCII")
        text = cmd[:nul].decode("latin-1")
    return Directory(koff, ksize, roff, rsize, flags, text), problems


def check_cmdline(cmdline: str) -> list:
    problems = []
    if len(cmdline.encode("latin-1", "replace")) >= CMDLINE_SIZE:
        problems.append("cmdline longer than %d bytes" % (CMDLINE_SIZE - 1))
    if any(not (0x20 <= ord(c) < 0x7F) for c in cmdline):
        problems.append("cmdline must be printable ASCII")
    for tok in cmdline.split():
        if tok.startswith(LOADER_TOKENS):
            problems.append("cmdline must not set %s (the loader sets it)" % tok.split("=")[0])
    return problems


def check_layout(d: Directory, rom_size: int, loader_end: int | None = None) -> list:
    """Offsets, sizes, alignment and overlap of the ROM regions."""
    p = []
    if not is_power_of_two(rom_size) or rom_size > MAX_ROM_SIZE:
        p.append("ROM size 0x%x is not a power of two up to 64 MiB" % rom_size)
    if loader_end is not None and loader_end > DIR_OFFSET:
        p.append("loader ends at 0x%x, past the directory at 0x%x" % (loader_end, DIR_OFFSET))
    if d.flags:
        p.append("directory flags 0x%x set (reserved, must be 0)" % d.flags)

    for name, off, size in (("kernel", d.kernel_offset, d.kernel_size),
                            ("rootfs", d.rootfs_offset, d.rootfs_size)):
        if off % PAYLOAD_ALIGN:
            p.append("%s offset 0x%x is not 64 KiB aligned" % (name, off))
        if size == 0:
            p.append("%s size is zero" % name)
    if d.kernel_offset < KERNEL_MIN_OFFSET:
        p.append("kernel offset 0x%x overlaps the loader or directory (minimum 0x%x)"
                 % (d.kernel_offset, KERNEL_MIN_OFFSET))
    kernel_end = d.kernel_offset + d.kernel_size
    if d.rootfs_offset < kernel_end:
        p.append("rootfs at 0x%x overlaps the kernel (ends 0x%x)" % (d.rootfs_offset, kernel_end))
    if kernel_end > rom_size:
        p.append("kernel ends at 0x%x, past the end of the ROM (0x%x)" % (kernel_end, rom_size))
    window_end = d.rootfs_offset + d.rootfs_window()
    if window_end > rom_size:
        p.append("rootfs window ends at 0x%x, past the end of the ROM (0x%x)"
                 % (window_end, rom_size))
    p.extend(check_cmdline(d.cmdline))
    return p


# --- Kernel ELF (DESIGN.md 6.2 step 5) -------------------------------------------

PT_LOAD = 1
EM_MIPS = 8
ET_EXEC = 2
ELF_HEAD_SIZE = 4096           # the loader reads this much to find the phdrs
MAX_SEGMENTS = 8


@dataclass
class Segment:
    offset: int
    vaddr: int
    paddr: int
    filesz: int
    memsz: int

    @property
    def phys(self) -> int:
        return self.paddr & PHYS_MASK


@dataclass
class KernelInfo:
    entry: int
    segments: list = field(default_factory=list)

    @property
    def phys_start(self) -> int:
        return min(s.phys for s in self.segments)

    @property
    def phys_end(self) -> int:
        return max(s.phys + s.memsz for s in self.segments)


def parse_kernel_elf(elf: bytes):
    """Return (KernelInfo or None, problems) for a vmlinux.32-style image."""
    if len(elf) < 52 or elf[:4] != b"\x7fELF":
        return None, ["kernel is not an ELF file"]
    if elf[4] != 1:
        return None, ["kernel ELF is not ELF32 (use vmlinux.32)"]
    if elf[5] != 2:
        return None, ["kernel ELF is not big-endian"]
    (etype, machine, _ver, entry, phoff, _shoff, _flags, _ehsize, phentsize,
     phnum) = struct.unpack_from(">HHIIIIIHHH", elf, 16)
    p = []
    if machine != EM_MIPS:
        return None, ["kernel ELF machine %d is not MIPS" % machine]
    if etype != ET_EXEC:
        p.append("kernel ELF type %d is not ET_EXEC" % etype)
    if not KSEG0 <= entry < KSEG1:
        p.append("entry point 0x%08x is not in KSEG0" % entry)
    if phentsize != 32 or phoff + phnum * 32 > len(elf):
        return None, p + ["kernel ELF program header table is invalid"]
    if phoff + phnum * 32 > ELF_HEAD_SIZE:
        return None, p + ["kernel ELF program headers end past the first %d bytes"
                          % ELF_HEAD_SIZE]

    info = KernelInfo(entry)
    for i in range(phnum):
        (ptype, off, vaddr, paddr, filesz, memsz, _fl, _al) = struct.unpack_from(
            ">IIIIIIII", elf, phoff + i * 32)
        if ptype != PT_LOAD or memsz == 0:
            continue
        seg = Segment(off, vaddr, paddr, filesz, memsz)
        info.segments.append(seg)
        name = "PT_LOAD %d" % len(info.segments)
        if not KSEG0 <= paddr < KSEG1:
            p.append("%s p_paddr 0x%08x is not a KSEG0 address" % (name, paddr))
        if filesz > memsz:
            p.append("%s file size exceeds memory size" % name)
        if off + filesz > len(elf):
            p.append("%s extends past the end of the file" % name)
        if seg.phys < KERNEL_PHYS_MIN or seg.phys + memsz > KERNEL_PHYS_MAX:
            p.append("%s loads to 0x%06x-0x%06x, outside 0x%06x-0x%06x"
                     % (name, seg.phys, seg.phys + memsz, KERNEL_PHYS_MIN, KERNEL_PHYS_MAX))
        if (seg.phys ^ off) & 1:
            # PI DMA needs RAM and cartridge addresses of equal parity; the
            # kernel offset in the ROM is 64 KiB aligned.
            p.append("%s file offset and load address differ in odd/even alignment"
                     % name)
    if not info.segments:
        return None, p + ["kernel ELF has no PT_LOAD segments"]
    if len(info.segments) > MAX_SEGMENTS:
        p.append("kernel ELF has %d PT_LOAD segments, more than %d"
                 % (len(info.segments), MAX_SEGMENTS))

    segs = sorted(info.segments, key=lambda s: s.phys)
    for a, b in zip(segs, segs[1:]):
        if a.phys + a.memsz > b.phys:
            p.append("PT_LOAD segments overlap at 0x%06x" % b.phys)
    if not any(s.vaddr <= entry < s.vaddr + s.memsz for s in info.segments):
        p.append("entry point 0x%08x is outside every PT_LOAD segment" % entry)
    return info, p


def elf32_symbol(elf: bytes, name: str):
    """Value of a symbol in a big-endian ELF32 symbol table, or None."""
    if len(elf) < 52 or elf[:4] != b"\x7fELF" or elf[4] != 1 or elf[5] != 2:
        return None
    shoff, = struct.unpack_from(">I", elf, 32)
    shentsize, shnum = struct.unpack_from(">HH", elf, 46)
    for i in range(shnum):
        (_n, stype, _f, _a, off, size, link, _i, _al, _es) = struct.unpack_from(
            ">IIIIIIIIII", elf, shoff + i * shentsize)
        if stype != 2:          # SHT_SYMTAB
            continue
        stroff = struct.unpack_from(">I", elf, shoff + link * shentsize + 16)[0]
        for j in range(size // 16):
            st_name, st_value = struct.unpack_from(">II", elf, off + j * 16)
            end = elf.find(b"\0", stroff + st_name)
            if elf[stroff + st_name:end].decode("latin-1") == name:
                return st_value
    return None


# --- ROM header and IPL3 -------------------------------------------------------------

def libdragon_ipl3_images(libdragon_dir: str) -> dict:
    """name -> IPL3 code bytes (from IPL3_START) from libdragon's boot/bin."""
    images = {}
    bindir = os.path.join(libdragon_dir, "boot", "bin")
    for name in ("prod", "compat", "dev"):
        path = os.path.join(bindir, "ipl3_%s.z64" % name)
        if os.path.exists(path):
            with open(path, "rb") as f:
                images[name] = f.read()[IPL3_START:]
    return images


def identify_ipl3(rom: bytes, images: dict):
    """Name of the libdragon IPL3 the ROM carries, or None."""
    for name, code in images.items():
        if rom[IPL3_START:IPL3_START + len(code)] == code:
            return name
    return None


def rom_title(rom: bytes) -> str:
    return rom[0x20:0x34].split(b"\0")[0].decode("ascii", "replace").strip()


def check_rootfs(image: bytes) -> list:
    p = []
    if image[:4] != SQUASHFS_MAGIC:
        p.append("rootfs is not a squashfs image (magic %r)" % image[:4])
    elif len(image) >= 48:
        bytes_used = struct.unpack_from("<Q", image, 40)[0]
        if bytes_used > len(image):
            p.append("squashfs bytes_used %d exceeds the image (%d bytes)"
                     % (bytes_used, len(image)))
    return p
