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
 *
 * Holding R at power-on opens the overscan border screen (DESIGN.md 6.2,
 * R16). The border is saved in the cartridge's EEPROM and passed to the
 * kernel as n64_border= on every boot.
 */
/* Only the libdragon headers used (libdragon.h pulls in the graphics
 * headers, which do not build cleanly with -Wextra). */

/*
          _       _        _          _                  _                _                    _             _        
        /\ \     /\ \     /\_\       /\ \               /\ \             /\ \     _           /\ \          / /\      
       /  \ \    \ \ \   / / /      /  \ \____         /  \ \           /  \ \   /\_\         \ \ \        / /  \     
      / /\ \ \    \ \ \_/ / /      / /\ \_____\       / /\ \ \         / /\ \ \_/ / /         /\ \_\      / / /\ \__  
     / / /\ \ \    \ \___/ /      / / /\/___  /      / / /\ \ \       / / /\ \___/ /         / /\/_/     / / /\ \___\ 
    / / /  \ \_\    \ \ \_/      / / /   / / /      / / /  \ \_\     / / /  \/____/         / / /        \ \ \ \/___/ 
   / / /    \/_/     \ \ \      / / /   / / /      / / /   / / /    / / /    / / /         / / /          \ \ \       
  / / /               \ \ \    / / /   / / /      / / /   / / /    / / /    / / /         / / /       _    \ \ \      
 / / /________         \ \ \   \ \ \__/ / /      / / /___/ / /    / / /    / / /      ___/ / /__     /_/\__/ / /      
/ / /_________\         \ \_\   \ \___\/ /      / / /____\/ /    / / /    / / /      /\__\/_/___\    \ \/___/ /       
\/____________/          \/_/    \/_____/       \/_________/     \/_/     \/_/       \/_________/     \_____\/        
                                                                                                                      
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@BBB@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@.    @@@@@BBBBB@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@,.  _@@@@@           "=@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@                "+@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@                    '4@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@B@@@@@@@@@@@@@@@@@@@@@@@@                       "B@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@"      9@@@@@@@@B.     'B@@@@@@@ga____.               %@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@         9@@@@@@@.       .@@@@@@@@@@@@@@g__              %@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@         @@@@@@@@.       .@@@@@@@@@@@@@@@@@@@_,            0@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@_    . j@@@@@@@@g_.    _@@@@@@@@@@@@@@@@@@@@@@g_.          '@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@_           @@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@           @@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@a          @@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@'  _.   %@@@@@@@@@@@@@P'""""`@@@@@@@@g.        .@@@@@@@@@@@
[@@@@@@@@@@@@@F      B@@@@@@F .+@@@@_.  B@@@@@@@@@@@|      @@@@@@@@@A.         @@@@@@@@@@
[@@"   \@@@@@         @@@@@@  !@@@@@@;  .@@@T.---- Vg_.   j@'----..B@j         [@@@@@@@@@
[@@.   ,@@@@@         &@@@@B   B@@@@P   .@@@||      @@|   @@|     [|@@,         @@@@@@@@@
[@@@@@@@@@@@@@,      j@@@@@@,          .J@@@||      @@|   @@|     [|@@]         @@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@g_       _@@@@@||      --    --      [|@@@         [@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@ggggg@@@@@@@||     ___'   ___     [|@@@         [@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@||      --.   --,     [|@@@         [@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@P"     "%@@@@@||      @@|   @@|     [|@@@         [@@@@@@@@
[@@@@@@@@@@@@@N     "@@@@@@@F   ...    '@@@@||      @@|   @@|     [|@@@         @@@@@@@@@
[@@"   \@@@@@"        @@@@@@  .g@@@@_.  .@@@1.===== P.    "@L.====='@@)         @@@@@@@@@
[@@.    @@@@@         [@@@@B  !@@@@@@!  '@@@@@@@@@@@|      @@@@@@@@@@P         ,@@@@@@@@@
[@@@ggg@@@@@@B       _@@@@@@   0@@@@f   !@@@@@@@@@@@ggggggg@@@@@@@@@@          @@@@@@@@@@
[@@@@@@@@@@@@@@@~~~J@@@@@@@@@_         A@@@@@@@@@@@@@@@@@@@@@@@@@@@@"         j@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@g~~~~~@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@          _@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@N          _@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@W"         .+@@@@@@@@@@@@@
[@@@@@@@@@@@@@W"'  "4@@@@@@@@@@P"   "4@@@@@@@@@@@@@@@@@@@@@@@P"          .g@@@@@@@@@@@@@@
[@@@@@@@@@@@@?        @@@@@@@@'       '@@@@@@@@@@@@@@@@@@@@"            ,@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@         [@@@@@@B.       .@@@@@@@@@@@@@@@@P"            ..g@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@B        @@@@@@@@_       J@@@@@@@@@@@=>'               ,g@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@~___~g@@@@@@@@@@g~___~@@@@@                        _@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@                    ._/@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@                 __g@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@P"""9@@@@@           ..__@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@.    @@@@@l__-___gg@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@g___g@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
[@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
*/
/*
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⣿⡇⠛⠛⠿⡿⡟⠻⣻⣿⠛⠛⠟⠛⠛⠛⠃⠙⠛⣛
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠛⠁⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠁⠀⠀⠀⠀⣴⣶⣿⣿⣿⡏⠘⠟⠀⠀⠀⣼⣿
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⠟⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠁⠀⠀⠀⠘⢿⣿⣿⣿⡇⠠⡶⢠⠰⢸⣿⣿
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡯⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣀⡠⣀⡀⠀⠀⠀⠀⠀⠀⠀⠀⠂⠀⡙⣿⣿⢳⢰⡇⠀⠀⠈⠛⠛
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⢻⠿⠃⠀⠀⠀⠀⠀⣀⣾⣿⣿⣿⣿⣧⣈⣀⣀⣀⡀⠀⠀⠀⠀⠀⠀⠠⡱⢬⠉⠀⠈⣷⢔⠄⠀⢀⠀
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠇⠀⡘⠀⠀⠀⣠⣼⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⣄⡀⠀⠀⠀⠀⠈⡈⢁⡰⠀⠸⠀⠀⠀⣤⠀
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡟⠀⠀⣼⠀⢀⣴⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣦⣀⠀⠀⠀⠈⠐⠯⠁⠁⠀⡁⣷⣿⣿
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡷⠀⣾⡏⢀⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣦⠀⠀⠀⠀⠀⠀⠀⠀⠄⣿⣿⣿
⣿⣿⣿⣿⣿⣿⣿⣿⠟⡛⠃⠀⠀⠀⣿⣻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡆⠀⠈⠀⡀⠀⠀⠀⠀⡿⣿⣿
⣿⣿⣿⣿⣿⣿⣿⡟⣴⠒⢠⣴⣿⡆⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡇⠀⠀⠀⠀⠀⠂⠀⠀⡇⣿⣿
⢂⠀⠀⠀⠀⠀⠀⢀⡿⠀⢸⣿⣿⡇⣿⣿⣿⣯⡉⠻⠿⢿⣿⢿⣿⣿⣿⣿⣿⣿⡿⣿⣿⣿⢿⣿⣿⢟⠀⣤⣶⡆⠀⡄⠀⠀⠀⡇⣿⣿
⢸⣄⠀⠀⠀⠀⠀⠈⠃⠀⠘⠿⠿⠁⣿⣿⣿⣿⣷⣤⣄⣀⠀⠁⢸⣿⣿⠛⠋⠉⠉⢀⣀⣜⣶⣶⡧⠊⠀⢳⣿⡇⠘⣸⠀⡄⠀⠘⣿⣿
⢸⣿⣄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣽⣇⡈⠉⠉⠉⠁⠀⠠⣴⣾⣿⣿⣧⠀⠀⠈⠉⠉⠙⠛⠋⢁⡤⠀⠘⢿⠇⠀⠻⠀⡇⠀⠀⣿⣿
⣘⣿⣾⣧⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡟⣿⣿⣶⣤⣤⣶⣾⣿⣿⣿⣿⣿⣿⣷⠙⣦⣄⣀⣀⢀⢶⣾⣿⠀⠀⠀⠀⠀⠀⠀⠇⠀⠀⣻⡿
⠿⣿⣭⡙⢷⣄⠀⠀⠀⠀⠀⠀⠀⠀⠘⢻⣿⣿⣿⣿⣿⣿⣿⡿⣿⣿⣿⣿⣿⣧⣌⢿⣿⣿⣿⣿⣿⠃⠀⠀⠀⠀⠀⠀⠀⠀⠘⠐⣿⣗
⠀⠉⢻⣿⣦⣙⢿⣦⣀⡀⠀⠀⠀⠀⢠⣴⣝⠿⣟⣿⣿⣯⠙⠁⠈⠙⠛⠉⠁⠋⣿⣿⣿⣿⠿⠋⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⣛
⡀⣀⠘⣿⣿⣿⣿⣿⣿⣿⣿⣶⣶⠶⠂⣿⣿⣿⣿⣿⣿⣿⣦⣤⣤⣀⠀⠀⠀⢀⣿⣿⣿⣇⣴⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⢀⠀⢠⡄⣿
⣿⣷⣴⣿⣿⣿⣿⣿⣿⣿⣿⣿⡇⠀⠀⠈⣛⣿⣿⣿⡿⣿⣿⣿⢿⢻⣿⣻⣶⣿⣿⢿⣿⣿⡟⠀⠀⠀⠀⠤⠠⠀⠜⠀⠀⠀⠆⠤⠤⠟
⣿⣿⣿⣿⣿⣿⣿⣿⣿⠿⠛⣁⣤⠀⠀⠀⠑⠙⢻⣿⣧⣀⣉⣈⡉⠳⠃⢀⣀⠈⠀⢺⠟⠁⠀⠀⠀⠀⠀⠐⢶⠀⣄⠀⠀⠀⢰⣶⣶⣶
⣿⣿⠿⠿⠟⠛⠛⠃⣀⣀⣾⣿⣿⣆⠀⠀⠀⠀⠀⡸⣿⠎⠫⠉⡛⢷⡶⢿⠟⠀⢀⠇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠘⠀⠀⠀⢺⣿⣿⣿
⣭⣤⣶⣶⣶⣶⣖⣿⠻⣷⣝⠻⣿⣿⣷⣄⠀⠀⠀⠀⢻⣧⡀⠀⠀⠀⠀⠀⠀⠀⠊⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣀⠂⠻⢿⣿⣿
⣿⣿⣿⣿⣿⣿⣿⣬⢷⡌⠻⣦⠙⢿⣿⣿⣶⡀⠀⠀⠀⠘⢿⣷⣶⣶⠶⠶⠀⠀⠀⠀⠀⠀⠀⠀⢀⣴⣿⣷⠆⢀⣤⠉⣽⣾⢶⣄⠍⢻
⣿⣿⣿⣿⣿⣿⣿⣿⡞⢿⣄⠈⠳⣄⠙⣿⡿⣿⣶⣄⠀⠀⠀⠈⠉⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢴⣏⣿⠿⢃⣴⣿⣿⣗⢻⣿⣿⣟⡛⠀
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣾⣿⣷⣦⣄⠱⠶⣶⣤⣌⠙⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣤⣦⡿⠉⢠⣾⣿⣿⣿⢌⣇⢻⣿⣿⣿⣷
⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣶⣤⡙⠻⠿⠶⣧⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠸⡏⠁⣀⣴⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
*/

#include <console.h>
#include <debug.h>
#include <dma.h>
#include <eeprom.h>
#include <graphics.h>
#include <interrupt.h>
#include <joypad.h>
#include <mi.h>
#include <n64sys.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <surface.h>
#include <vi.h>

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

/* The console starts after the border screen, which needs the VI to
 * itself; until then messages go to the debug log only, and halt()
 * starts the console. */
static int console_up;

static void start_console(void)
{
	if (!console_up)
		console_init();
	console_up = 1;
}

static void say(const char *fmt, ...)
{
	char line[200];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	if (console_up)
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
	start_console();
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

/* --- Overscan border screen ------------------------------------------- */

/*
 * The kernel's VI settings (arch/mips/n64/init.c, ntsc_320), so that the
 * preview sits exactly where the console will: 320x240 16-bit, picture
 * from (108, 37) to (748, 511) of the 640x480 output, i.e. framebuffer
 * lines 0-236. Indices 1 (origin, set per buffer), 3 and 4 (line
 * interrupt and current line, libdragon's) are not written.
 */
static const uint32_t kernel_vi[14] = {
	/* The kernel's 0x00013212 without its dedither and divot bits, which
	 * do not move the picture and make libdragon log warnings. */
	[0] = VI_PIXEL_ADVANCE_DEFAULT | VI_AA_MODE_RESAMPLE | VI_CTRL_TYPE_16_BPP,
	[2] = VI_WIDTH_SET(BORDER_FB_W),			/* 0x140 */
	[5] = VI_BURST_SET(62, 5, 34, 57),			/* 0x03e52239 */
	[6] = VI_V_TOTAL_SET(526),				/* 0x20d */
	[7] = VI_H_TOTAL_SET(0, 773.5),				/* 0xc15 */
	[8] = VI_H_TOTAL_LEAP_SET(773.5, 773.5),		/* 0x0c150c15 */
	[9] = VI_H_VIDEO_SET(108, 748),				/* 0x006c02ec */
	[10] = VI_V_VIDEO_SET(37, 511),				/* 0x002501ff */
	[11] = VI_V_BURST_SET(14, 516),				/* 0x000e0204 */
	[12] = 0x200,						/* X scale 0.5 */
	[13] = 0x400,						/* Y scale 1.0 */
};

/* Show fb (uncached, 64-byte aligned) with the kernel's settings. */
static void border_vi(void *fb)
{
	int i;

	vi_write_begin();
	for (i = 0; i < 14; i++) {
		if (i == 3 || i == 4)
			continue;
		vi_write_masked(&VI_REGISTERS[i], 0xFFFFFFFF,
				i == 1 ? (uint32_t)PhysicalAddr(fb) : kernel_vi[i]);
	}
	vi_write_end();
}

static void text_centred(surface_t *s, const struct boot_border *b, int y,
			 const char *t)
{
	int w = BORDER_FB_W - b->side[BORDER_LEFT] - b->side[BORDER_RIGHT];

	graphics_draw_text(s, b->side[BORDER_LEFT] + (w - 8 * (int)strlen(t)) / 2, y, t);
}

static void border_draw(surface_t *s, const struct boot_border *b, int edge,
			const char *note)
{
	uint32_t grey = graphics_make_color(0x60, 0x60, 0x60, 0xff);
	uint32_t white = graphics_make_color(0xff, 0xff, 0xff, 0xff);
	uint32_t yellow = graphics_make_color(0xff, 0xd0, 0x00, 0xff);
	uint32_t black = graphics_make_color(0, 0, 0, 0xff);
	int l = b->side[BORDER_LEFT], t = b->side[BORDER_TOP];
	int w = BORDER_FB_W - l - b->side[BORDER_RIGHT];
	int h = BORDER_FB_H - t - b->side[BORDER_BOTTOM];
	int y = t + h / 2 - 40;
	char line[40];

	graphics_fill_screen(s, grey);
	graphics_draw_box(s, l, t, w, h, black);
	/* The window's edges, the chosen one thicker and yellow. */
	graphics_draw_box(s, l, t, 1, h, white);
	graphics_draw_box(s, l, t, w, 1, white);
	graphics_draw_box(s, l + w - 1, t, 1, h, white);
	graphics_draw_box(s, l, t + h - 1, w, 1, white);
	switch (edge) {
	case BORDER_LEFT:	graphics_draw_box(s, l, t, 3, h, yellow); break;
	case BORDER_TOP:	graphics_draw_box(s, l, t, w, 3, yellow); break;
	case BORDER_RIGHT:	graphics_draw_box(s, l + w - 3, t, 3, h, yellow); break;
	default:		graphics_draw_box(s, l, t + h - 3, w, 3, yellow); break;
	}

	graphics_set_color(white, black);
	text_centred(s, b, y, "Screen border");
	snprintf(line, sizeof(line), "L %u  T %u  R %u  B %u",
		 b->side[0], b->side[1], b->side[2], b->side[3]);
	text_centred(s, b, y + 16, line);
	snprintf(line, sizeof(line), "Console %d x %d", w / 8, h / 8);
	text_centred(s, b, y + 26, line);
	text_centred(s, b, y + 42, "C: choose edge");
	text_centred(s, b, y + 52, "D-pad: move it");
	text_centred(s, b, y + 62, "Z: default  B: cancel");
	text_centred(s, b, y + 72, "Start: save and boot");
	if (note)
		text_centred(s, b, y + 88, note);
}

/*
 * Let the user fit the console to the display. Returns 1 with *b set to
 * use (and save), or 0 to keep the previous setting.
 */
static int border_screen(struct boot_border *b, int have_eeprom, void *fb)
{
	struct boot_border cur = *b;
	surface_t surf;
	int edge = BORDER_LEFT, held = 0, frame = 0, dirty = 1, result;
	uint16_t prev = 0xffff;	/* ignore whatever is held on entry (R) */
	const char *note = have_eeprom ? NULL : "No EEPROM: this boot only";

	surf = surface_make(fb, FMT_RGBA16, BORDER_FB_W, BORDER_FB_H, BORDER_FB_W * 2);
	border_vi(fb);
	for (;;) {
		joypad_buttons_t p, h;
		int dx = 0, dy = 0;

		if (dirty)
			border_draw(&surf, &cur, edge, note);
		dirty = 0;
		vi_wait_vblank();
		joypad_poll();
		/* Presses from the held state, one poll per frame (libdragon's
		 * own "pressed" state lagged a frame behind "held" on ares). */
		h = joypad_get_buttons_held(JOYPAD_PORT_1);
		p.raw = h.raw & ~prev;
		prev = h.raw;
		frame++;

		if (p.start) {
			result = 1;
			break;
		}
		if (p.b) {
			result = 0;
			break;
		}
		if (p.z) {
			cur = boot_border_default;
			dirty = 1;
		}
		if (p.c_left || p.c_up || p.c_right || p.c_down) {
			edge = p.c_left ? BORDER_LEFT : p.c_up ? BORDER_TOP :
			       p.c_right ? BORDER_RIGHT : BORDER_BOTTOM;
			dirty = 1;
		}
		/* D-pad: a step per press, repeating after a third of a second. */
		if (h.d_left || h.d_right || h.d_up || h.d_down)
			held++;
		else
			held = 0;
		if (p.raw || (held > 20 && frame % 3 == 0)) {
			dx = h.d_right - h.d_left;
			dy = h.d_down - h.d_up;
		}
		if ((dx || dy) && boot_border_move(&cur, edge, dx, dy))
			dirty = 1;
	}
	if (result)
		*b = cur;
	return result;
}

/*
 * Read the saved border, offer the border screen if R is held, and return
 * 1 with *b set if a border should be passed to the kernel (0: use the
 * kernel's built-in default). fb: BORDER_FB_BYTES of uncached RAM,
 * 64-byte aligned, that nothing else uses until the kernel is copied.
 */
static int border_setup(struct boot_border *b, void *fb)
{
	uint8_t block[8];
	int have_eeprom = eeprom_present() != EEPROM_NONE;
	int saved = 0, i;

	if (have_eeprom) {
		eeprom_read(BORDER_EEPROM_BLOCK, block);
		saved = boot_border_decode(block, b) == 0;
	}
	if (!saved)
		*b = boot_border_default;

	/* The controller is polled at vblank: show a black picture with the
	 * kernel's settings and give it a few frames to answer. */
	memset(fb, 0, BORDER_FB_BYTES);
	vi_init();		/* closed again below, so display_init() starts afresh */
	vi_blank(false);
	border_vi(fb);
	joypad_init();
	for (i = 0; i < 15; i++) {
		vi_wait_vblank();
		joypad_poll();
		if (joypad_get_buttons_held(JOYPAD_PORT_1).r)
			break;
	}
	if (i == 15) {
		vi_close();
		return saved;
	}

	if (border_screen(b, have_eeprom, fb)) {
		saved = 1;
		if (have_eeprom) {
			boot_border_encode(b, block);
			eeprom_write(BORDER_EEPROM_BLOCK, block);
		}
	}
	vi_close();
	return saved;
}

int main(void)
{
	struct boot_dir d;
	struct boot_plan k;
	char err[BOOT_ERR_SIZE];
	int offsets[MAX_ARGS];
	struct boot_border border;
	int argc, i, have_border;
	uint32_t fb_phys;
	uint32_t sp = phys(__builtin_frame_address(0));

	/* 1. Only what is needed: debug log now, the console after the
	 * border screen (start_console). */
	debug_init(DEBUG_FEATURE_LOG_EMU | DEBUG_FEATURE_LOG_USB);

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
	/* Overscan border: saved, or set now with R held. The border screen's
	 * framebuffer goes just above the kernel's range, which nothing uses
	 * yet (the heap stays below the kernel, the stack and top-of-memory
	 * allocations far above), so the heap does not grow. Before step 4,
	 * so its checks see the heap as it is when the kernel is copied. */
	fb_phys = (k.phys_end + 63) & ~63u;
	if (fb_phys + BORDER_FB_BYTES > phys(__heap_top) || fb_phys + BORDER_FB_BYTES > sp - 4096)
		halt("no room for the border screen above the kernel (0x%06x)",
		     (unsigned)fb_phys);
	have_border = border_setup(&border, (void *)(uintptr_t)(KSEG1 | fb_phys));

	start_console();
	say("n64boot: N64 Linux loader\n");
	say("kernel: %u bytes at 0x%06x, loads to 0x%06x-0x%06x\n",
	    (unsigned)d.kernel_size, (unsigned)d.kernel_offset,
	    (unsigned)k.phys_start, (unsigned)k.phys_end);
	if (have_border)
		say("border: %u,%u,%u,%u\n", border.side[0], border.side[1],
		    border.side[2], border.side[3]);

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
	if (have_border) {
		char tok[40];
		int n = -1;

		/* Last, so it overrides the built-in and directory values. */
		if (boot_border_token(&border, tok, sizeof(tok)) > 0)
			n = boot_append_arg(argbuf, sizeof(argbuf), offsets, argc,
					    MAX_ARGS, tok, err);
		if (n > 0)
			argc = n;
		else
			say("border not passed: %s\n", err);
	}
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
