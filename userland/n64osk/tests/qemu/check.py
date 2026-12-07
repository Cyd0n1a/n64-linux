#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""check.py SERIAL_LOG SCENARIO OUTDIR - verify an n64osk QEMU test run.

Compares the RESULT lines in the serial log with the EXPECT comments in
the scenario, prints the console text, and converts screenshots to PNG
(when Pillow is available) in OUTDIR.
"""

import base64
import os
import re
import sys


def expectations(path):
    exp = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            m = re.match(r"#\s*EXPECT\s+(\S+)\s+(.*)$", line.rstrip("\n"))
            if m:
                exp[m.group(1)] = m.group(2)
    return exp


def to_png(raw, path):
    try:
        from PIL import Image
    except ImportError:
        return False
    header, pixels = raw.split(b"\n", 1)
    w, h, bpp, line, ro, rl, go, gl, bo, bl = map(int, header.split())
    img = Image.new("RGB", (w, h))
    px = img.load()
    step = bpp // 8
    for y in range(h):
        for x in range(w):
            o = y * line + x * step
            v = int.from_bytes(pixels[o:o + step], "little")
            def ch(off, ln):
                c = (v >> off) & ((1 << ln) - 1)
                return c * 255 // ((1 << ln) - 1)
            px[x, y] = (ch(ro, rl), ch(go, gl), ch(bo, bl))
    img.save(path)
    return True


def main():
    log_path, scenario, outdir = sys.argv[1:4]
    with open(log_path, "rb") as f:
        log = f.read().decode("latin-1")
    exp = expectations(scenario)

    if "TEST-END" not in log:
        print("FAIL: the test did not finish (no TEST-END in the serial log)")
        print(log[-3000:])
        return 1

    got = dict(re.findall(r"^RESULT (\S+) (.*?)\r?$", log, re.M))
    ok = True
    for key, want in exp.items():
        have = got.get(key, "<no RESULT line>")
        status = "ok  " if have == want else "FAIL"
        ok &= have == want
        print(f"{status} {key}: expected {want!r}, got {have!r}")

    m = re.search(r"SCREEN-BEGIN\r?\n(.*?)SCREEN-END", log, re.S)
    if m:
        print("--- console text (tty1) ---")
        print(m.group(1).rstrip())
        print("---------------------------")

    for name, data in re.findall(r"SHOT-BEGIN (\S+)\r?\n(.*?)SHOT-END", log, re.S):
        png = os.path.join(outdir, name.replace(".fb", ".png"))
        try:
            raw = base64.b64decode(re.sub(r"\s", "", data))
            if to_png(raw, png):
                print(f"screenshot: {png}")
        except (ValueError, IndexError) as exc:
            print(f"FAIL screenshot {name}: {exc}")
            ok = False

    for line in log.splitlines():
        if line.startswith(("n64osk:", "fakepad:", "TEST ")):
            print(line.rstrip())

    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
