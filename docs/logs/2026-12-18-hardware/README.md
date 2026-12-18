# First hardware boot, reported 18 December 2026

The human lead ran the ares smoke-test ROM (repository commit 937e0fd,
sha256 44323007009b6b88...; stand-in toolchains and root filesystem, see
`../2026-12-07-ares-smoke/`) on a Nintendo 64 with Expansion Pak, from a
flashcart, on two displays: an LG television and a Cello monitor. Photos
cropped to the screen.

## Result

Boots to the shell prompt on hardware. The loader, kernel, n64cart root
filesystem, BusyBox init and rcS all run; n64osk finds the controllers
(`n64osk: 2 controller(s)`) and typing through it works (`ls`, `uname -a`,
`ps`, `time`).

- `tv-boot.jpg`: end of the boot log, rcS report `uptime 5.21 s`, `free`:
  total 4916, used 2444, free 812, buff/cache 1660, available 1508 (KiB).
- `tv-ps.jpg`: `ps` after some minutes: init has 15:12 of CPU time.
- `monitor.jpg`, `monitor-time.jpg`: the same build on the monitor.

## Findings

1. **init spins at 100 % CPU** (`tv-ps.jpg`). Reproduced on ares:
   `/proc/1/stat` state R, `/proc/stat` idle 7 ticks after a minute,
   `sleep 3` returning at once. Cause: `tinyconfig` turns off
   `COMPAT_32BIT_TIME`, and musl on N32 uses the 32-bit time system calls
   whenever the value fits (`nanosleep`, `rt_sigtimedwait`), which then
   return ENOSYS; BusyBox init's main loop never waits. Fixed in
   `kernel/n64.config`; on ares `sleep 3` takes 3 s and the CPU is idle at
   the prompt.
2. **Overscan** (DESIGN.md R16, confirmed): the TV cuts about half of the
   first character column; the monitor cuts about one and a half columns
   on the left and the whole top character row (the keyboard's number row
   is missing in `monitor.jpg`). Not fixed yet; options in DESIGN.md R16.
3. libdragon's EMUX detection in the loader does not fault on hardware
   (R14): the loader runs to the kernel.
