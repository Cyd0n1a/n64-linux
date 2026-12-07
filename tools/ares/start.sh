#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# Start ares headless (Xvfb) on a ROM, with controller port 1 mapped to the
# X keyboard so pad.py can drive it, and ares's gdb server on port 9123.
#
#   tools/ares/start.sh ROM [OUTDIR]
#
# Environment: ARES (ares binary), ARES_DISPLAY (default :9).
# A development aid for DESIGN.md 11 (headless emulator); not part of the
# build. Screenshots: DISPLAY=:9 import -window root shot.png
set -euo pipefail
rom=$(realpath "$1"); out=${2:-.}
ARES=${ARES:-ares}
export DISPLAY=${ARES_DISPLAY:-:9} SDL_AUDIODRIVER=dummy
mkdir -p "$out"
pgrep -f "Xvfb $DISPLAY" >/dev/null || { Xvfb "$DISPLAY" -screen 0 1280x960x24 >/dev/null 2>&1 & sleep 1; }
pkill -x ares || true; sleep 0.5

# Pad button -> ares X keyboard input index (ruby/input/keyboard/xlib.cpp).
map=(Up=84 Down=85 Left=86 Right=87 A=35 B=36 Start=89 Z=60 L=51 R=58
     C-Up=43 C-Down=45 C-Left=44 C-Right=46)
args=()
for m in "${map[@]}"; do
	args+=(--setting "Nintendo64/Input/Controller.Port.1/Gamepad/${m%=*}=0x1/0/${m#*=};;")
done
cd "$out"
setsid "$ARES" --system "Nintendo 64" --no-file-prompt \
	--setting Nintendo64/ExpansionPak=true --setting Developer/HomebrewMode=true \
	--setting Input/Defocus=Allow --setting Video/Overscan=false \
	--setting Developer/DebugServerEnabled=true --setting Developer/DebugServerPort=9123 \
	--setting Developer/DebugServerUseIPv4=true \
	"${args[@]}" "$rom" > ares.out 2>&1 < /dev/null &
