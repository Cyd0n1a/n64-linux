# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""Minimal ELF writer for tests: one executable section, optional symbols."""

import struct


def make_elf(words, *, is64=False, big=True, machine=8, etype=2,
             text_addr=0x80101000, symbols=(), eflags=0x20000000,
             data_section=b""):
    """Return bytes of an ELF with sections: null, .text, [.data], .symtab,
    .strtab, .shstrtab.

    words    32-bit instruction words placed in .text
    symbols  (name, offset_in_text, size) tuples, as STT_FUNC in .text
    """
    e = ">" if big else "<"
    text = b"".join(struct.pack(e + "I", w) for w in words)

    shstr = b"\0.text\0.data\0.symtab\0.strtab\0.shstrtab\0"
    def shname(n):
        return shstr.index(n.encode() + b"\0")

    strtab = b"\0"
    syms = []
    for name, off, size in symbols:
        syms.append((len(strtab), off, size))
        strtab += name.encode() + b"\0"

    ehsize = 64 if is64 else 52
    shentsize = 64 if is64 else 40
    symentsize = 24 if is64 else 16

    # Layout: header, .text, .data, .symtab, .strtab, .shstrtab, section headers
    off = ehsize
    text_off = off
    off += len(text)
    data_off = off
    off += len(data_section)
    off = (off + 7) & ~7
    symtab_off = off
    symtab = b"\0" * symentsize  # null symbol
    for st_name, soff, size in syms:
        value = soff if etype == 1 else text_addr + soff
        info = (1 << 4) | 2  # STB_GLOBAL, STT_FUNC
        if is64:
            symtab += struct.pack(e + "IBBHQQ", st_name, info, 0, 1, value, size)
        else:
            symtab += struct.pack(e + "IIIBBH", st_name, value, size, info, 0, 1)
    off += len(symtab)
    strtab_off = off
    off += len(strtab)
    shstr_off = off
    off += len(shstr)
    off = (off + 7) & ~7
    shoff = off

    sections = [
        # name, type, flags, addr, offset, size, link, info, align, entsize
        (0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (shname(".text"), 1, 0x6, 0 if etype == 1 else text_addr, text_off, len(text), 0, 0, 4, 0),
        (shname(".data"), 1, 0x3, 0, data_off, len(data_section), 0, 0, 4, 0),
        (shname(".symtab"), 2, 0, 0, symtab_off, len(symtab), 4, 1, 8, symentsize),
        (shname(".strtab"), 3, 0, 0, strtab_off, len(strtab), 0, 0, 1, 0),
        (shname(".shstrtab"), 3, 0, 0, shstr_off, len(shstr), 0, 0, 1, 0),
    ]
    shnum = len(sections)
    shstrndx = 5

    ident = b"\x7fELF" + bytes([2 if is64 else 1, 2 if big else 1, 1]) + b"\0" * 9
    if is64:
        hdr = ident + struct.pack(e + "HHIQQQIHHHHHH", etype, machine, 1, text_addr, 0,
                                  shoff, eflags, ehsize, 0, 0, shentsize, shnum, shstrndx)
    else:
        hdr = ident + struct.pack(e + "HHIIIIIHHHHHH", etype, machine, 1, text_addr, 0,
                                  shoff, eflags, ehsize, 0, 0, shentsize, shnum, shstrndx)

    out = bytearray(hdr)
    out += text + data_section
    out += b"\0" * (symtab_off - len(out))
    out += symtab + strtab + shstr
    out += b"\0" * (shoff - len(out))
    for s in sections:
        if is64:
            out += struct.pack(e + "IIQQQQIIQQ", *s)
        else:
            out += struct.pack(e + "IIIIIIIIII", *s)
    return bytes(out)
