# ares smoke test, 7 December 2026

First boot of the real loader and kernel, in ares running headless in the
development sandbox. **Not** the phase 3 acceptance boot: the toolchains
and root filesystem are stand-ins (see `docs/measurements.md`, phase 3).

- ares 99a40a4, built from source (N64 core only; SDL3 3.2.x built
  locally), Expansion Pak on, run under Xvfb with Mesa lavapipe.
- ROM: `n64boot` + `vmlinux.32` (Linux 7.3.8, `kernel/n64.config` of this
  commit) + stand-in squashfs (busybox 1.36.1 from github.com/mirror/busybox,
  musl 1.2.6 from github.com/kraj/musl at the v1.2.6 tag, 9fa28ec; the
  project overlay; n64osk). GCC 16 links `-latomic_asneeded` by default; an
  empty archive stood in for it.
- Input: controller port 1 mapped to the X keyboard and driven with
  `tools/ares/pad.py`, typing through n64osk.

Files: `dmesg.txt` (read from the printk ring buffer through ares's gdb
server, `tools/ares/dmesg.sh`), `uname.png` and `shell.png` (screenshots at
the prompt: `uname -a`, `cat /proc/cpuinfo`, `grep -e Mem -e Slab
/proc/meminfo`, `mount`).

## Failures found and fixed, in order

1. Loader: libdragon assertion in `data_cache_hit_invalidate` (unaligned
   kernel `filesz`) after the segment DMA. Removed the post-DMA invalidate
   (DESIGN.md 6.2).
2. `can't run '/etc/init.d/rcS': Exec format error`: `BINFMT_SCRIPT` off in
   `tinyconfig`.
3. `init=/bin/sh`: kernel panic, init exit code 4 (SIGILL):
   `MIPS_FP_SUPPORT` off in `tinyconfig`. Added it and `FUTEX`.
4. Boot apparently hung in `rcS`; gdb showed the CPU always in the
   kernel's XZ decoder. `MemAvailable` was 376 KiB with 3 MiB of slab,
   traced (gdb breakpoints on `new_slab`) to kernfs nodes, shmem inodes
   and kmalloc for 512 legacy BSD pty devices. `LEGACY_PTYS` off.
5. n64osk killed by the OOM killer: `KDFONTOP` makes the kernel allocate
   4 MiB. n64osk now has a built-in font (DESIGN.md 6.7).
6. Every static executable failed `check-isa.py`: musl's `_start_data`
   words in `.text`. Allowed in `rootfs/isa-allow.txt`, also by entry
   offset for stripped binaries.

## Observations for hardware

- The leftmost character column is cut off on ares even with overscan off
  (R16): check on a TV.
- `rcS` takes about 7 s on ares (R15).
- `simple-framebuffer: cannot reserve video memory` is printed at boot;
  the framebuffer works.
