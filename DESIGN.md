# N64 Linux with a libdragon boot stage - Design Document

| | |
|---|---|
| Status | Draft for implementation; section 4 verified against source; phase 1, on-screen keyboard and phase 2 recorded; licences decided; phase 3 ares smoke test and first hardware boot recorded; overscan border and border screen (revision 10) |
| Date | 6 December 2026 |
| Audience | Claude Code (implementer) and the human project lead (reviewer, hardware tester) |
| Target | Nintendo 64 retail console with 8 MiB RDRAM (Expansion Pak), flashcart boot |

---

## 1. Summary

Build a reproducible Nintendo 64 Linux system from current mainline Linux, using libdragon only where it belongs: as the boot stage and as hardware reference material. The kernel's existing N64 platform code (`CONFIG_MACH_NINTENDO64`, merged in Linux 5.12) already drives the CPU, timer, VI, PI, SI and AI. This project:

1. Replaces the 2020-era bootloader (clbr/n64bootloader, GCC 8.2, pre-2023 libdragon API) with a new loader written against the final libdragon tree, booted by libdragon's open-source IPL3, so the ROM contains no Nintendo boot code.
2. Produces a single, scripted build: toolchains, kernel, root filesystem and ROM, with pinned versions.
3. Measures the system for the first time (kernel image size, MemFree after boot, boot-to-shell time) and reduces its footprint.
4. Adds the kernel drivers that turn a read-only demo into a usable small system: an MI interrupt demultiplexer, interrupt-driven `n64cart`, a flashcart SD block driver and a USB early console.
5. Prepares the platform for upstream maintenance (defconfig, MAINTAINERS entry).

## 2. Architectural constraint (read before writing any code)

**libdragon must never run alongside the kernel.** libdragon is a single-address-space bare-metal SDK. It links into cached, unmapped KSEG0 (`.intvectors` at 0x80000000, `.text` at 0x80000400), installs its own exception vectors and never programs the TLB. Linux needs those vectors and the TLB. Therefore:

- libdragon code runs **only** in the loader, and is entirely discarded when control passes to the kernel.
- libdragon code is **never** linked into the kernel and **never** used as a userspace library under Linux (MMIO in KSEG1, COP0 and cache instructions all trap in user mode).
- libdragon source may be **read as reference** when writing kernel drivers. Its own code is under the Unlicense and may be adapted into GPL-2.0 kernel code. Third-party code vendored inside libdragon is not covered by that (see section 10).

## 3. Goals and non-goals

### Goals

- G1. Boot current stable mainline Linux to a BusyBox shell on ares and on real hardware, from a ROM built entirely by this repository's scripts.
- G2. ROM contains libdragon's open IPL3, not Nintendo's.
- G3. Every version (kernel, libdragon commit, Buildroot, GCC) pinned in one file.
- G4. Published measurements of footprint and boot time in `docs/measurements.md`.
- G5. At least 1 MiB more free RAM at the shell prompt than the unmodified baseline configuration.
- G6. Writable persistent storage via a flashcart SD block driver (SummerCart64 first).
- G7. Kernel patches in upstreamable form (`checkpatch.pl` clean, one logical change per patch, GPL-2.0).

### Non-goals

- Running libdragon, rspq, rdpq or its OpenGL port under Linux.
- 4 MiB (no Expansion Pak) support. The platform hard-codes 8 MiB and so will we.
- nommu Linux. The VR4300 has a full MMU (32-entry joint TLB); nommu is unnecessary.
- PAL, 640x480 or other VI modes (deferred; see section 12).
- RSP/RDP drivers, Controller Pak, RTC, keyboard (deferred).
- A graphical environment.

## 4. Background facts the implementation relies on

Verify each against source before depending on it; file paths are given so this is quick.

**Verified 6 December 2026** against Linux v7.3.8 (commit 5c986616), libdragon `preview` 39d0d609, GCC 16.2.0 and Buildroot 2026.11. Rows marked *Corrected* or *Added* changed in that check.

| Fact | Source to check |
|---|---|
| Platform selects `SYS_HAS_CPU_R4300`, big-endian, 32- and 64-bit kernels, `DMA_NONCOHERENT`, `IRQ_MIPS_CPU`, `SYS_SUPPORTS_ZBOOT`, no device tree | `arch/mips/Kconfig` |
| RAM is assumed, not probed: `memblock_add(0x0, 8 * 1024 * 1024)` | `arch/mips/n64/init.c` |
| Load address 0xffffffff80101000 (sign-extended 0x80101000, physical 0x00101000) | `arch/mips/n64/Platform` |
| Framebuffer: NTSC 320x240 r5g5b5a1, `kzalloc(W*H*2 + 63, GFP_DMA \| GFP_KERNEL)` aligned to 64 bytes by hand, exposed as `simple-framebuffer`. The 153,663 B request exceeds the slab limit and becomes an order-6 page allocation (262,144 B) | `arch/mips/n64/init.c` |
| `n64cart` (Kconfig symbol `N64CART`, *corrected* from `BLK_DEV_N64CART`): read-only, 4 KiB blocks, busy-waits on PI DMA, window from `n64cart.start` / `n64cart.size`. *Added:* both are bytes, decimal or `0x` hex; `start` may be a cart offset or a PI address (it is ORed with 0x10000000); `size` must be a multiple of 4 KiB or probe fails; device node `/dev/n64cart`, no partitions | `drivers/block/n64cart.c` |
| `n64joy` polls SI every 16 ms | `drivers/input/joystick/n64joy.c` |
| `snd-n64`: 8-48 kHz stereo, 32 KiB buffer ceiling, reads MI by hand | `sound/mips/snd-n64.c` |
| All RCP interrupts share CPU IP2; no irq-domain demux | `arch/mips/n64/irq.c` |
| `ARCH_DMA_MINALIGN` set to `L1_CACHE_BYTES`, which is 32 because `MIPS_L1_CACHE_SHIFT` defaults to 5 | `arch/mips/include/asm/mach-n64/kmalloc.h` |
| Kernel expects firmware-style argc/argv in a0/a1. *Added:* `prom_init()` calls the generic `fw_init_cmdline()`, which requires a0 < `CKSEG0` and a1 >= `CKSEG0` (so a1 must be sign-extended), reads argv as an array of **32-bit words** (`int *`, each sign-extended to a pointer), and copies argv[1..argc-1], space-joined, into `arcs_cmdline`. a2 is envp (0 for none) | `arch/mips/n64/init.c`, `arch/mips/fw/lib/cmdline.c` |
| No `-mfix4300` in kernel flags; the R4300 build uses `-march=r4300 -Wa,--trap`. *Added:* the kernel is built with `-msoft-float`, and GCC's `-mfix4300` only inserts a NOP after `mul.s`/`mul.d`, so the flag cannot change kernel code (see 7.5) | `arch/mips/Makefile`, GCC `config/mips/mips.md` |
| Baseline system: 64-bit kernel (v5.10 + author's branch), N32 musl 1.2.1 userland, "constantly flirting with OOM". *Corrected:* boot order is loader, kernel, small **built-in initramfs**, then the cart disk image | clbr/n64bootloader `n64linux/README` |
| libdragon IPL3 loads an appended ELF and ignores RDRAM above 8 MiB (r10). *Corrected:* boot parameters are passed in **DMEM** (bytes 0-15: memory size, entropy, ROM/TV/reset/console type, ELF offset), not registers; only `$sp` is defined (end of RDRAM). *Added:* uncompressed `PT_LOAD` segments go to `p_vaddr` (low 32 bits; `p_paddr` is the decompression target); ELF32 and ELF64 accepted; the ELF must be 256-byte aligned in ROM and is found by linear scan; the last 64 KiB of RDRAM are reserved to IPL3; RDRAM is cleared before boot | libdragon `boot/README.md`, `boot/loader.c` |
| Memory size under libdragon IPL3 comes from `__boot_memsize`, exposed as `get_memory_size()` / `is_memory_expanded()`. *Added:* `is_memory_expanded()` tests `>= 0x7C0000`, because IPL3 reports 8 MiB iQue allocations as 0x7C0000 | libdragon `src/n64sys.c`, `boot/ipl3.c` |
| libdragon heap runs from `__bss_end` to `KSEG0 + __boot_memsize - STACK_SIZE`. *Corrected (implication):* the 64 KiB stack (`STACK_SIZE` 0x10000) is at the **top** of RDRAM, not in low memory; `sbrk_top()` allocates downwards from below it | libdragon `src/system.c` |
| libdragon upstream reportedly archived 1 Oct 2026; final commits 15 Sep 2026 (`trunk` e356bf3f, `preview` 39d0d609). Commit hashes confirmed by `git ls-remote`; archive date not checked | `git ls-remote` |
| *Added:* Linux emulates `rdhwr` of hardware registers 0-3 and 29 on pre-R2 CPUs; musl reads the thread pointer with `rdhwr $3, $29`, so every TLS access traps | `arch/mips/kernel/traps.c` (`simulate_rdhwr`) |
| *Added:* the VR4300 lacks `wait`. binutils accepts it for any MIPS III target because some MIPS III parts have it; Linux leaves `CPU_R4300` out of its WAIT users | `arch/mips/kernel/idle.c` |
| *Added:* Buildroot 2026.11 has no MIPS III variant; generic MIPS64 means `-march=mips64` (MIPS64 R1). It does offer GCC 16.2.0, the same version libdragon's toolchain uses | `arch/Config.in.mips`, `package/gcc/Config.in.host` |
| *Added:* libdragon's toolchain script patches GCC's driver specs so `-march=vr4300` implies `-mfix4300` (bare-metal target only) | libdragon `tools/build-toolchain.sh` |

## 5. System architecture

### 5.1 Boot chain

```
Power on
  -> PIF boot ROM
  -> libdragon IPL3 (open source, in ROM header area)
       initialises RDRAM, loads loader ELF into KSEG0 low memory
  -> n64boot (this project, libdragon application)
       checks 8 MiB, reads payload directory,
       PI-DMAs kernel PT_LOAD segments to p_paddr, zero-fills BSS,
       flushes caches, disables interrupts, jumps to e_entry with argv
  -> Linux (mainline + this project's patches)
       mounts squashfs root from n64cart window on cartridge ROM
  -> BusyBox init -> shell on simplefb console
```

Loading the ROM from SD into flashcart SDRAM is the flashcart menu's job. "Boot from SD" in this project means only that the user copies the ROM to the SD card.

### 5.2 ROM layout

All offsets are cartridge offsets (physical PI address = 0x10000000 + offset). Payloads are aligned to 64 KiB.

| Offset | Contents | Producer |
|---|---|---|
| 0x000000 | ROM header + libdragon IPL3 | libdragon `n64tool` / `n64elfcompress` toolchain |
| after IPL3 | `n64boot.elf` (may be compressed per libdragon IPL3 support) | libdragon build |
| 0x100000 | Payload directory (one 4 KiB block, section 6.3) | `tools/mkrom.py` |
| 0x110000 (aligned) | Kernel ELF (`vmlinux.32`) | kernel build |
| next 64 KiB boundary | squashfs root image | Buildroot |
| end | padding to a power-of-two ROM size, max 64 MiB | `tools/mkrom.py` |

The payload directory replaces the baseline's practice of storing sizes in the 4 bytes below a hard-coded kernel offset, which the research found to be inconsistent (a 4 KiB mismatch between the Makefile and `main.c`).

### 5.3 Physical memory map at kernel entry

| Physical range | Use |
|---|---|
| 0x00000000 - 0x000003FF | libdragon exception vectors (overwritten by kernel) |
| 0x00000400 - 0x00100FFF | n64boot text, data, BSS and heap; argv array and strings live in `.data` here (see risk R4) |
| 0x00101000 - kernel end | Kernel image (destination of PT_LOAD segments) |
| kernel end - 0x007EFFFF | Free; must contain nothing the kernel needs except what the kernel itself allocates |
| 0x007F0000 - 0x007FFFFF | n64boot stack (libdragon places it at the top of RDRAM); dead once the kernel runs |

**Invariant L1:** At the moment of the jump, no loader data the kernel reads (argv array and strings) may lie in [0x00101000, kernel_end). The loader asserts this.

**Invariant L2:** The loader's highest heap address (`sbrk(0)` or equivalent after all allocations, including anything from `sbrk_top()`) must lie below 0x00101000, and its stack region [memsize - 64 KiB, memsize) must lie above kernel_end, during segment copying. The loader asserts this before the first DMA and halts with a clear message otherwise.

## 6. Components

### 6.1 Toolchains (`toolchains/`)

Two toolchains, both built by script and pinned in `versions.lock`:

1. **libdragon bare-metal toolchain** (`mips64-elf`, GCC 16.2, newlib, `--with-arch=vr4300`, `-mabi=o64`). Used only for `n64boot`. Built from libdragon's `tools/build-toolchain.sh` at the pinned commit. Because upstream is archived, the libdragon tree is vendored as a git submodule pointing at a project-controlled mirror (decision D1).
2. **Linux toolchain** (`mips64-buildroot-linux-musl`, N32 default ABI) built by Buildroot. Used for the kernel and all userland.

**Hard requirement: generated code must be MIPS III only.** The VR4300 does not implement MIPS IV or MIPS32/64 Release 1+ instructions (for example `movn`/`movz`, `pref`, `madd`). A generic Buildroot MIPS64 target would emit them. Buildroot has no such variant, so `rootfs/buildroot-patches/` adds `BR2_mips_vr4300` (GCC configured `--with-arch=vr4300`), and a GCC patch in `rootfs/patches/gcc/16.2.0/` adds libdragon's driver spec to the MIPS base specs so `-march=vr4300` implies `-mfix4300` for everything that compiler builds, including libgcc and musl. CI must disassemble every userland binary and the kernel and fail on any non-MIPS III opcode (`tools/check-isa.py`).

### 6.2 Loader: `n64boot` (`loader/`)

A new libdragon application, GPL-3.0-or-later (D2). It is written from the behaviour described here; code from clbr/n64bootloader (GPL-3.0) is licence-compatible and may be adapted if needed, with the origin recorded in the commit message.

Responsibilities, in order:

1. Initialise only what is needed: interrupts, PI DMA, and a text console for errors. Prefer libdragon's debug console or a minimal framebuffer text output; any framebuffer must be allocated before step 4 and checked against invariant L2.
2. If `get_memory_size() != 0x800000`, display "Expansion Pak required" and halt. `is_memory_expanded()` alone is not enough: it also accepts 0x7C0000 (iQue), and the kernel assumes exactly 8 MiB. Do not read the legacy `osMemSize` address 0xA0000318; under libdragon IPL3 the value comes from `__boot_memsize`.
3. PI-DMA the payload directory from offset 0x100000 into a loader buffer; validate magic, version and CRC32.
4. Check invariant L2 against the kernel's load range (computed from the ELF program headers, not assumed).
5. DMA the ELF header and program headers. Require: ELF32, big-endian, `EM_MIPS`, `e_entry` in KSEG0. MIPS defines no `LOAD_OFFSET`, so the generic default of 0 applies and `p_paddr` equals `p_vaddr`: both are KSEG0 addresses (0x80101000 upwards), not physical. Take the physical address as `p_paddr & 0x1FFFFFFF` and require every `PT_LOAD` to land within [0x00101000, memsize - 64 KiB). Confirmed in phase 1: one `PT_LOAD`, `p_vaddr` = `p_paddr` = 0x80101000, file size 0x2D7648, memory size 0x3152D4 (v7.3.8 with `kernel/n64.config` as of 7 December), so the image ends at 0x004162D4 physical.
6. For each `PT_LOAD`: invalidate the D-cache over the destination range, PI-DMA `p_filesz` bytes from ROM to KSEG1 alias of `p_paddr` (or KSEG0 with correct cache maintenance), zero-fill `p_memsz - p_filesz`. PI DMA requires 8-byte RDRAM alignment and 2-byte cart alignment; handle unaligned heads and tails explicitly.
7. Build argv in loader `.data`: `{"n64boot", "n64cart.start=<v>", "n64cart.size=<v>", <extra cmdline tokens from directory>}`. Use `start` = `rootfs_offset` (bytes, hex) and `size` = `rootfs_size` rounded up to 4 KiB; `n64cart` rejects sizes that are not 4 KiB multiples, so `mkrom.py` pads the image. The argv array is an array of 32-bit words, not native pointers.
8. Write back and invalidate the D-cache, invalidate the I-cache over the kernel range, disable interrupts, mask MI interrupts, and jump to `e_entry` with a0 = argc, a1 = address of the argv array (KSEG0, sign-extended to 64 bits), a2 = a3 = 0.

Build-time checks (fail the build):

- Loader `end` symbol below 0x80101000 minus a configurable heap reserve. *Corrected (phase 2):* default 0xA8000 (672 KiB), not 256 KiB. libdragon's `console_init()` alone allocates two 640x240 16-bit framebuffers (614,400 bytes) from the low heap; the stack is at the top of RAM, not in this region (section 4).
- Loader links against the pinned libdragon only: `loader/build.sh` checks the submodule commit and builds libdragon from it into the toolchain prefix.
- Loader ROM (libdragon header, IPL3 and compressed loader ELF) fits below the directory at 0x100000.
- `check-isa.py` passes on the loader ELF, with `loader/isa-allow.txt`: five instructions in libdragon's EMUX emulator extensions (`_abort`, `emux_write`, `debug_init_emulog`, `__inspector_init`), COP0 opcodes that libdragon relies on the VR4300 treating as no-ops (risk R14).

*Implementation (phase 2):* the ROM and kernel rules live in `loader/bootlogic.c`, which has no libdragon dependency. `tools/tests/test_loader_logic.py` builds it for the host and checks that it accepts and rejects exactly the ROMs `tools/romlib.py` does, and produces the same load plan and argv (including 300 random header mutations and the real `vmlinux.32`). `loader/n64boot.c` does the I/O. The steps run in the order 1, 2, 3, 5, 4, 7, 6, 8, since step 4 needs the kernel range from step 5 and a bad command line should fail before the copy. Every PI DMA is preceded by a D-cache writeback-invalidate of the destination. *Corrected (phase 3, first ares boot):* an invalidate after the DMA as well is wrong: libdragon's `data_cache_hit_invalidate` asserts 16-byte alignment (an invalidate of a partial line would discard dirty neighbours), and the kernel segment's `filesz` (0x2D7648) is not aligned, so the loader stopped in the assertion. `dma_read` waits for completion and nothing touches the destination meanwhile, so the writeback-invalidate before is sufficient. Besides the stack, L2 checks libdragon's exported heap bounds: `__heap_end` (growing up) must be below the kernel and `__heap_top` (top-of-memory allocations, growing down) above it.

Runtime diagnostics: every halt path prints a one-line reason and the failing value in hex.

*Overscan border (phase 3, R16):* holding R at power-on opens a border screen before the console starts. It shows the picture with the kernel's VI timing (so the preview sits exactly where the console will) and a grey border around a white-edged window; the C buttons choose an edge, the D-pad moves it in 2-pixel steps, Z restores the default (16,8,16,8), B cancels, Start saves and boots. Limits: left plus right at most 56 pixels (n64osk needs 264), top plus bottom at most 64. The value is saved in EEPROM block 0 (`'N' 'B'`, version 1, left, top, right, bottom, a byte making the eight sum to 0xff; the ROM header declares a 4 Kbit EEPROM) and appended to the kernel's argv as `n64_border=l,t,r,b` on every boot, after the directory's tokens so it wins. Without a saved value nothing is appended and the kernel's built-in default applies. The screen's framebuffer is placed just above the kernel's load range, which nothing uses before the copy, because closing and reopening libdragon's console fragmented the heap into the kernel range (the L2 check caught it on ares). The logic (`boot_border_*`, `boot_append_arg`) is in `bootlogic.c` with host tests in `loader/tests/bordertest.c`.

### 6.3 Payload directory format

One 4 KiB block, big-endian, at cart offset 0x100000:

```
struct n64boot_dir {          /* byte offset */
    char     magic[8];        /*  0: "N64LNXD1" */
    uint32_t version;         /*  8: 1 */
    uint32_t header_crc32;    /* 12: CRC-32 (IEEE, as zlib) of all 4096 bytes with this field zero */
    uint32_t kernel_offset;   /* 16: cart offset, 64 KiB aligned, >= 0x110000 */
    uint32_t kernel_size;     /* 20 */
    uint32_t rootfs_offset;   /* 24: cart offset, 64 KiB aligned, after the kernel */
    uint32_t rootfs_size;     /* 28 */
    uint32_t flags;           /* 32: reserved, 0 */
    char     cmdline[1024];   /* 36: extra tokens, space separated, printable ASCII, NUL-padded */
    uint8_t  reserved[3036];  /* 1060: zero */
};
```

*Phase 2:* the CRC covers the whole block (the draft's "bytes 16..4095" left the magic and version unprotected). The command line must not set `n64cart.start` or `n64cart.size`; the loader adds them as `n64cart.start=0x<rootfs_offset>` and `n64cart.size=0x<rootfs_size rounded up to 4 KiB>`, so the kernel's argv is `n64boot`, those two, then the directory tokens. `mkrom.py` also requires that the loader ROM carries a libdragon IPL3, by comparing its bytes from 0x40 with libdragon's `boot/bin/ipl3_{prod,compat,dev}.z64`. `n64tool` copies the production IPL3 verbatim and patches only header fields below 0x40, so this proves goal G2 without storing anything of Nintendo's. libdragon's IPL3 verifies no header checksum, so writing the directory into the first 1 MiB needs no CRC fix-up.

`tools/mkrom.py` writes it; `tools/inspect-rom.py` decodes and validates it. Both have unit tests.

### 6.4 Kernel (`kernel/`)

- Mainline stable at project start, recorded in `versions.lock`. Patches live in `kernel/patches/` as a quilt-style series applied by the build, each a self-contained upstreamable commit.
- Config is a fragment (`kernel/n64.config`) merged onto `tinyconfig`, not a full saved `.config`. Minimum: `MACH_NINTENDO64`, `64BIT`, `MIPS32_N32`, `N64CART`, `JOYSTICK_N64`, `SND_N64`, `FB_SIMPLE`, `FRAMEBUFFER_CONSOLE`, `SQUASHFS` (with XZ or ZSTD, decision D3), `TMPFS`, `DEVTMPFS_MOUNT`, `PRINTK`, `SLUB_TINY`, no modules. *Phase 1:* `tinyconfig` also turns off prerequisites, so the fragment adds `SHMEM` (for `TMPFS`), `MISC_FILESYSTEMS` (for `SQUASHFS`) and `SQUASHFS_EMBEDDED` (to set a one-block fragment cache). `kernel/build.sh` fails if any fragment line does not survive `olddefconfig`. *Phase 3 (first ares boot):* `tinyconfig` also turns off defaults that are only visible with `EXPERT`, which it sets: `BINFMT_SCRIPT` (`rcS` failed with "Exec format error"), `MIPS_FP_SUPPORT` (every hard-float instruction raises SIGILL; `/bin/sh` died with signal 4) and `FUTEX` (musl's locks). The fragment now sets all three; FP support adds about 118 KB of kernel (FPU emulator included). It also turns `LEGACY_PTYS` off: `TTY` defaults it on with 256 BSD pty pairs, 512 devices each with a sysfs directory and a devtmpfs inode, which was most of 3 MiB of slab and left 376 KiB available, so busybox thrashed the squashfs page cache. *First hardware boot:* `tinyconfig` also turns off `COMPAT_32BIT_TIME`. musl on N32 uses the 32-bit time system calls whenever the value fits (`nanosleep`, `rt_sigtimedwait`), so without them `sleep()` returned at once and BusyBox init spun at 100 % CPU. The fragment sets it.
- Command line built in as a fallback, overridden by the loader: `console=tty0 root=/dev/n64cart rootfstype=squashfs ro`. *Phase 1:* this needs `MIPS_CMDLINE_BUILTIN_EXTEND`, which places the built-in line first so later loader tokens win. With the default `MIPS_CMDLINE_FROM_BOOTLOADER` the built-in line is appended after the loader's and would override it (`arch/mips/kernel/setup.c`, `bootcmdline_init`). No initramfs by default: it costs RAM twice (archive plus unpacked tmpfs).
- The build emits `vmlinux.32` and a size report (`size vmlinux`, section sizes) consumed by the budget check.

### 6.5 Root filesystem (`rootfs/`)

Buildroot external tree (`BR2_EXTERNAL`) with:

- musl, BusyBox (shell, init, mount, ls, cat, dmesg, free, top, ps), statically linked unless measurement shows dynamic saves RAM (decision D4). *Phase 1:* Buildroot's default BusyBox configuration already has every applet listed; BusyBox has no evtest equivalent, so the `evtest` package is included. One Buildroot configuration (`rootfs/configs/n64_defconfig`) and output directory serve both the toolchain and the rootfs.
- squashfs image, read-only, 64 KiB blocks (the kernel's squashfs caches are sized in blocks). Writable paths (`/tmp`, `/run`, `/var`) on tmpfs with explicit size caps (default 256 KiB each), from `/etc/fstab`; `rcS` recreates the skeleton's `/var` layout on the fresh tmpfs.
- `/etc/inittab` starting a shell on `tty1` and `/etc/init.d/rcS` starting the on-screen keyboard (6.7) and printing uptime and `free` output once at boot (used by measurements). *Corrected:* the shell must not run on `console`. The kernel never makes `/dev/console` a controlling terminal (`drivers/tty/tty_io.c`), so a shell there has no job control and Ctrl-C interrupts nothing; found by the 6.7 QEMU test.

### 6.6 Build orchestration

Top-level `Makefile` with targets: `toolchains`, `loader`, `kernel`, `rootfs`, `rom`, `check`, `measure-static`, `clean`. A single `make rom` from a clean checkout produces `out/n64linux.z64`. A `Dockerfile` pins the host environment.

### 6.7 On-screen keyboard: `n64osk` (`userland/n64osk/`)

*Added at the human lead's request (7 December 2026).* The console has no keyboard, so a small static daemon turns the controller into one:

- Reads every input device named `N64 controller` (n64joy) through evdev.
- Draws a 40 x 5-row keyboard (320 x 56 pixels with the 8x8 console font) directly on `/dev/fb0`, over the console's own pixels, in whichever half of the screen does not hold the cursor. The console text buffer is never modified. Shrinking the console instead is impossible: fbcon only resizes a visible console by changing the video mode, and simplefb has none to offer (`fbcon_resize`).
- Types the selected key through a `uinput` virtual keyboard. The VT keyboard handler binds to it like a real keyboard, so Ctrl, Shift, arrows and keymaps behave normally. n64joy's own button codes are all `BTN_*` (above `BTN_MISC`), so the VT handler ignores the controller itself.
- Redraws when `/dev/vcsa` reports a console update (poll `POLLPRI`), after output settles for 30 ms or at most every 200 ms. Hiding the overlay writes the covered rows of `/dev/vcsa` back unchanged, which makes fbcon repaint them.
- Fits the framebuffer width: with a border (`n64_border=`) the keys shrink and the glyphs keep their size (`osk_fits`, `osk_render_line_w`).
- Draws with a built-in 8x8 font (`font8x8.c`: ASCII from the public-domain font8x8 by Daniel Hepper, arrows drawn for the project) and takes the console's character cell height from `/dev/vcsa` rows and the framebuffer height. *Corrected (phase 3):* reading the console's own font with `KDFONTOP` was the first design, but `KD_FONT_OP_GET` makes the kernel `kvzalloc()` its maximum font size (512 glyphs x 64 x 128, 4 MiB) whatever the request, which on the N64 ends in the OOM killer (`drivers/tty/vt/vt.c`, `con_font_get`).
- Controls: stick or D-pad move, A types, B Backspace, Start Enter, C buttons arrows, L and R hold Shift and Ctrl (on-screen Shf and Ctl keys are one-shot), Z shows or hides. While hidden only Z is acted on, so other programs can use the controller. n64joy reports stick up as positive Y, unlike the evdev convention; n64osk follows n64joy.
- Kernel requirements: `INPUT_MISC`, `INPUT_UINPUT`, `FB_DEVICE` (4,100 bytes of kernel in total). Started by `rcS` with `-b`; exits with a message if no controller is connected.
- Tests: host unit tests (`make test`) and an end-to-end test under QEMU x86-64 (`make osk-qemu-test`). The end-to-end test boots the pinned kernel source with the same console stack on a 320x240 virtual framebuffer, starts it through the project's real `inittab`, `rcS` and `fstab`, drives n64osk from a fake controller with n64joy's name and buttons, and checks typed commands, Shift, Ctrl-C, Backspace, history recall, stick navigation, hiding, and overlay placement and redraw from screenshots. It does not exercise the N64 drivers themselves.

## 7. Phase 2 kernel work

Each item is a patch series in `kernel/patches/`, written in upstream style and tested on ares before hardware.

*Phase 3:* `0001-MIPS-n64-add-n64_border.patch` (overscan border, R16) came first, ahead of this list, because displays cut off the console. It has no `Signed-off-by:`: the Developer's Certificate of Origin has to be given by the human lead, who adds the line before any upstream submission (checkpatch reports nothing else).

### 7.1 MI interrupt demultiplexer (priority 1)

Add an irq domain for the MI controller under IP2 so VI, SI, PI, AI, SP and DP become individual Linux IRQs. Convert `snd-n64` to request its AI IRQ from the domain instead of reading MI by hand. Acceptance: `/proc/interrupts` lists each RCP source separately; audio still plays.

### 7.2 Interrupt-driven `n64cart` (priority 2, depends on 7.1)

Replace the busy-wait with PI completion interrupts. Acceptance: identical data read (checksum of the squashfs via `dd`), lower CPU time during sequential reads, no regressions in boot.

### 7.3 Flashcart SD block driver (priority 3, gated on decision D5)

Read-write block driver for SummerCart64 first; 64drive and EverDrive later as separate patches behind one driver with per-cart backends. Protocol knowledge comes from libdragon's libcart **only after its licence is confirmed compatible with GPL-2.0** (risk R2). Until then, use public cart documentation only. Acceptance: mkfs, mount, write, unmount, power cycle, data intact; no corruption under a 30-minute stress loop on hardware.

### 7.4 USB early console (priority 4)

`earlycon` / console driver over the SummerCart64 USB FIFO so kernel messages are visible before simplefb is up and when the screen is unreadable. Same licence gate as 7.3. Acceptance: full boot log captured on the host from power-on.

### 7.5 VR4300 multiply erratum

Add `-mfix4300` to the N64 platform's kernel CFLAGS (patch to `arch/mips/Makefile` or `arch/mips/n64/Platform`). Acceptance: `check-isa.py` confirms no affected back-to-back multiply sequences in the kernel image.

*Note from the section 4 check:* the erratum involves a floating-point multiply followed by another multiply, `-mfix4300` only changes `mul.s`/`mul.d` code generation, and the kernel is built with `-msoft-float`. The flag therefore has no effect on kernel code and the acceptance check passes without it. The erratum matters for userland, which the Buildroot GCC patch and `check-isa.py` already cover. Whether to keep this item (as harmless documentation of intent) or drop it is for the human lead.

### 7.6 Upstream housekeeping

`arch/mips/configs/n64_defconfig` and a MAINTAINERS entry for the N64 platform files (decision D6: who is listed).

## 8. Optional: IPL3 direct boot

Removes `n64boot` entirely by appending `vmlinux.32` directly after IPL3. Requires a platform patch so the kernel ignores or translates IPL3's register parameters and uses the built-in command line with fixed `n64cart` offsets. Investigate only after phase 4. Blocking questions to answer first, by reading libdragon `boot/` source:

- Does IPL3 load to `p_paddr` or `p_vaddr`? *Answered:* `p_vaddr` (low 32 bits) for uncompressed segments; `p_paddr` is used only as the decompression destination.
- Does any IPL3 RDRAM-resident code or data overlap 0x00101000 upwards? *Partly answered:* IPL3 reserves the last 64 KiB of RDRAM; r9 also stores entropy in "low RDRAM", location still to be checked.
- Does IPL3 accept the 64-bit-kernel-in-ELF32 container? *Answered for the container:* ELF32 and ELF64 are both accepted.

## 9. Phases and acceptance criteria

Claude Code works through phases in order and does not start a phase until the previous phase's acceptance criteria are met or the human lead waives them.

| Phase | Deliverable | Acceptance |
|---|---|---|
| 0 | Repository skeleton, `versions.lock`, Dockerfile, both toolchains build | `make toolchains` succeeds from clean in Docker; `check-isa.py` has tests passing |
| 1 | Kernel and rootfs build with no project patches | `vmlinux.32` and `rootfs.squashfs` produced; ISA check passes on both |
| 2 | `n64boot`, payload directory, `mkrom.py`, `inspect-rom.py` | ROM builds; inspector validates; unit tests pass; loader build-time checks enforced |
| 3 | First boot | Shell prompt on ares; human confirms on hardware; boot log saved to `docs/logs/` |
| 4 | Measurements and footprint reduction | `docs/measurements.md` filled (section 11); G5 met or shortfall explained |
| 5 | MI demux, interrupt-driven `n64cart`, `-mfix4300` | Section 7 criteria; no regression in measurements |
| 6 | SD block driver, USB console | Section 7 criteria; gated on D5 |
| 7 | Upstream preparation | Patches `checkpatch.pl --strict` clean; defconfig; cover letter draft in `docs/upstream/` |
| 8 (optional) | IPL3 direct boot | Section 8 questions answered in writing, then boots |

## 10. Licensing rules

- Project code (loader, `userland/`, `tools/`, build scripts, Makefiles, configuration fragments and the root filesystem overlay): GPL-3.0-or-later (D2, D8), per the top-level `LICENSE`. Each file carries `SPDX-License-Identifier: GPL-3.0-or-later` and `Copyright (C) 2026 Amanda Hariette Scott`.
- Kernel patches: GPL-2.0 only, with `SPDX-License-Identifier` headers. They are the exception to the top-level `LICENSE`.
- Patches to Buildroot and to Buildroot packages (`rootfs/buildroot-patches/`, `rootfs/patches/`) follow the licence of the code they patch.
- libdragon's own code: Unlicense. May be adapted into kernel code; record the origin file in the commit message.
- libdragon-vendored FatFs: BSD-style; not needed in-kernel, do not port.
- libdragon-vendored libcart: **licence unconfirmed. Do not copy or closely adapt any of it until D5 is resolved.**
- clbr/n64bootloader: GPL-3.0. May be adapted into the loader (GPL-3.0-or-later since D2); record the origin in the commit message. Not into kernel patches.
- No Nintendo IPL3, CIC data or proprietary boot code may be committed or embedded in built ROMs.

## 11. Testing and measurement

### Automated (Claude Code runs these)

- Unit tests for `mkrom.py` and `inspect-rom.py` (directory round-trip, CRC, alignment, overlap detection), and the C-versus-Python loader logic cross-check (6.2).
- `check-isa.py` over kernel and every ELF in the rootfs.
- Static budget check (`make measure-static`): kernel text+data+bss, squashfs size, framebuffer and ALSA allocations, compared against the table below; fails if the projected free RAM falls below the threshold.
- `checkpatch.pl` over every kernel patch.

### Emulator and hardware (human-in-the-loop)

*Phase 3:* ares runs headless in the development sandbox (built from source; `tools/ares/`: Xvfb, the controller mapped to the X keyboard and driven through n64osk with the QEMU test's planner, and the kernel log read through ares's gdb server). It found the first four boot failures before any hardware test. It is still an emulator (R9).

Claude Code is unlikely to be able to touch hardware. When a phase needs a boot test, Claude Code produces the ROM, states exactly what to run and what output to capture (screen photo or USB log, `free`, `cat /proc/meminfo`, `dmesg`, boot time from power-on to prompt), then stops and waits for the human to paste results. If a headless emulator is available in the environment, use it and say so.

### Memory budget (targets; replace estimates with measurements in phase 4)

| Region | Baseline estimate | Target |
|---|---|---|
| Total RDRAM | 8,388,608 B | - |
| Below kernel load address | 1,052,672 B | Confirm whether returned to the buddy allocator; reclaim if not |
| Kernel text, data, BSS | 1-2 MiB (unmeasured). *Phase 1, measured:* 3,189,280 B (text 2,076,220, data 891,152, BSS 221,908), part of it `__init` and freed after boot; built with the stand-in toolchain noted in `docs/measurements.md` | Measure, then reduce by config trimming |
| simplefb framebuffer | 153,663 B requested, probably 262,144 B allocated | Allocate from memblock at exact size |
| ALSA buffer | up to 32,768 B | Unchanged |
| Free at shell prompt (`MemAvailable`) | unknown | Baseline + 1 MiB (G5) |

`docs/measurements.md` records, per build: kernel version, config hash, `size vmlinux`, `MemTotal`, `MemFree`, `MemAvailable` at prompt, slab total, boot time on hardware and on ares.

## 12. Risks

| ID | Risk | Mitigation |
|---|---|---|
| R1 | No public evidence of a 6.x or 7.x kernel booting on real N64 hardware; mainline platform may have bit-rotted | Phase 3 before any new feature work; bisect against 5.12 if it fails. *Phase 1:* v7.3.8 builds unpatched with `kernel/n64.config`; boot untested |
| R2 | libcart licence unknown | Gate 7.3 and 7.4 on D5; clean-room from public docs if incompatible |
| R3 | libdragon upstream archived; toolchain prebuilds and Docker image may disappear | Vendor pinned commit; build toolchain from source in our Dockerfile |
| R4 | Kernel may reclaim or overwrite low memory holding argv before parsing it | *Largely resolved:* `prom_init()` copies the strings into `arcs_cmdline` before memory setup, so argv only has to survive until then. Confirm on first boot (phase 3) |
| R5 | Loader heap or framebuffer overlaps kernel destination | Invariant L2 enforced at runtime and build time |
| R6 | OOM at boot or under light use | Phase 4 footprint work; tmpfs caps; no initramfs; `SLUB_TINY`; evaluate 32-bit kernel + o32 (D7) |
| R7 | MIPS IV or R1+ instructions sneak into binaries | `check-isa.py` in CI |
| R8 | N64 platform removed from mainline for lack of a maintainer | Phase 7 MAINTAINERS entry; keep patches rebased on latest stable |
| R9 | Only ares is known to run the port | Treat hardware as the reference; record emulator differences |
| R10 | `SLUB_TINY` may become a `slab_tiny` boot option (RFC, Sept 2026) | Re-check config at each kernel bump |
| R11 | musl reads the thread pointer with `rdhwr $3, $29`, which the VR4300 lacks, so every TLS access traps into kernel emulation | `check-isa.py` reports these as warnings; measure the cost in phase 4 before deciding whether a musl change is worth it |
| R12 | The kernel contains 310 non-MIPS III instructions in generic code for CPU features the VR4300 lacks (DSP, MT, MSA, XPA, MIPS32 CP0 select registers, WAIT). Reached only after runtime CPU probing finds the feature, which it does not for `CPU_R4300` | Phase 1 allows them by function and category in `kernel/isa-allow.txt`. Experiment: a `mach-n64/cpu-feature-overrides.h` declaring the features absent removes 213 of them and 94 KB of kernel; candidate kernel patch for phase 4 or 5 |
| R13 | No keyboard driver is configured and the controller is not a keyboard, so the shell on the framebuffer console accepts no input | *Addressed* by the on-screen keyboard (6.7); confirmed on hardware (18 Dec 2026) |
| R14 | libdragon's EMUX emulator extensions (COP0 opcodes, present in every libdragon ROM) assume the VR4300 ignores them; the loader executes the detection opcode in `debug_init` and `__inspector_init` | Allowed by function in `loader/isa-allow.txt`; phase 3 confirms on hardware (the loader prints past `debug_init`). If it faults, drop `DEBUG_FEATURE_LOG_EMU` *Confirmed harmless on hardware (18 Dec 2026).* |
| R15 | Memory at the shell prompt is tight: on ares with the smoke-test rootfs, `MemAvailable` 1,528 KiB, slab 1,784 KiB, and `rcS` took about 7 s (kernel to `init` 1.2 s), which looks like squashfs page cache thrashing. The printk buffer alone is 576 KiB (`LOG_BUF_SHIFT=17`: 128 KiB text plus 448 KiB metadata) | Phase 4: measure and trim (log buffer, slab, kernel stacks, D3 compressor); see `docs/logs/2026-12-07-ares-smoke/` |
| R16 | The 320x240 console uses the whole VI frame, and displays overscan it. *Confirmed on hardware (18 Dec 2026):* a TV cuts about half of the first column; a monitor cuts about one and a half columns on the left and the top character row | *Addressed* by kernel patch 0001 (`n64_border=`): the framebuffer given to simplefb is a window inside the displayed frame with a black border. The built-in command line sets 16,8,16,8 (288x224, 36x28 characters); the loader's tokens override it. n64osk shrinks its keys to the narrower framebuffer (down to about 262 px). Adjustable with the controller at boot (hold R; 6.2), saved in cartridge EEPROM. Fixed while Linux runs: simplefb cannot change geometry |

## 13. Open decisions (human lead)

| ID | Decision | Default if undecided |
|---|---|---|
| D1 | Where to mirror the archived libdragon tree | Project-owned git mirror of `preview` at 39d0d609 |
| D2 | Loader licence. *Resolved (7 Dec 2026):* GPL-3.0-or-later | - |
| D3 | squashfs compressor | XZ (smaller image; revisit if decompression memory is a problem) |
| D4 | Static or dynamic userland linking | Static, revisit after phase 4 |
| D5 | libcart licence outcome and SD/USB driver sourcing. *Evidence (6 Dec 2026):* upstream github.com/devwizard64/libcart (commit 82b0278b) carries a permissive licence, "Copyright (C) 2022 - 2023 devwizard", MIT wording without the notice-retention clause (MIT No Attribution), which is GPL-2.0 compatible. libdragon's vendored `src/libcart/cart.c` has no licence header and says it was adapted from upstream | Block 7.3 and 7.4 until resolved |
| D6 | Name for MAINTAINERS entry | Ask before phase 7 |
| D7 | Keep 64-bit kernel + N32, or switch to 32-bit kernel + o32 to save RAM | Keep 64-bit/N32 (known working); measure 32-bit/o32 in phase 4 |
| D8 | Licence for project-written code outside the loader and kernel patches: `userland/` (n64osk), `tools/`, build scripts. *Resolved (7 Dec 2026):* GPL-3.0-or-later; kernel patches stay GPL-2.0-only | - |

## 14. Repository layout

```
.
├── DESIGN.md
├── CLAUDE.md               # short working rules for Claude Code (section 15)
├── versions.lock
├── Dockerfile
├── Makefile
├── toolchains/
├── third_party/libdragon/  # submodule, pinned
├── loader/                 # n64boot
├── kernel/
│   ├── n64.config
│   └── patches/
├── rootfs/                 # BR2_EXTERNAL tree (package/n64osk builds userland/n64osk)
├── userland/
│   └── n64osk/             # on-screen keyboard (6.7)
├── tools/
│   ├── mkrom.py
│   ├── inspect-rom.py
│   ├── check-isa.py
│   └── tests/
├── docs/
│   ├── measurements.md
│   ├── logs/
│   └── upstream/
└── out/                    # build output, git-ignored
```

## 15. Working rules for Claude Code

- Read the relevant kernel and libdragon source before relying on any fact in section 4; if a fact is wrong, update this document in the same change.
- Never link libdragon into the kernel or userland (section 2).
- Respect the licence gates in section 10; when unsure, stop and ask.
- Keep kernel changes as small, separately reviewable patches with upstream-style commit messages.
- Do not add features outside the current phase without asking.
- Never commit built ROMs, Nintendo boot code or anything from a retail cartridge.
- When a step needs an emulator run or hardware, stop and hand over with precise instructions (section 11).
- Documentation and comments use UK English and plain hyphens, not em-dashes.
