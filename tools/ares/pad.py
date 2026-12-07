#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
"""pad.py SCRIPT - press pad buttons in ares (started by start.sh) via xdotool.

SCRIPT uses the fakepad letters (userland/n64osk/tests/qemu/fakepad.c):
U D L R d-pad, A B S(tart) Z, k j h l C-up/down/left/right, < > hold and
release L, { } hold and release R, . 200 ms, w 1 s. To type text, plan it
first with the QEMU test's planner, which simulates n64osk:

    printf 'type uname -a\\n\\n' | out/build/osk-qemu/plan   # or cc plan.c
    tools/ares/pad.py "$(...)"

The planner assumes n64osk's start state (selection on 'q'): plan a whole
session in one go.
"""
import os
import subprocess
import sys
import time

KEY = {'U': 'Up', 'D': 'Down', 'L': 'Left', 'R': 'Right', 'A': 'a', 'B': 'b',
       'S': 'Return', 'Z': 'z', 'k': 'i', 'j': 'k', 'h': 'j', 'l': 'l'}
HOLD = {'<': ('keydown', 'q'), '>': ('keyup', 'q'),
        '{': ('keydown', 'w'), '}': ('keyup', 'w')}
ENV = dict(os.environ, DISPLAY=os.environ.get('ARES_DISPLAY', ':9'))


def xdo(*a):
    subprocess.run(['xdotool', *a], env=ENV, check=True)


for ch in sys.argv[1]:
    if ch in KEY:       # n64joy polls once a frame: hold for a few frames
        xdo('keydown', KEY[ch]); time.sleep(0.07)
        xdo('keyup', KEY[ch]); time.sleep(0.07)
    elif ch in HOLD:
        xdo(*HOLD[ch]); time.sleep(0.07)
    elif ch == '.':
        time.sleep(0.2)
    elif ch == 'w':
        time.sleep(1)
