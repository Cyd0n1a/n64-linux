# Phase 3: first boot (handover)

Acceptance (DESIGN.md 9): shell prompt on ares, confirmed on hardware, boot
log saved to `docs/logs/`. This needs the pinned toolchains, which cannot be
downloaded in the development sandbox, and an emulator and a console, so the
steps below are for the human lead. Paste or commit the outputs listed under
"Send back"; Claude records them in `docs/logs/` and `docs/measurements.md`.

The loader and kernel have booted to a shell in ares in the development
sandbox, with stand-in toolchains and a stand-in root filesystem, and the
on-screen keyboard typed commands there (`docs/logs/2026-12-07-ares-smoke/`).
The Docker build, the pinned toolchains and the Buildroot root filesystem
have not run end to end yet, so expect the first problems in step 1.

## 1. Build the ROM

On a Linux host with Docker and network access, from a fresh clone:

```sh
git clone --recurse-submodules https://github.com/Cyd0n1a/n64-linux
cd n64-linux
make docker-pin                # records the base image digest in versions.lock
make docker-toolchains         # both toolchains; expect one to two hours
make docker-rom 2>&1 | tee rom-build.log
make docker-check 2>&1 | tee check.log
git rev-parse HEAD
git status --short             # versions.lock and toolchains/sources.sha256 change
```

`make docker-rom` ends by running `inspect-rom.py` on `out/n64linux.z64`;
its report is the last part of `rom-build.log`.

Send back:

- the first error and the 30 lines before it, if any step fails;
- otherwise the tail of `rom-build.log` (the `inspect-rom` report),
  `check.log`, `out/kernel/size-report.txt`, `out/rootfs/size-report.txt`;
- the commit hash, and `git diff versions.lock toolchains/sources.sha256`
  (or commit and push those two files: they are meant to be committed after
  the first successful download).

Do not commit `out/n64linux.z64` or any other ROM.

## 2. ares

Use a current ares release. The ROM needs 8 MiB of RDRAM: make sure the
Expansion Pak is enabled for the Nintendo 64 (without it the loader stops
with "Expansion Pak required"). Map controller port 1 to the keyboard or a
pad you have.

Start it from a terminal so its log output is visible:

```sh
ares --system "Nintendo 64" out/n64linux.z64 2>&1 | tee ares.log
```

Expected on screen, in order:

1. The loader, for a moment: `n64boot: N64 Linux loader`, a `kernel:` line
   with sizes and addresses, a `cmdline:` line, `starting kernel at 0x...`.
   The same lines may also appear in the terminal (libdragon's emulator log
   channel).
2. Kernel messages on the framebuffer console (40 x 30 characters).
3. `N64 Linux: uptime N s`, the output of `free`, then a `#` prompt on tty1.
4. The on-screen keyboard over the half of the screen without the cursor.
   If it is not there, press Z.

Keyboard controls: stick or D-pad move, A types, B Backspace, Start Enter,
C buttons arrows, L Shift, R Ctrl, Z show or hide.

At the prompt, type these and take a screenshot after each (ares: Tools,
Capture Screenshot, or a photo of the window):

```sh
uname -a
free
grep -e Mem -e Slab /proc/meminfo
mount
dmesg | more
```

For `dmesg | more`, take one screenshot per page; Space (the wide key on
the bottom row) advances.

Send back: the screenshots, `ares.log`, the ares version, and what happened
if it stopped before the prompt (the last screen in full, and how long you
waited).

## 3. Hardware

Copy `out/n64linux.z64` to the flashcart as you would any homebrew ROM; no
save type is needed. Expansion Pak fitted, controller in port 1.

With a SummerCart64, the loader's log also goes to USB. Before powering on:

```sh
sc64deployer upload out/n64linux.z64
sc64deployer debug | tee sc64.log
```

To fit the picture to the display, hold R while switching on: the loader
shows a border screen. The C buttons choose an edge, the D-pad moves it,
Z restores the default, B cancels and Start saves (in the cartridge's
EEPROM save) and boots. Move each edge until its white line is just fully
visible; later boots use the saved value without asking.

Time from power-on to the `#` prompt with a stopwatch (the `uptime` figure
rcS prints only counts from kernel start).

At the prompt, run the same commands as on ares and photograph the screen
after each, then `dmesg | more` page by page.

Also look at the left edge of the screen: on ares the first character
column is cut off (DESIGN.md R16). Say whether you can read the first
letter of each line on your TV.

Send back: the photos, the stopwatch time, the flashcart model and firmware
version, `sc64.log` if you have one, and anything that differs from ares
(garbage on screen, controller not responding, hangs).

## If it fails

- Loader error (`n64boot: error: ...` then `Halted.`): the line names the
  check and the value; that alone is usually enough.
- Black screen after `starting kernel`: wait 60 seconds, then send the
  last loader screen. On ares, also try one boot with the console cmdline
  extended: `make docker-rom ROM_CMDLINE="ignore_loglevel initcall_debug"`.
- Kernel panic: photograph the whole panic screen.
- Prompt but no keyboard: try Z; if nothing, `dmesg | grep -i -e joy -e input`
  is the useful screen (type it on a host keyboard on ares if the pad is dead
  there too).
