#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Read the kernel log out of a running ares (start.sh) through its gdb
# server, without touching the guest: dumps the printk ring buffer and
# decodes it with prb.py.
#
#   tools/ares/dmesg.sh out/kernel/vmlinux > dmesg.txt
#
# Needs gdb-multiarch. Assumes CONFIG_LOG_BUF_SHIFT's static buffers
# (__log_buf, _printk_rb_static_descs/_infos) and a 64-bit kernel.
set -euo pipefail
vmlinux=$1
here=$(dirname "$(realpath "$0")")
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
nm=${NM:-mips64-linux-gnuabi64-nm}
sym() { "$nm" "$vmlinux" | awk -v s="$1" '$3 == s { print "0x" $1 }'; }
sz() { "$nm" -S "$vmlinux" | awk -v s="$1" '$4 == s { print "0x" $2 }'; }
gdbcmds=(-ex "set architecture mips:4000" -ex "set endian big"
	 -ex "target remote 127.0.0.1:9123")
for s in __log_buf _printk_rb_static_descs _printk_rb_static_infos; do
	a=$(sym "$s"); n=$(sz "$s")
	gdbcmds+=(-ex "dump binary memory $tmp/$s.bin $a $a+$n")
done
gdb-multiarch -q -batch "${gdbcmds[@]}" -ex detach "$vmlinux" >/dev/null 2>&1
python3 "$here/prb.py" "$tmp/__log_buf.bin" "$tmp/_printk_rb_static_descs.bin" \
	"$tmp/_printk_rb_static_infos.bin"
