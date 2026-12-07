/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * n64boot - N64 Linux loader (DESIGN.md 6.2).
 *
 * A libdragon application started by libdragon's IPL3. It reads the payload
 * directory from the cartridge, copies the kernel's PT_LOAD segments to
 * their physical addresses by PI DMA, and jumps to the kernel with
 * firmware-style arguments (a0 = argc, a1 = argv as 32-bit KSEG0 words).
 * libdragon is discarded at that point (DESIGN.md section 2).
 *
 * Every failure halts with a one-line reason on screen and in the debug
 * log (emulator or flashcart USB), and the failing value in hex.
 */
/* Only the libdragon headers used (libdragon.h pulls in the graphics
 * headers, which do not build cleanly with -Wextra). */
#include <console.h>
#include <debug.h>
#include <dma.h>
#include <interrupt.h>
#include <mi.h>
#include <n64sys.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "bootlogic.h"

#define PI_ROM_BASE	0x10000000u

/* libdragon's heap bounds (src/system.c): the heap grows up from the end
 * of BSS to __heap_end; sbrk_top() allocations grow down to __heap_top. */
extern char *__heap_end, *__heap_top;
/* End of the loader image, from libdragon's n64.ld. */
extern char end[];

static uint8_t dir_block[DIR_SIZE] __attribute__((aligned(16)));
static uint8_t elf_head[ELF_HEAD_SIZE] __attribute__((aligned(16)));
static char argbuf[ARGBUF_SIZE];
static uint32_t argv_words[MAX_ARGS + 1];

static void say(const char *fmt, ...)
{
	char line[200];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	fputs(line, stdout);
	debugf("%s", line);
}

static void __attribute__((noreturn, format(printf, 1, 2))) halt(const char *fmt, ...)
{
	char msg[200];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	say("\nn64boot: error: %s\nHalted.\n", msg);
	for (;;)
		;
}

static uint32_t phys(const void *p)
{
	return (uint32_t)(uintptr_t)p & PHYS_MASK;
}

/* PI DMA from cartridge offset to RAM. Nothing of dst may be dirty in, or
 * be read stale from, the D-cache: write back and invalidate the lines first
 * (this also handles partial lines at either end, which dirty neighbours may
 * share). No invalidate afterwards: dma_read() waits for completion and
 * nothing touches dst meanwhile, and a hit-invalidate would discard dirty
 * neighbours on a partial line (libdragon asserts 16-byte alignment for it;
 * a kernel segment's filesz need not be aligned). */
static void rom_read(void *dst, uint32_t cart_offset, uint32_t len)
{
	data_cache_hit_writeback_invalidate(dst, len);
	dma_read(dst, PI_ROM_BASE + cart_offset, len);
}

static void __attribute__((noreturn)) jump_to_kernel(uint32_t entry, int argc,
						     const uint32_t *argv)
{
	/* 32-bit values, sign-extended in the 64-bit registers as the
	 * kernel's fw_init_cmdline() expects (a1 >= CKSEG0). */
	register int32_t a0 __asm__("$4") = argc;
	register int32_t a1 __asm__("$5") = (int32_t)(uintptr_t)argv;
	register int32_t a2 __asm__("$6") = 0;	/* envp */
	register int32_t a3 __asm__("$7") = 0;

	__asm__ volatile(".set push\n\t.set noreorder\n\t"
			 "jr %0\n\tnop\n\t.set pop"
			 : : "r"((int32_t)entry), "r"(a0), "r"(a1), "r"(a2), "r"(a3)
			 : "memory");
	__builtin_unreachable();
}

int main(void)
{
	struct boot_dir d;
	struct boot_plan k;
	char err[BOOT_ERR_SIZE];
	int offsets[MAX_ARGS];
	int argc, i;
	uint32_t sp = phys(__builtin_frame_address(0));

	/* 1. Only what is needed: console for messages, debug log. */
	console_init();
	debug_init(DEBUG_FEATURE_LOG_EMU | DEBUG_FEATURE_LOG_USB);
	say("n64boot: N64 Linux loader\n");

	/* 2. The kernel assumes exactly 8 MiB (arch/mips/n64/init.c).
	 * is_memory_expanded() would also accept the iQue's 0x7C0000. */
	if ((uint32_t)get_memory_size() != RAM_SIZE)
		halt("Expansion Pak required (memory size 0x%x)",
		     (unsigned)get_memory_size());

	/* 3. Payload directory. */
	rom_read(dir_block, DIR_OFFSET, DIR_SIZE);
	if (boot_dir_parse(dir_block, &d, err))
		halt("%s", err);

	/* 5 (before 4, which needs the kernel range). Kernel ELF headers. */
	rom_read(elf_head, d.kernel_offset,
		 d.kernel_size < ELF_HEAD_SIZE ? d.kernel_size : ELF_HEAD_SIZE);
	if (boot_elf_plan(elf_head, d.kernel_size < ELF_HEAD_SIZE ? d.kernel_size : ELF_HEAD_SIZE,
			  d.kernel_size, &k, err))
		halt("%s", err);
	say("kernel: %u bytes at 0x%06x, loads to 0x%06x-0x%06x\n",
	    (unsigned)d.kernel_size, (unsigned)d.kernel_offset,
	    (unsigned)k.phys_start, (unsigned)k.phys_end);

	/* 4. Invariant L2: nothing of the loader may sit in the kernel's
	 * load range while it is copied. */
	if (phys(end) > k.phys_start)
		halt("loader image ends at 0x%06x, inside the kernel range",
		     (unsigned)phys(end));
	if (phys(__heap_end) > k.phys_start)
		halt("loader heap ends at 0x%06x, inside the kernel range (from 0x%06x)",
		     (unsigned)phys(__heap_end), (unsigned)k.phys_start);
	if (phys(__heap_top) < k.phys_end)
		halt("top-of-memory allocations start at 0x%06x, inside the kernel range "
		     "(to 0x%06x)", (unsigned)phys(__heap_top), (unsigned)k.phys_end);
	if (sp < k.phys_end)
		halt("stack at 0x%06x is inside the kernel range (to 0x%06x)",
		     (unsigned)sp, (unsigned)k.phys_end);

	/* 7 (before 6, so a bad command line fails before the copy). */
	argc = boot_build_args(&d, argbuf, sizeof(argbuf), offsets, MAX_ARGS, err);
	if (argc < 0)
		halt("%s", err);
	for (i = 0; i < argc; i++)
		argv_words[i] = (uint32_t)(uintptr_t)(argbuf + offsets[i]);
	argv_words[argc] = 0;
	/* Invariant L1: the kernel reads these after the jump. */
	if (phys(argbuf) + sizeof(argbuf) > k.phys_start ||
	    phys(argv_words) + sizeof(argv_words) > k.phys_start)
		halt("argument buffers at 0x%06x/0x%06x overlap the kernel range",
		     (unsigned)phys(argbuf), (unsigned)phys(argv_words));
	say("cmdline:");
	for (i = 1; i < argc; i++)
		say(" %s", argbuf + offsets[i]);
	say("\n");

	/* 6. Copy the segments and clear their BSS. */
	for (i = 0; i < k.nseg; i++) {
		const struct boot_seg *s = &k.seg[i];
		uint8_t *dst = (uint8_t *)(uintptr_t)(KSEG0 | s->phys);

		if (s->filesz)
			rom_read(dst, d.kernel_offset + s->offset, s->filesz);
		memset(dst + s->filesz, 0, s->memsz - s->filesz);
	}
	say("starting kernel at 0x%08x\n", (unsigned)k.entry);

	/* 8. Hand over: blank the display (the kernel programs the VI
	 * itself), make RAM coherent, then no interrupts of any kind. */
	console_close();
	data_cache_writeback_invalidate_all();
	inst_cache_invalidate_all();
	disable_interrupts();
	*MI_MASK = MI_WMASK_CLR_SP | MI_WMASK_CLR_SI | MI_WMASK_CLR_AI |
		   MI_WMASK_CLR_VI | MI_WMASK_CLR_PI | MI_WMASK_CLR_DP;
	jump_to_kernel(k.entry, argc, argv_words);
}
