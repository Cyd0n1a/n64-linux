# Measurements

Per DESIGN.md section 11. Static figures come from `out/kernel/size-report.txt`
and `out/rootfs/size-report.txt`; runtime figures from the boot report `rcS`
prints and from `cat /proc/meminfo` at the shell.

## Phase 1, static (no project patches)

Built 6 December 2026 in the development sandbox. Network policy there blocks
the Buildroot toolchain downloads, so this kernel was built with a **stand-in
toolchain**: GCC 16.2.0 built from the `releases/gcc-16.2.0` tag with this
project's GCC patch and the same `--with-arch=vr4300 --with-abi=n32` options
Buildroot uses, paired with Ubuntu's binutils 2.42 instead of the pinned
2.45.1. Repeat with the pinned toolchain (`make kernel`) before comparing.

| Item | Value |
|---|---|
| Kernel | Linux 7.3.8 (5c986616), 0 patches |
| Config | `kernel/n64.config` on `tinyconfig`, sha256 41d9c5a2...4139 |
| `size vmlinux` text / data / BSS | 2,076,220 / 891,152 / 221,908 B |
| Total (text + data + BSS) | 3,189,280 B (3.04 MiB) |
| of which `.init.text` + `.init.data` (freed after boot) | 86,152 + 46,656 = 132,808 B |
| `vmlinux.32` load range (physical) | 0x00101000 - 0x004162D4 |
| ISA check | 0 errors, 4 warnings (emulated `rdhwr`), 310 findings allowed by `kernel/isa-allow.txt` |
| With `INPUT_MISC`, `INPUT_UINPUT`, `FB_DEVICE` for n64osk (7 Dec) | 2,083,512 / 887,960 / 221,908 B = 3,193,380 B (+4,100 B); ISA check unchanged |
| Root filesystem | not built in the sandbox (downloads blocked) |

Experiment, not part of the build: adding a `mach-n64/cpu-feature-overrides.h`
that declares DSP, MT, MSA, XPA, watch, MMID, MAAR, FTLB, HTW, TLBINV,
UserLocal and MIPS32/64 release support absent reduced the total to
3,094,948 B (-94,332 B) and the ISA findings from 310 to 97.

## Per-build record (phase 4 onwards)

| Date | Kernel | Config sha256 | Toolchain | size vmlinux (t/d/b) | MemTotal | MemFree | MemAvailable | Slab | Boot, hardware | Boot, ares |
|---|---|---|---|---|---|---|---|---|---|---|

## Phase 2, static (loader and ROM)

Built 7 December 2026 in the development sandbox with a **stand-in libdragon
toolchain** (GCC 16.2.0 from the release tag, newlib 4.4.0.20231231 and
binutils 2.42 from Ubuntu's source packages, libdragon's configure options),
because the pinned toolchain's downloads are blocked there. libdragon itself
is the pinned commit 39d0d609. Repeat with `make loader` on the pinned
toolchain before comparing.

| Item | Value |
|---|---|
| Loader image end (`end`) | 0x8002DAA8: 186 KiB image, 0xD3558 (845 KiB) below the kernel load address |
| Heap reserve required by the build check | 0xA8000 (672 KiB); console framebuffers 614,400 B |
| Loader ROM (`n64boot.z64`: header, IPL3, compressed ELF) | 147,456 B, 14 % of the 1 MiB before the directory |
| ISA check | 0 errors, 5 EMUX instructions allowed (`loader/isa-allow.txt`) |
| Test ROM (real loader and kernel, placeholder rootfs) | 8 MiB; kernel ELF 3,484,368 B at 0x110000; `inspect-rom.py` valid, libdragon prod IPL3 |

## Phase 3, ares smoke test (stand-in root filesystem)

7 December 2026, in the development sandbox: ares built from source
(99a40a4) and run headless (`tools/ares/`). The kernel and loader are the
stand-in-toolchain builds above, with the phase 3 kernel fragment
(`BINFMT_SCRIPT`, `MIPS_FP_SUPPORT`, `FUTEX`, no `LEGACY_PTYS`). The root
filesystem is **not** the Buildroot one: busybox 1.36.1 (`defconfig`,
static, `tc` off) and musl 1.2.6 built with the stand-in GCC for
`-march=vr4300 -mabi=n32 -mhard-float`, plus the project's overlay and
n64osk; 749,568 B squashfs (XZ, 64 KiB blocks). Details in
`docs/logs/2026-12-07-ares-smoke/`. Figures are for orientation only.

| Item | Value |
|---|---|
| `size vmlinux` text / data / BSS | 2,181,000 / 903,760 / 221,948 B = 3,306,708 B (+113,328 B, almost all FP support) |
| Kernel "Memory:" line | 4256K/8192K available (2030K code, 585K rwdata, 260K rodata, 180K init, 216K bss, 3456K reserved) |
| printk buffers | 131,072 + 458,752 = 589,824 B (`LOG_BUF_SHIFT=17`) |
| `MemTotal` / `MemFree` / `MemAvailable` / `Slab` at the prompt | 4,916 / 732 / 1,528 / 1,784 KiB |
| Same, before `LEGACY_PTYS` was turned off | 4,916 / 372 / 376 / 3,028 KiB |
| Kernel start to `Run /sbin/init` | 1.16 s (ares) |
| `rcS` uptime report | 8.76 s (ares); see R15 |

## Phase 3, first hardware boot (stand-in root filesystem)

Reported 18 December 2026; the ares smoke-test ROM above, before the
`COMPAT_32BIT_TIME` fix. Details in `docs/logs/2026-12-18-hardware/`.

| Item | Value |
|---|---|
| `rcS` uptime report | 5.21 s (hardware) against 8.76 s (ares) |
| `free` at the prompt | total 4,916, used 2,444, free 812, buff/cache 1,660, available 1,508 KiB |
| Controllers found by n64osk | 2 |
