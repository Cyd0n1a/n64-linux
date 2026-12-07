#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""prb.py LOGBUF DESCS INFOS - decode a dumped printk ring buffer (64-bit,
big-endian kernel; kernel/printk/printk_ringbuffer.h) into dmesg lines."""
import struct
import sys

buf, descs, infos = (open(p, 'rb').read() for p in sys.argv[1:4])
DESC, INFO = 24, 88   # struct prb_desc, struct printk_info
recs = []
for i in range(len(descs) // DESC):
    state, begin, _next = struct.unpack_from('>QQQ', descs, i * DESC)
    if not (state or begin or _next):
        continue
    seq, ts, tlen = struct.unpack_from('>QQH', infos, i * INFO)
    off = begin % len(buf) + 8          # skip the block's id word
    recs.append((seq, ts, buf[off:off + tlen].decode('latin-1')))
for seq, ts, text in sorted(recs):
    print('[%5d.%06d] %s' % (ts // 10**9, ts // 1000 % 10**6, text))
