# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""Tests for tools/check-isa.py. Run: python3 -m unittest discover -s tools/tests"""

import contextlib
import importlib.util
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from elfgen import make_elf  # noqa: E402

_spec = importlib.util.spec_from_file_location(
    "check_isa", os.path.join(HERE, "..", "check-isa.py"))
check_isa = importlib.util.module_from_spec(_spec)
sys.modules["check_isa"] = check_isa  # dataclasses resolve annotations via sys.modules
_spec.loader.exec_module(check_isa)


def R(op, rs, rt, rd, sa, fn):
    return (op << 26) | (rs << 21) | (rt << 16) | (rd << 11) | (sa << 6) | fn


def I(op, rs, rt, imm=0):
    return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF)


def FP(fmt, ft, fs, fd, fn):
    return R(0x11, fmt, ft, fs, fd, fn)


FMT_S, FMT_D, FMT_W, FMT_L = 0x10, 0x11, 0x14, 0x15

# Representative MIPS III instructions, all of which the VR4300 executes.
MIPS3_OK = {
    "nop": 0,
    "addu": R(0, 3, 4, 2, 0, 0x21),
    "dsll32": R(0, 0, 3, 2, 4, 0x3C),
    "dsrlv": R(0, 4, 3, 2, 0, 0x16),
    "srl": R(0, 0, 3, 2, 5, 0x02),
    "jr ra": R(0, 31, 0, 0, 0, 0x08),
    "jalr": R(0, 25, 0, 31, 0, 0x09),
    "sync": R(0, 0, 0, 0, 0, 0x0F),
    "syscall": 0x0000000C,
    "mfhi": R(0, 0, 0, 2, 0, 0x10),
    "mult": R(0, 4, 5, 0, 0, 0x18),
    "dmultu": R(0, 4, 5, 0, 0, 0x1D),
    "ddivu": R(0, 4, 5, 0, 0, 0x1F),
    "teq": R(0, 4, 5, 0, 0, 0x34),
    "tge": R(0, 4, 5, 0, 0, 0x30),
    "bltzal": I(1, 4, 0x10, 8),
    "bgezl": I(1, 4, 0x03, 8),
    "teqi": I(1, 4, 0x0C, 1),
    "beql": I(0x14, 4, 5, 8),
    "daddiu": I(0x19, 29, 29, -16),
    "ldl": I(0x1A, 4, 2, 0),
    "ldr": I(0x1B, 4, 2, 7),
    "lwu": I(0x27, 4, 2, 0),
    "sdl": I(0x2C, 4, 2, 0),
    "cache": I(0x2F, 4, 0x19, 0),
    "ll": I(0x30, 4, 2, 0),
    "lld": I(0x34, 4, 2, 0),
    "ld": I(0x37, 29, 31, 8),
    "sc": I(0x38, 4, 2, 0),
    "scd": I(0x3C, 4, 2, 0),
    "sd": I(0x3F, 29, 31, 8),
    "lwc1": I(0x31, 4, 0, 0),
    "ldc1": I(0x35, 4, 0, 0),
    "sdc1": I(0x3D, 4, 0, 0),
    "mfc0": R(0x10, 0x00, 2, 12, 0, 0),
    "dmtc0": R(0x10, 0x05, 2, 14, 0, 0),
    "tlbwi": 0x42000002,
    "tlbp": 0x42000008,
    "eret": 0x42000018,
    "mfc1": R(0x11, 0x00, 2, 0, 0, 0),
    "dmtc1": R(0x11, 0x05, 2, 0, 0, 0),
    "cfc1": R(0x11, 0x02, 2, 31, 0, 0),
    "bc1t": R(0x11, 0x08, 0x01, 0, 0, 0) | 8,
    "add.d": FP(FMT_D, 4, 2, 0, 0x00),
    "mul.s": FP(FMT_S, 4, 2, 0, 0x02),
    "sqrt.d": FP(FMT_D, 0, 2, 0, 0x04),
    "trunc.l.d": FP(FMT_D, 0, 2, 0, 0x09),
    "floor.w.s": FP(FMT_S, 0, 2, 0, 0x0F),
    "cvt.d.s": FP(FMT_S, 0, 2, 0, 0x21),
    "cvt.l.d": FP(FMT_D, 0, 2, 0, 0x25),
    "cvt.s.w": FP(FMT_W, 0, 2, 0, 0x20),
    "cvt.d.l": FP(FMT_L, 0, 2, 0, 0x21),
    "c.lt.d": FP(FMT_D, 4, 2, 0, 0x3C),
    "ssnop": R(0, 0, 0, 0, 1, 0x00),  # sll $0,$0,1, used by the kernel
    "ehb": R(0, 0, 0, 0, 3, 0x00),    # sll $0,$0,3, a NOP before R2
    "break 7": (7 << 16) | 0x0D,
    "teq code": R(0, 4, 5, 0, 0, 0x34) | (7 << 6),
}

# Instructions the VR4300 lacks, with the expected category.
NOT_MIPS3 = {
    "movn": (R(0, 3, 4, 2, 0, 0x0B), "mips4"),
    "movz": (R(0, 3, 4, 2, 0, 0x0A), "mips4"),
    "movt": (R(0, 3, 1, 2, 0, 0x01), "mips4"),
    "pref": (I(0x33, 4, 0, 0), "mips4"),
    "lwxc1": (R(0x13, 4, 5, 0, 0, 0x00), "mips4"),
    "madd.d": (R(0x13, 6, 4, 2, 0, 0x21), "mips4"),
    "movz.d": (FP(FMT_D, 3, 2, 0, 0x12), "mips4"),
    "recip.s": (FP(FMT_S, 0, 2, 0, 0x15), "mips4"),
    "c.eq.d cc1": (FP(FMT_D, 4, 2, 1 << 2, 0x32), "mips4"),
    "bc1t cc1": (R(0x11, 0x08, (1 << 2) | 1, 0, 0, 0), "mips4"),
    "add.ps": (FP(0x16, 4, 2, 0, 0x00), "mips5"),
    "madd": (R(0x1C, 3, 4, 0, 0, 0x00), "mips32r1"),
    "mul": (R(0x1C, 3, 4, 2, 0, 0x02), "mips32r1"),
    "clz": (R(0x1C, 3, 2, 2, 0, 0x20), "mips32r1"),
    "dclz": (R(0x1C, 3, 2, 2, 0, 0x24), "mips32r1"),
    "wait": (0x42000020, "reserved"),
    "mfc0 sel": (R(0x10, 0x00, 2, 16, 0, 1), "mips32r1"),
    "ext": (R(0x1F, 3, 2, 4, 0, 0x00), "r2"),
    "ins": (R(0x1F, 3, 2, 4, 0, 0x04), "r2"),
    "seb": (R(0x1F, 0, 3, 2, 0x10, 0x20), "r2"),
    "wsbh": (R(0x1F, 0, 3, 2, 0x02, 0x20), "r2"),
    "rotr": (R(0, 1, 3, 2, 5, 0x02), "r2"),
    "rotrv": (R(0, 4, 3, 2, 1, 0x06), "r2"),
    "drotr32": (R(0, 1, 3, 2, 5, 0x3E), "r2"),
    "jr.hb": (R(0, 31, 0, 0, 0x10, 0x08), "r2"),
    "sync 0x10": (R(0, 0, 0, 0, 0x10, 0x0F), "r2"),
    "synci": (I(1, 4, 0x1F, 0), "r2"),
    "di": (R(0x10, 0x0B, 2, 12, 0, 0), "r2"),
    "mfhc1": (R(0x11, 0x03, 2, 0, 0, 0), "r2"),
    "rdhwr $3,$4": (R(0x1F, 0, 3, 4, 0, 0x3B), "r2"),
    "lsa": (R(0, 3, 4, 2, 1, 0x05), "r6"),
    "clz (r6)": (R(0, 3, 0, 2, 1, 0x10), "r6"),
    "muh (r6)": (R(0, 3, 4, 2, 3, 0x18), "r6"),
    "blezalc": (I(0x06, 0, 4, 8), "r6"),
    "cop2": (R(0x12, 0, 2, 0, 0, 0), "cop2"),
    "lwc2": (I(0x32, 4, 0, 0), "cop2"),
    "sdc2": (I(0x3E, 4, 0, 0), "cop2"),
    "jalx": (0x74000000, "reserved"),
    "special 0x28": (R(0, 0, 0, 0, 0, 0x28), "reserved"),
    "regimm 0x14": (I(1, 4, 0x14, 0), "reserved"),
    "cop1 W 0x00": (FP(FMT_W, 0, 2, 0, 0x00), "reserved"),
    "aui": (I(0x0F, 4, 2, 1), "r6"),
    "blezl rt!=0": (I(0x16, 0, 4, 8), "r6"),
    "addu sa!=0": (R(0, 3, 4, 2, 1, 0x21), "reserved"),
    "sll rs!=0": (R(0, 3, 4, 2, 1, 0x00), "reserved"),
    "jr rd!=0": (R(0, 31, 0, 2, 0, 0x08), "reserved"),
    "mult rd!=0": (R(0, 4, 5, 2, 0, 0x18), "reserved"),
    "sqrt.d ft!=0": (FP(FMT_D, 3, 2, 0, 0x04), "reserved"),
    "mfc1 low bits": (R(0x11, 0x00, 2, 0, 0, 0) | 1, "reserved"),
    "tlbwi junk": (0x42000002 | (1 << 10), "reserved"),
    "bc0f / mftr": (R(0x10, 0x08, 0, 0, 0, 0), "ase"),  # same encoding
    "deret": (0x4200001F, "mips32r1"),
    "mfhi ac1": (R(0, 1, 0, 3, 0, 0x10), "ase"),
    "mtlo ac2": (R(0, 6, 0, 2, 0, 0x13), "ase"),
    "rddsp": (R(0x1F, 0x3F, 0, 3, 0x12, 0x38), "ase"),
    "mfhc0": (R(0x10, 0x03, 2, 2, 0, 0), "ase"),
    "mftr": (R(0x10, 0x08, 2, 2, 0, 0), "ase"),
    "tlbinvf": (0x42000004, "ase"),
    "msa": (0x783E2859, "ase"),
    "fork": (R(0x1F, 4, 5, 6, 0, 0x08), "ase"),
}

MUL_D = FP(FMT_D, 4, 2, 0, 0x02)
MUL_S = FP(FMT_S, 4, 2, 0, 0x02)
MULT = R(0, 4, 5, 0, 0, 0x18)
DMULTU = R(0, 4, 5, 0, 0, 0x1D)
ADD_D = FP(FMT_D, 4, 2, 0, 0x00)
RDHWR_TLS = R(0x1F, 0, 3, 29, 0, 0x3B)


class ClassifyTests(unittest.TestCase):
    def test_mips3_accepted(self):
        for name, w in MIPS3_OK.items():
            with self.subTest(name=name):
                self.assertIsNone(check_isa.classify(w), f"{name} {w:08x}")

    def test_non_mips3_rejected(self):
        for name, (w, cat) in NOT_MIPS3.items():
            with self.subTest(name=name):
                hit = check_isa.classify(w)
                self.assertIsNotNone(hit, f"{name} {w:08x} not flagged")
                self.assertEqual(hit[0], cat, f"{name} {w:08x}: {hit}")

    def test_rdhwr_emulated(self):
        for rd in (0, 1, 2, 3, 29):
            hit = check_isa.classify(R(0x1F, 0, 3, rd, 0, 0x3B))
            self.assertEqual(hit[0], "emulated")

    def test_multiply_predicates(self):
        self.assertTrue(check_isa.is_fp_mul(MUL_D))
        self.assertTrue(check_isa.is_fp_mul(MUL_S))
        self.assertFalse(check_isa.is_fp_mul(ADD_D))
        for w in (MUL_D, MUL_S, MULT, DMULTU):
            self.assertTrue(check_isa.is_mul(w))
        self.assertFalse(check_isa.is_mul(R(0, 4, 5, 0, 0, 0x1A)))  # div


class ScanTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def write(self, name, data):
        p = os.path.join(self.tmp, name)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(data)
        return p

    def run_tool(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = check_isa.main(list(args))
        return rc, out.getvalue(), err.getvalue()

    def scan(self, words, **kw):
        p = self.write("t.elf", make_elf(words, **kw))
        return check_isa.scan_elf(check_isa.read_elf(p))

    def test_clean_file_passes(self):
        p = self.write("ok.elf", make_elf(list(MIPS3_OK.values())))
        rc, out, _ = self.run_tool(p)
        self.assertEqual(rc, 0, out)
        self.assertIn("0 error(s)", out)

    def test_every_elf_flavour(self):
        words = [0, R(0, 3, 4, 2, 0, 0x0B), 0]  # movn at offset 4
        for is64 in (False, True):
            for big in (True, False):
                with self.subTest(is64=is64, big=big):
                    f = self.scan(words, is64=is64, big=big)
                    self.assertEqual(len(f), 1)
                    self.assertEqual(f[0].addr, 0x80101004)
                    self.assertEqual(f[0].category, "mips4")

    def test_symbol_attribution(self):
        words = [0] * 8
        words[5] = R(0x1C, 3, 4, 0, 0, 0)  # madd
        f = self.scan(words, symbols=[("first", 0, 16), ("second", 16, 16)])
        self.assertEqual((f[0].symbol, f[0].symoff), ("second", 4))
        self.assertIn("<second+0x4>", f[0].where())

    def test_symbol_attribution_relocatable(self):
        words = [0, 0, R(0x1F, 3, 2, 4, 0, 0)]  # ext
        f = self.scan(words, etype=1, symbols=[("fn", 0, 12)])
        self.assertEqual((f[0].addr, f[0].symbol, f[0].symoff), (8, "fn", 8))

    def test_erratum_detected(self):
        for second in (MULT, DMULTU, MUL_S, MUL_D):
            with self.subTest(second=hex(second)):
                f = self.scan([MUL_D, second])
                self.assertEqual([x.category for x in f], ["erratum"])
                self.assertEqual(f[0].addr, 0x80101004)

    def test_erratum_not_triggered(self):
        # -mfix4300 output: NOP after the FP multiply.
        self.assertEqual(self.scan([MUL_D, 0, MULT]), [])
        # integer multiply followed by FP multiply, and FP mul then add
        self.assertEqual(self.scan([MULT, MUL_D, 0]), [])
        self.assertEqual(self.scan([MUL_D, ADD_D]), [])

    def test_emulated_is_warning_by_default(self):
        p = self.write("tls.elf", make_elf([RDHWR_TLS]))
        rc, out, _ = self.run_tool(p)
        self.assertEqual(rc, 0, out)
        self.assertIn("1 warning(s)", out)
        rc, out, _ = self.run_tool("--strict-emulated", p)
        self.assertEqual(rc, 1, out)

    def test_non_exec_sections_ignored(self):
        bad = (R(0, 3, 4, 2, 0, 0x0B)).to_bytes(4, "big")
        p = self.write("d.elf", make_elf([0], data_section=bad * 4))
        rc, out, _ = self.run_tool(p)
        self.assertEqual(rc, 0, out)

    def test_findings_fail(self):
        p = self.write("bad.elf", make_elf([0, R(0, 3, 4, 2, 0, 0x0B)],
                                           symbols=[("f", 0, 8)]))
        rc, out, _ = self.run_tool(p)
        self.assertEqual(rc, 1)
        self.assertIn("movn", out)
        self.assertIn("<f+0x4>", out)

    def test_allow_list(self):
        words = [R(0, 3, 4, 2, 0, 0x0B), R(0x1C, 3, 4, 0, 0, 0), I(0x33, 4, 0, 0), 0]
        p = self.write("a.elf", make_elf(words, symbols=[("tbl", 0, 8), ("g", 8, 8)]))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("# data table in .text\ntbl\n0x80101008  # pref in g\nunused_sym\n")
        rc, out, err = self.run_tool("--allow", allow, p)
        self.assertEqual(rc, 0, out)
        self.assertIn("3 allowed", out)
        self.assertIn("matched nothing: unused_sym", err)

    def test_allow_symbol_offset(self):
        words = [R(0x1C, 3, 4, 0, 0, 0), R(0x1C, 3, 4, 0, 0, 0)]
        p = self.write("o.elf", make_elf(words, symbols=[("g", 0, 8)]))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("g+0x4\n")
        rc, out, _ = self.run_tool("--allow", allow, p)
        self.assertEqual(rc, 1)
        self.assertIn("1 allowed", out)
        self.assertIn("<g+0x0>", out)

    def test_allow_category_restricted(self):
        # g has an r2 finding (ext) and a mips4 finding (movn); allow only r2.
        words = [R(0x1F, 3, 2, 4, 0, 0x00), R(0, 3, 4, 2, 0, 0x0B)]
        p = self.write("c.elf", make_elf(words, symbols=[("g", 0, 8)]))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("g r2 mips32r1  # runtime-guarded\n")
        rc, out, _ = self.run_tool("--allow", allow, p)
        self.assertEqual(rc, 1)
        self.assertIn("1 allowed", out)
        self.assertIn("movn", out)

    def test_allow_entry_relative(self):
        # Stripped executable: data words after the entry point (musl's
        # _start_data). Entry = text_addr in elfgen.
        words = [0, 0, 0xEFE67340, 0xEFE67340]
        p = self.write("e.elf", make_elf(words))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("@entry+0x8 reserved cop2\n@entry+0x20 reserved\n")
        rc, out, err = self.run_tool("--allow", allow, p)
        self.assertEqual(rc, 1)
        self.assertIn("1 allowed", out)
        self.assertIn("0x8010100c", out)
        self.assertIn("matched nothing: @entry+0x20", err)

    def test_allow_entry_needs_categories(self):
        p = self.write("n.elf", make_elf([0]))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("@entry+0x8\n")
        with self.assertRaises(SystemExit):
            self.run_tool("--allow", allow, p)

    def test_allow_entry_ignored_for_relocatables(self):
        p = self.write("r.o", make_elf([0, 0, 0xEFE67340], etype=1))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("@entry+0x8 reserved\n")
        rc, _, _ = self.run_tool("--allow", allow, p)
        self.assertEqual(rc, 1)

    def test_allow_unknown_category_rejected(self):
        p = self.write("u.elf", make_elf([0]))
        allow = os.path.join(self.tmp, "allow.txt")
        with open(allow, "w") as f:
            f.write("g mips99\n")
        with self.assertRaises(SystemExit):
            self.run_tool("--allow", allow, p)

    def test_directory_scan_skips_non_elf(self):
        self.write("root/bin/ok", make_elf([0]))
        self.write("root/bin/script.sh", b"#!/bin/sh\necho hi\n")
        self.write("root/lib/bad.so", make_elf([R(0, 3, 4, 2, 0, 0x0A)]))
        rc, out, _ = self.run_tool(os.path.join(self.tmp, "root"))
        self.assertEqual(rc, 1, out)
        self.assertIn("2 file(s)", out)
        self.assertIn("movz", out)

    def test_foreign_elf_is_input_error(self):
        p = self.write("x86.elf", make_elf([0], machine=62))
        rc, _, err = self.run_tool(p)
        self.assertEqual(rc, 2)
        self.assertIn("not a MIPS ELF", err)

    def test_no_elf_found(self):
        os.makedirs(os.path.join(self.tmp, "empty"))
        rc, _, err = self.run_tool(os.path.join(self.tmp, "empty"))
        self.assertEqual(rc, 2)
        self.assertIn("no ELF files found", err)

    def test_named_non_elf_is_error(self):
        p = self.write("notes.txt", b"hello")
        rc, _, err = self.run_tool(p)
        self.assertEqual(rc, 2)
        self.assertIn("not an ELF", err)

    def test_mips16_header_flag(self):
        p = self.write("m16.elf", make_elf([0], eflags=0x20000000 | 0x04000000))
        rc, out, _ = self.run_tool(p)
        self.assertEqual(rc, 1)
        self.assertIn("MIPS16", out)


def _find_tool(*names):
    for n in names:
        if shutil.which(n):
            return n
    return None


AS = _find_tool("mips64-elf-as", "mips64-linux-gnuabi64-as", "mips-linux-gnu-as")
OBJCOPY = AS and AS[:-2] + "objcopy"
GCC = _find_tool("mips64-elf-gcc", "mips64-linux-gnuabi64-gcc")

MIPS3_ASM = """
    .set noreorder
    .text
    .globl f
f:  addu $2,$3,$4
    daddu $2,$3,$4
    dsll32 $2,$3,4
    dsrav $2,$3,$4
    mult $4,$5
    dmultu $4,$5
    ddiv $0,$4,$5
    mflo $2
    ld $2,8($29)
    sd $2,8($29)
    ldl $2,0($4)
    ldr $2,7($4)
    lwu $2,0($4)
    ll $2,0($4)
    sc $2,0($4)
    lld $2,0($4)
    scd $2,0($4)
    sync
    teq $4,$5
    tge $4,$5
    beql $4,$5,1f
    nop
1:  bgezal $4,2f
    nop
2:  mtc0 $2,$12
    dmfc0 $2,$14
    tlbwi
    tlbp
    cache 0x19,0($4)
    mul.d $f0,$f2,$f4
    nop
    add.s $f0,$f2,$f4
    div.d $f0,$f2,$f4
    sqrt.s $f0,$f2
    trunc.w.d $f0,$f2
    round.l.s $f0,$f2
    cvt.d.s $f0,$f2
    cvt.s.l $f0,$f2
    c.ole.d $f2,$f4
    bc1f 3f
    nop
3:  dmfc1 $2,$f0
    ctc1 $2,$31
    eret
    jr $31
    nop
"""

NON_MIPS3_ASM = {
    "movn $2,$3,$4": "mips4",
    "movz $2,$3,$4": "mips4",
    "pref 0,0($4)": "mips4",
    "lwxc1 $f0,$4($5)": "mips4",
    "madd.d $f0,$f2,$f4,$f6": "mips4",
    "movz.d $f0,$f2,$3": "mips4",
    "madd $3,$4": "mips32r1",
    "mul $2,$3,$4": "mips32r1",
    "clz $2,$3": "mips32r1",
    "dclz $2,$3": "mips32r1",
    "wait": "reserved",
    "ext $2,$3,4,8": "r2",
    "ins $2,$3,4,8": "r2",
    "seb $2,$3": "r2",
    "wsbh $2,$3": "r2",
    "rotr $2,$3,5": "r2",
    "drotr32 $2,$3,5": "r2",
    "synci 0($4)": "r2",
    "di $2": "r2",
    "mfhc1 $2,$f0": "r2",
    "rdhwr $3,$29": "emulated",
}


@unittest.skipUnless(AS, "no MIPS assembler on PATH")
class AssemblerIntegrationTests(unittest.TestCase):
    """Assemble real code with binutils and check it end to end."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def assemble(self, src, march):
        s = os.path.join(self.tmp, "t.s")
        o = os.path.join(self.tmp, f"t-{march}.o")
        with open(s, "w") as f:
            f.write(src)
        subprocess.run([AS, "-EB", f"-march={march}", "-mabi=n32", "-o", o, s],
                       check=True, capture_output=True)
        return o

    def test_mips3_assembles_clean(self):
        o = self.assemble(MIPS3_ASM, "vr4300")
        f = check_isa.scan_elf(check_isa.read_elf(o))
        self.assertEqual(f, [], [x.what for x in f])

    def test_newer_instructions_flagged(self):
        for insn, cat in NON_MIPS3_ASM.items():
            with self.subTest(insn=insn):
                src = f"    .set noreorder\n    .text\nf:  nop\n    {insn}\n    nop\n"
                o = self.assemble(src, "mips64r2")
                f = check_isa.scan_elf(check_isa.read_elf(o))
                self.assertEqual(len(f), 1, f"{insn}: {[(x.what, x.category) for x in f]}")
                self.assertEqual(f[0].category, cat, f"{insn}: {f[0].what}")
                self.assertEqual(f[0].addr, 4)

    def test_assembler_rejects_for_vr4300(self):
        # Sanity check that the tests above use instructions binutils also
        # considers outside the VR4300. Exceptions, each for a known reason:
        #   rdhwr  emulated by Linux; binutils needs .set mips32r2 for it
        #   mul    gas expands the three-operand form into mult+mflo
        #   wait   binutils allows WAIT for any MIPS III target because some
        #          MIPS III parts have it; the VR4300 does not
        skip = ("rdhwr", "mul ", "wait")
        for insn in NON_MIPS3_ASM:
            if insn.startswith(skip):
                continue
            with self.subTest(insn=insn):
                src = f"    .text\nf:  {insn}\n"
                with self.assertRaises(subprocess.CalledProcessError):
                    self.assemble(src, "vr4300")


@unittest.skipUnless(GCC, "no MIPS C compiler on PATH")
class CompilerIntegrationTests(unittest.TestCase):
    """Compile real C to exercise the checker on compiler output."""

    # Chained FP multiplies: without -mfix4300 GCC schedules mul.d/mul.s
    # back to back at every optimisation level (verified with GCC 13 and
    # binutils 2.42).
    FP_SRC = (
        "double p4(double a, double b, double c, double d) { return (a * b) * (c * d); }\n"
        "double dot(const double *x, const double *y, int n)"
        " { double s = 0; for (int i = 0; i < n; i++) s += x[i] * y[i] * x[i]; return s; }\n"
        "float sq(float a, float b, float c) { return a * a * b * b * c; }\n")
    R2_SRC = (
        "int g(int a, int b, int c) { return c ? a : b; }\n"
        "unsigned h(unsigned x) { return __builtin_clz(x); }\n"
        "long long r(long long a, long long b) { return a * b + 1; }\n")

    def compile(self, src, *flags):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        c, o = os.path.join(tmp, "t.c"), os.path.join(tmp, "t.o")
        with open(c, "w") as f:
            f.write(src)
        subprocess.run([GCC, "-EB", "-c", "-mabi=n32", *flags, c, "-o", o],
                       check=True, capture_output=True)
        return check_isa.scan_elf(check_isa.read_elf(o))

    def test_erratum_caught_without_fix_and_absent_with_it(self):
        for opt in ("-O0", "-O2", "-Os"):
            with self.subTest(opt=opt):
                unfixed = self.compile(self.FP_SRC, opt, "-march=vr4300", "-mno-fix4300")
                self.assertTrue(unfixed, "expected erratum findings without -mfix4300")
                self.assertEqual({x.category for x in unfixed}, {"erratum"})
                fixed = self.compile(self.FP_SRC, opt, "-march=vr4300", "-mfix4300")
                self.assertEqual(fixed, [], [x.where() for x in fixed])

    def test_mips64r2_output_flagged(self):
        f = self.compile(self.R2_SRC, "-O2", "-march=mips64r2")
        self.assertTrue({"mips4", "mips32r1"} & {x.category for x in f},
                        [(x.what, x.category) for x in f])
        clean = self.compile(self.R2_SRC, "-O2", "-march=vr4300")
        self.assertEqual(clean, [], [x.what for x in clean])


if __name__ == "__main__":
    unittest.main()
