#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""check-isa.py - fail if MIPS code uses anything the NEC VR4300 lacks.

The VR4300 implements MIPS III. It does not implement MIPS IV, MIPS V,
any MIPS32/MIPS64 release, MIPS16/microMIPS, or coprocessor 2. This tool
decodes every 32-bit word in the executable sections of each ELF given
(files, or directories searched recursively) and reports:

  error    instructions outside MIPS III, by category (mips4, mips5,
           mips32r1, r2, r6, ase, cop2, reserved). "ase" is an optional
           application-specific extension (DSP, MT, MSA, XPA, TLBINV);
           "reserved" is an encoding no MIPS revision defines that way;
  error    the VR4300 multiplication erratum pattern: a floating-point
           multiply (mul.s/mul.d) immediately followed by another
           multiply (mul.s, mul.d, mult, multu, dmult, dmultu). GCC's
           -mfix4300 prevents it by inserting a NOP after FP multiplies;
  warning  instructions Linux emulates on pre-R2 CPUs (rdhwr of
           registers 0-3 and 29; musl reads the thread pointer this way).
           They work but trap on every use. --strict-emulated makes them
           errors.

It decodes words, not a disassembly, so data placed in executable
sections can be reported. Each finding names the enclosing symbol; known
data can be exempted with --allow FILE, one entry per line:

    symbol              # exempt every finding inside symbol
    symbol r2 mips32r1  # ... but only findings of these categories
    symbol+0x1c         # exempt one word
    0x80101234          # exempt one address
    @entry+0x8 reserved # one word, relative to the ELF entry point; for
                        # data in start-up code of stripped executables
    # comments and blank lines are ignored

Categories: mips4 mips5 mips32r1 r2 r6 ase cop2 reserved erratum emulated.
Prefer category-restricted symbol entries: offsets change between builds,
and an unrestricted entry would also hide unrelated problems.

Exit status: 0 clean (warnings allowed), 1 findings, 2 usage or input
error (unreadable file, no ELF found, non-MIPS ELF).
"""

from __future__ import annotations

import argparse
import bisect
import os
import struct
import sys
from dataclasses import dataclass, field

# ---------------------------------------------------------------------------
# ELF reading (just enough: section headers, symbols)
# ---------------------------------------------------------------------------

EM_MIPS = 8
SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHF_EXECINSTR = 0x4
STT_OBJECT = 1
STT_FUNC = 2
STT_SECTION = 3
EF_MIPS_ARCH = 0xF0000000
EF_MIPS_ARCH_ASE_M16 = 0x04000000
EF_MIPS_MICROMIPS = 0x02000000
ARCH_NAMES = {
    0x0: "MIPS I", 0x1: "MIPS II", 0x2: "MIPS III", 0x3: "MIPS IV",
    0x4: "MIPS V", 0x5: "MIPS32", 0x6: "MIPS64", 0x7: "MIPS32R2",
    0x8: "MIPS64R2", 0x9: "MIPS32R6", 0xA: "MIPS64R6",
}


class ElfError(Exception):
    pass


@dataclass
class Section:
    index: int
    name: str
    type: int
    flags: int
    addr: int
    offset: int
    size: int


@dataclass
class Symbol:
    value: int
    size: int
    name: str


@dataclass
class Elf:
    path: str
    data: bytes
    is64: bool
    endian: str  # '>' or '<'
    etype: int
    machine: int
    eflags: int
    entry: int = 0
    sections: list = field(default_factory=list)
    # section index -> sorted list of Symbol (st_value as stored)
    symbols: dict = field(default_factory=dict)

    @property
    def is_rel(self) -> bool:
        return self.etype == 1  # ET_REL: symbol values are section offsets


def read_elf(path: str) -> Elf:
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF":
        raise ElfError("not an ELF file")
    ei_class, ei_data = data[4], data[5]
    if ei_class not in (1, 2) or ei_data not in (1, 2):
        raise ElfError("bad ELF identification")
    is64 = ei_class == 2
    e = ">" if ei_data == 2 else "<"
    try:
        if is64:
            (etype, machine, _ver, entry, _phoff, shoff, eflags, _ehsize,
             _phentsize, _phnum, shentsize, shnum, shstrndx) = struct.unpack_from(
                e + "HHIQQQIHHHHHH", data, 16)
        else:
            (etype, machine, _ver, entry, _phoff, shoff, eflags, _ehsize,
             _phentsize, _phnum, shentsize, shnum, shstrndx) = struct.unpack_from(
                e + "HHIIIIIHHHHHH", data, 16)
    except struct.error as exc:
        raise ElfError(f"truncated ELF header: {exc}") from None

    elf = Elf(path, data, is64, e, etype, machine, eflags, entry)
    if shoff == 0 or shnum == 0:
        return elf  # no section headers (stripped to the bone); nothing to scan

    raw = []
    for i in range(shnum):
        off = shoff + i * shentsize
        try:
            if is64:
                name, stype, flags, addr, offset, size, link, _info, _align, entsize = \
                    struct.unpack_from(e + "IIQQQQIIQQ", data, off)
            else:
                name, stype, flags, addr, offset, size, link, _info, _align, entsize = \
                    struct.unpack_from(e + "IIIIIIIIII", data, off)
        except struct.error:
            raise ElfError("truncated section header table") from None
        raw.append((name, stype, flags, addr, offset, size, link, entsize))

    def cstr(base: int, off: int) -> str:
        end = data.find(b"\0", base + off)
        return data[base + off:end if end >= 0 else len(data)].decode("latin-1")

    shstr_off = raw[shstrndx][4] if shstrndx < len(raw) else 0
    for i, (name, stype, flags, addr, offset, size, link, entsize) in enumerate(raw):
        elf.sections.append(Section(i, cstr(shstr_off, name), stype, flags, addr, offset, size))

    for i, (name, stype, flags, addr, offset, size, link, entsize) in enumerate(raw):
        if stype != SHT_SYMTAB or link >= len(raw):
            continue
        str_off = raw[link][4]
        ent = 24 if is64 else 16
        for j in range(1, size // ent):
            so = offset + j * ent
            if is64:
                st_name, st_info, _other, st_shndx, st_value, st_size = struct.unpack_from(
                    e + "IBBHQQ", data, so)
            else:
                st_name, st_value, st_size, st_info, _other, st_shndx = struct.unpack_from(
                    e + "IIIBBH", data, so)
            stt = st_info & 0xF
            if stt in (STT_SECTION, STT_OBJECT) or st_name == 0:
                continue
            nm = cstr(str_off, st_name)
            if not nm or nm.startswith("$"):  # $LC0 and mapping symbols
                continue
            elf.symbols.setdefault(st_shndx, []).append(Symbol(st_value, st_size, nm))
    for syms in elf.symbols.values():
        syms.sort(key=lambda s: (s.value, -s.size))
    return elf


# ---------------------------------------------------------------------------
# Instruction classification
# ---------------------------------------------------------------------------

ERROR_CATEGORIES = ("mips4", "mips5", "mips32r1", "r2", "r6", "ase", "cop2", "reserved")

# SPECIAL (opcode 0) function codes defined in MIPS III.
_SPECIAL_MIPS3 = {
    0x00, 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x09, 0x0C, 0x0D, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
    0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
    0x27, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33,
    0x34, 0x36, 0x38, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F,
}
# REGIMM (opcode 1) rt codes defined in MIPS III.
_REGIMM_MIPS3 = {0x00, 0x01, 0x02, 0x03, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0E,
                 0x10, 0x11, 0x12, 0x13}
# COP0 CO-space function codes on the VR4300.
_COP0_CO_MIPS3 = {0x01: "tlbr", 0x02: "tlbwi", 0x06: "tlbwr", 0x08: "tlbp", 0x18: "eret"}
# COP1 fmt S/D function codes in MIPS III (compares 0x30-0x3F handled apart).
_COP1_SD_MIPS3 = set(range(0x00, 0x10)) | {0x20, 0x21, 0x24, 0x25}
# COP1 S/D operations with one source operand: ft must be zero.
_COP1_UNARY = set(range(0x04, 0x10)) | {0x20, 0x21, 0x24, 0x25}
_COP1_SD_MIPS4 = {0x11: "movf/movt.fmt", 0x12: "movz.fmt", 0x13: "movn.fmt",
                  0x15: "recip.fmt", 0x16: "rsqrt.fmt"}
_SPECIAL2_NAMES = {0x00: "madd", 0x01: "maddu", 0x02: "mul", 0x04: "msub",
                   0x05: "msubu", 0x20: "clz", 0x21: "clo", 0x24: "dclz",
                   0x25: "dclo", 0x3F: "sdbbp"}
_SPECIAL3_NAMES = {0x00: "ext", 0x01: "dextm", 0x02: "dextu", 0x03: "dext",
                   0x04: "ins", 0x05: "dinsm", 0x06: "dinsu", 0x07: "dins",
                   0x20: "bshfl (seb/seh/wsbh)", 0x24: "dbshfl (dsbh/dshd)",
                   0x3B: "rdhwr"}
# SPECIAL3 function codes used by the DSP ASE.
_SPECIAL3_DSP = {0x0A: "lx", 0x0C: "insv", 0x10: "addu.qb family",
                 0x11: "cmpu.eq.qb family", 0x12: "absq_s.ph family",
                 0x13: "shll.qb family", 0x18: "adduh.qb family",
                 0x30: "dpa.w.ph family", 0x31: "append family",
                 0x38: "extr.w/rddsp/wrdsp family"}
# rdhwr registers Linux emulates for pre-R2 CPUs (arch/mips/kernel/traps.c,
# simulate_rdhwr): CPUNUM, SYNCI_STEP, CC, CCRES, ULR.
RDHWR_EMULATED = {0, 1, 2, 3, 29}


def _special_reserved_fields(fn: int, rs: int, rt: int, rd: int, sa: int) -> bool:
    """True if a MIPS III SPECIAL instruction has a must-be-zero field set.
    Called after the R2/R6 reuses of those fields have been ruled out."""
    if fn in (0x00, 0x02, 0x03, 0x38, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F):
        return rs != 0                       # shifts by immediate
    if fn in (0x04, 0x06, 0x07, 0x14, 0x16, 0x17):
        return sa != 0                       # variable shifts
    if fn == 0x08:
        return rt != 0 or rd != 0            # jr
    if fn == 0x09:
        return rt != 0                       # jalr
    if fn == 0x0F:
        return (rs | rt | rd) != 0           # sync
    if fn in (0x10, 0x12):
        return (rs | rt) != 0                # mfhi, mflo
    if fn in (0x11, 0x13):
        return (rt | rd) != 0                # mthi, mtlo
    if 0x18 <= fn <= 0x1F:
        return rd != 0                       # mult/div family
    if 0x20 <= fn <= 0x2F:
        return sa != 0                       # three-register arithmetic
    return False                             # syscall, break, traps: code field


def classify(w: int):
    """Return (category, description) for a word the VR4300 cannot execute
    natively, or None if it is a MIPS III instruction."""
    op = w >> 26
    rs = (w >> 21) & 31
    rt = (w >> 16) & 31
    rd = (w >> 11) & 31
    sa = (w >> 6) & 31
    fn = w & 63

    if op == 0x00:  # SPECIAL
        if fn == 0x01:
            return ("mips4", "movf/movt")
        if fn == 0x0A:
            return ("mips4", "movz")
        if fn == 0x0B:
            return ("mips4", "movn")
        if fn == 0x05:
            return ("r6", "lsa")
        if fn == 0x15:
            return ("r6", "dlsa")
        if fn in (0x35, 0x37):
            return ("r6", "seleqz/selnez")
        if fn not in _SPECIAL_MIPS3:
            return ("reserved", f"SPECIAL function 0x{fn:02x}")
        if fn == 0x02 and rs == 1:
            return ("r2", "rotr")
        if fn == 0x06 and sa == 1:
            return ("r2", "rotrv")
        if fn == 0x3A and rs == 1:
            return ("r2", "drotr")
        if fn == 0x3E and rs == 1:
            return ("r2", "drotr32")
        if fn == 0x16 and sa == 1:
            return ("r2", "drotrv")
        if fn in (0x08, 0x09) and sa != 0:
            return ("r2", "jr.hb/jalr.hb")
        if fn == 0x0F and sa != 0:
            return ("r2", f"sync {sa}")
        if fn in (0x10, 0x11, 0x12, 0x13) and sa != 0:
            return ("r6", "clz/clo/dclz/dclo (R6 encoding)")
        if 0x18 <= fn <= 0x1F and sa != 0:
            return ("r6", "mul/muh/div/mod (R6 encoding)")
        if fn in (0x10, 0x12) and 1 <= rs <= 3 and rt == 0:
            return ("ase", "mfhi/mflo of a DSP accumulator")
        if fn in (0x11, 0x13) and 1 <= rd <= 3 and rt == 0:
            return ("ase", "mthi/mtlo of a DSP accumulator")
        if _special_reserved_fields(fn, rs, rt, rd, sa):
            return ("reserved", f"SPECIAL function 0x{fn:02x} with non-zero reserved field")
        return None

    if op == 0x01:  # REGIMM
        if rt == 0x1F:
            return ("r2", "synci")
        if rt not in _REGIMM_MIPS3:
            return ("reserved", f"REGIMM rt 0x{rt:02x}")
        return None

    if op in (0x06, 0x07, 0x16, 0x17) and rt != 0:
        return ("r6", "compact branch (blez/bgtz/blezl/bgtzl with rt != 0)")

    if op == 0x0F and rs != 0:
        return ("r6", "aui (lui with rs != 0)")

    if op == 0x10:  # COP0
        if rs in (0x00, 0x01, 0x04, 0x05):
            if w & 7:
                return ("mips32r1", "mfc0/mtc0 with select field")
            if w & 0x7F8:
                return ("reserved", "mfc0/mtc0 with non-zero reserved field")
            return None
        if rs >= 0x10:
            if fn in _COP0_CO_MIPS3:
                if w & 0x01FFFFC0:
                    return ("reserved", f"{_COP0_CO_MIPS3[fn]} with non-zero reserved field")
                return None
            if fn == 0x20:
                # Some MIPS III parts (R4600, R5000) have WAIT and binutils
                # accepts it for any MIPS III target, but the VR4300 does not
                # implement it; Linux leaves CPU_R4300 out of its WAIT users
                # (arch/mips/kernel/idle.c).
                return ("reserved", "wait (not implemented on the VR4300)")
            if fn == 0x1F:
                return ("mips32r1", "deret")
            if fn in (0x03, 0x04):
                return ("ase", "tlbinv/tlbinvf")
            return ("reserved", f"COP0 function 0x{fn:02x}")
        if rs in (0x03, 0x07):
            return ("ase", "mfhc0/mthc0 (XPA)")
        if rs in (0x08, 0x0C):
            return ("ase", "mftr/mttr (MT ASE; rs 0x08 is also bc0f/bc0t)")
        if rs == 0x0B:
            return ("r2", "di/ei")
        if rs in (0x0A, 0x0E):
            return ("r2", "rdpgpr/wrpgpr")
        return ("reserved", f"COP0 rs 0x{rs:02x}")

    if op == 0x11:  # COP1
        if rs in (0x00, 0x01, 0x02, 0x04, 0x05, 0x06):
            if w & 0x7FF:
                return ("reserved", "mfc1/mtc1/cfc1/ctc1 with non-zero reserved field")
            return None
        if rs in (0x03, 0x07):
            return ("r2", "mfhc1/mthc1")
        if rs == 0x08:
            if (w >> 18) & 7:
                return ("mips4", "bc1f/bc1t with condition code != 0")
            return None
        if rs in (0x10, 0x11):  # fmt S, D
            if fn >= 0x30:
                if (w >> 8) & 7:
                    return ("mips4", "c.cond.fmt with condition code != 0")
                if sa & 3:
                    return ("reserved", "c.cond.fmt with non-zero reserved field")
                return None
            if fn in _COP1_SD_MIPS3:
                if fn in _COP1_UNARY and rt != 0:
                    return ("reserved", "unary FP operation with non-zero ft field")
                return None
            if fn in _COP1_SD_MIPS4:
                return ("mips4", _COP1_SD_MIPS4[fn])
            return ("reserved", f"COP1 fmt {'SD'[rs - 0x10]} function 0x{fn:02x}")
        if rs in (0x14, 0x15):  # fmt W, L
            if fn in (0x20, 0x21):
                if rt != 0:
                    return ("reserved", "cvt with non-zero ft field")
                return None
            return ("reserved", f"COP1 fmt {'WL'[rs - 0x14]} function 0x{fn:02x}")
        if rs == 0x16:
            return ("mips5", "paired-single (fmt PS)")
        return ("reserved", f"COP1 rs 0x{rs:02x}")

    if op == 0x12:
        return ("cop2", "COP2 (no coprocessor 2 on the VR4300)")
    if op in (0x32, 0x36, 0x3A, 0x3E):
        return ("cop2", "lwc2/ldc2/swc2/sdc2 (no coprocessor 2 on the VR4300)")
    if op == 0x13:
        return ("mips4", "COP1X (indexed FP load/store, madd.fmt)")
    if op == 0x33:
        return ("mips4", "pref")
    if op == 0x1C:
        return ("mips32r1", _SPECIAL2_NAMES.get(fn, f"SPECIAL2 function 0x{fn:02x}"))
    if op == 0x1F:
        if fn == 0x3B:
            if rd in RDHWR_EMULATED:
                return ("emulated", f"rdhwr ${rt}, ${rd}")
            return ("r2", f"rdhwr ${rt}, ${rd} (not emulated by Linux)")
        if fn in _SPECIAL3_DSP:
            return ("ase", f"DSP ASE ({_SPECIAL3_DSP[fn]})")
        if fn in (0x08, 0x09):
            return ("ase", "fork/yield (MT ASE)")
        return ("r2", _SPECIAL3_NAMES.get(fn, f"SPECIAL3 function 0x{fn:02x}"))
    if op == 0x1D:
        return ("reserved", "jalx (MIPS16/microMIPS)")
    if op == 0x1E:
        return ("ase", "MSA/MDMX")
    if op == 0x3B:
        return ("reserved", "opcode 0x3b (R6 PCREL)")
    return None


def is_fp_mul(w: int) -> bool:
    return (w >> 26) == 0x11 and ((w >> 21) & 31) in (0x10, 0x11) and (w & 63) == 0x02


def is_mul(w: int) -> bool:
    if is_fp_mul(w):
        return True
    return (w >> 26) == 0 and (w & 63) in (0x18, 0x19, 0x1C, 0x1D) and ((w >> 6) & 31) == 0


# ---------------------------------------------------------------------------
# Scanning
# ---------------------------------------------------------------------------

@dataclass
class Finding:
    path: str
    section: str
    addr: int
    word: int
    category: str  # one of ERROR_CATEGORIES, "erratum" or "emulated"
    what: str
    symbol: str | None
    symoff: int
    entoff: int | None = None  # addr - e_entry, executables only

    def where(self) -> str:
        if self.symbol is None:
            return f"0x{self.addr:x}"
        return f"0x{self.addr:x} <{self.symbol}+0x{self.symoff:x}>"


def _lookup(syms: list, values: list, v: int):
    i = bisect.bisect_right(values, v) - 1
    while i >= 0:
        s = syms[i]
        if s.value <= v and (s.size == 0 or v < s.value + s.size):
            return s.name, v - s.value
        if s.size == 0:
            break
        i -= 1
    return None, 0


def scan_elf(elf: Elf) -> list:
    findings = []
    for sec in elf.sections:
        if sec.type != SHT_PROGBITS or not (sec.flags & SHF_EXECINSTR) or sec.size < 4:
            continue
        syms = elf.symbols.get(sec.index, [])
        values = [s.value for s in syms]
        blob = elf.data[sec.offset:sec.offset + (sec.size & ~3)]
        words = [x[0] for x in struct.iter_unpack(elf.endian + "I", blob)]
        prev = 0
        for i, w in enumerate(words):
            hit = classify(w)
            if hit is None and i and is_fp_mul(prev) and is_mul(w):
                hit = ("erratum", "multiply immediately after mul.s/mul.d (VR4300 erratum; build with -mfix4300)")
            prev = w
            if hit is None:
                continue
            off = i * 4
            addr = sec.addr + off
            symv = off if elf.is_rel else addr
            name, so = _lookup(syms, values, symv)
            entoff = addr - elf.entry if elf.etype == 2 and elf.entry else None
            findings.append(Finding(elf.path, sec.name, addr, w, hit[0], hit[1], name, so,
                                    entoff))
    return findings


def header_problems(elf: Elf) -> list:
    """ELF header checks; returned as strings, treated as errors."""
    out = []
    if elf.eflags & EF_MIPS_ARCH_ASE_M16:
        out.append("ELF header declares MIPS16 code")
    if elf.eflags & EF_MIPS_MICROMIPS:
        out.append("ELF header declares microMIPS code")
    return out


def header_arch(elf: Elf) -> str:
    return ARCH_NAMES.get((elf.eflags & EF_MIPS_ARCH) >> 28, "unknown")


# ---------------------------------------------------------------------------
# Allow list
# ---------------------------------------------------------------------------

@dataclass
class AllowEntry:
    text: str
    symbol: str | None = None
    offset: int | None = None
    addr: int | None = None
    categories: frozenset | None = None
    used: bool = False

    def matches(self, f: Finding) -> bool:
        if self.categories is not None and f.category not in self.categories:
            return False
        if self.addr is not None:
            return f.addr == self.addr
        if self.symbol == "@entry":
            return f.entoff is not None and f.entoff == self.offset
        if f.symbol != self.symbol:
            return False
        return self.offset is None or f.symoff == self.offset


ALL_CATEGORIES = frozenset(ERROR_CATEGORIES + ("erratum", "emulated"))


def load_allow(path: str) -> list:
    entries = []
    with open(path, encoding="utf-8") as fh:
        for lineno, line in enumerate(fh, 1):
            text = line.split("#", 1)[0].strip()
            if not text:
                continue
            target, *cats = text.split()
            unknown = [c for c in cats if c not in ALL_CATEGORIES]
            if unknown:
                raise SystemExit(f"{path}:{lineno}: unknown category {', '.join(unknown)}")
            catset = frozenset(cats) if cats else None
            if target.lower().startswith("0x"):
                entries.append(AllowEntry(text, addr=int(target, 16), categories=catset))
            elif "+" in target:
                sym, off = target.rsplit("+", 1)
                if sym == "@entry" and not catset:
                    raise SystemExit(f"{path}:{lineno}: '{text}': @entry entries need categories")
                try:
                    entries.append(AllowEntry(text, symbol=sym, offset=int(off, 0),
                                              categories=catset))
                except ValueError:
                    raise SystemExit(f"{path}:{lineno}: bad offset in '{text}'") from None
            elif target.startswith("@"):
                raise SystemExit(f"{path}:{lineno}: '{text}': use @entry+OFFSET")
            else:
                entries.append(AllowEntry(text, symbol=target, categories=catset))
    return entries


# ---------------------------------------------------------------------------
# Driver
# ---------------------------------------------------------------------------

def iter_elf_paths(paths: list):
    """Yield (path, error) for every ELF under the given paths. Explicitly
    named files must be ELF; non-ELF files found in directories are skipped."""
    for p in paths:
        if os.path.isdir(p):
            for root, dirs, files in os.walk(p):
                dirs.sort()
                for name in sorted(files):
                    fp = os.path.join(root, name)
                    if os.path.islink(fp) or not os.path.isfile(fp):
                        continue
                    try:
                        with open(fp, "rb") as fh:
                            if fh.read(4) != b"\x7fELF":
                                continue
                    except OSError as exc:
                        yield fp, str(exc)
                        continue
                    yield fp, None
        elif os.path.isfile(p):
            yield p, None
        else:
            yield p, "no such file or directory"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(
        description="Check MIPS ELF files for instructions the NEC VR4300 cannot execute.")
    ap.add_argument("paths", nargs="+", help="ELF files or directories")
    ap.add_argument("--allow", action="append", default=[], metavar="FILE",
                    help="allow-list file (may be repeated)")
    ap.add_argument("--strict-emulated", action="store_true",
                    help="treat kernel-emulated instructions (rdhwr) as errors")
    ap.add_argument("--max-report", type=int, default=50, metavar="N",
                    help="findings printed per file (default 50; 0 = all)")
    ap.add_argument("-q", "--quiet", action="store_true", help="print only problems and the summary")
    args = ap.parse_args(argv)

    allow = []
    for a in args.allow:
        allow.extend(load_allow(a))

    n_files = n_errors = n_warnings = n_allowed = 0
    input_error = False
    for path, err in iter_elf_paths(args.paths):
        if err:
            print(f"{path}: error: {err}", file=sys.stderr)
            input_error = True
            continue
        try:
            elf = read_elf(path)
        except (OSError, ElfError) as exc:
            print(f"{path}: error: {exc}", file=sys.stderr)
            input_error = True
            continue
        if elf.machine != EM_MIPS:
            print(f"{path}: error: not a MIPS ELF (e_machine {elf.machine})", file=sys.stderr)
            input_error = True
            continue
        n_files += 1

        file_errors = []
        for msg in header_problems(elf):
            file_errors.append(f"{path}: error: {msg}")
        warnings = []
        for f in scan_elf(elf):
            if any(a.matches(f) for a in allow):
                for a in allow:
                    if a.matches(f):
                        a.used = True
                n_allowed += 1
                continue
            line = f"{path}: {f.section} {f.where()}: {f.word:08x} {f.what} [{f.category}]"
            if f.category == "emulated" and not args.strict_emulated:
                warnings.append(f"{line} (warning)")
            else:
                file_errors.append(line)

        n_errors += len(file_errors)
        n_warnings += len(warnings)
        limit = args.max_report or None
        for line in file_errors[:limit]:
            print(line)
        if limit and len(file_errors) > limit:
            print(f"{path}: ... {len(file_errors) - limit} more errors")
        if warnings and not args.quiet:
            for line in warnings[:limit]:
                print(line)
            if limit and len(warnings) > limit:
                print(f"{path}: ... {len(warnings) - limit} more warnings")
        if not args.quiet:
            status = "FAIL" if file_errors else "ok"
            print(f"{path}: {status} (ELF header arch: {header_arch(elf)})")

    for a in allow:
        if not a.used:
            print(f"warning: allow-list entry matched nothing: {a.text}", file=sys.stderr)

    if n_files == 0 and not input_error:
        print("error: no ELF files found", file=sys.stderr)
        return 2
    print(f"check-isa: {n_files} file(s), {n_errors} error(s), {n_warnings} warning(s), "
          f"{n_allowed} allowed")
    if input_error:
        return 2
    return 1 if n_errors else 0


if __name__ == "__main__":
    sys.exit(main())
