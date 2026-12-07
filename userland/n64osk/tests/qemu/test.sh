#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Runs from inittab (::once:), output on the serial console.
echo "TEST fb0 $(cat /sys/class/graphics/fb0/virtual_size) $(cat /sys/class/graphics/fb0/bits_per_pixel) bpp"
echo "TEST n64osk $(pidof n64osk >/dev/null && echo running || echo 'not running')"
sleep 2				# let the tty1 shell start
touch /tmp/go
i=0
while [ ! -f /tmp/fakepad.done ] && [ $i -lt 480 ]; do
	sleep 0.5
	i=$((i + 1))
done
sleep 1

for r in r1 r2 r3 r5 r6; do
	if [ -f /tmp/$r ]; then echo "RESULT $r $(cat /tmp/$r)"; else echo "RESULT $r <missing>"; fi
done
echo "SCREEN-BEGIN"
fold -w 40 /dev/vcs1
echo
echo "SCREEN-END"
for f in /shots/shot*.fb; do
	echo "SHOT-BEGIN ${f##*/}"
	base64 "$f"
	echo "SHOT-END"
done
echo "TEST-END"
reboot -f
