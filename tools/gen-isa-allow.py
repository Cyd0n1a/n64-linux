#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""gen-isa-allow.py - draft allow-list entries from check-isa.py output.

    tools/check-isa.py --max-report 0 out/kernel/vmlinux.32 \\
        | tools/gen-isa-allow.py > /tmp/entries.txt

Prints one entry per function: the function name, the categories found in
it, and a comment naming the CPU feature involved. It is a drafting aid:
diff the result against the committed allow-list and check every new
entry in the kernel source (is the code really behind a runtime feature
test the VR4300 fails?) before committing it.
"""

import collections
import re
import sys

FEATURES = (
    ("select field", "MIPS32 CP0 select registers"),
    ("DSP", "DSP ASE (cpu_has_dsp)"),
    ("XPA", "XPA (cpu_has_xpa)"),
    ("MT ASE", "MT ASE (cpu_has_mipsmt)"),
    ("MSA", "MSA (cpu_has_msa)"),
    ("tlbinv", "TLBINV (cpu_has_tlbinv)"),
    ("deret", "EJTAG (cpu_has_ejtag)"),
    ("wait", "WAIT idle, unused on R4300"),
)

LINE = re.compile(r"<([^+>]+)\+0x[0-9a-f]+>: [0-9a-f]+ (.*) \[(\w+)\]$")


def main() -> int:
    funcs = collections.OrderedDict()
    for line in sys.stdin:
        if line.rstrip().endswith("(warning)"):
            continue
        m = LINE.search(line.rstrip())
        if not m:
            continue
        sym, what, cat = m.groups()
        entry = funcs.setdefault(sym, (set(), set()))
        entry[0].add(cat)
        entry[1].add(next((label for key, label in FEATURES if key in what), what))
    if not funcs:
        return 0
    width = max(len(s) for s in funcs)
    for sym in sorted(funcs):
        cats, reasons = funcs[sym]
        print(f"{sym:<{width}} {' '.join(sorted(cats)):<17} # {'; '.join(sorted(reasons))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
