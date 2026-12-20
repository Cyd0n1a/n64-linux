/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * bootlogic.c - n64boot's ROM and kernel checks (see bootlogic.h).
 * Messages match tools/romlib.py where the rules are shared.
 */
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
#include "bootlogic.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
	       (uint32_t)p[2] << 8 | p[3];
}

static uint16_t be16(const uint8_t *p)
{
	return (uint16_t)(p[0] << 8 | p[1]);
}

static int fail(char *err, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(err, BOOT_ERR_SIZE, fmt, ap);
	va_end(ap);
	return -1;
}

uint32_t boot_dir_crc(const uint8_t *block)
{
	uint32_t crc = 0xFFFFFFFFu;
	size_t i;
	int b;

	for (i = 0; i < DIR_SIZE; i++) {
		uint8_t byte = (i >= DIR_CRC_OFFSET && i < DIR_CRC_OFFSET + 4) ? 0 : block[i];

		crc ^= byte;
		for (b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1));
	}
	return ~crc;
}

static int printable(char c)
{
	return c >= 0x20 && c < 0x7F;
}

int boot_dir_parse(const uint8_t *block, struct boot_dir *d, char *err)
{
	const char *cmd = (const char *)block + DIR_CMDLINE_OFFSET;
	uint32_t crc, version;
	size_t len, i;
	uint32_t kernel_end;

	if (memcmp(block, "N64LNXD1", 8) != 0)
		return fail(err, "bad directory magic");
	version = be32(block + 8);
	if (version != DIR_VERSION)
		return fail(err, "unsupported directory version %u", (unsigned)version);
	crc = be32(block + DIR_CRC_OFFSET);
	if (crc != boot_dir_crc(block))
		return fail(err, "directory CRC mismatch: stored 0x%08x, computed 0x%08x",
			    (unsigned)crc, (unsigned)boot_dir_crc(block));

	d->kernel_offset = be32(block + 16);
	d->kernel_size = be32(block + 20);
	d->rootfs_offset = be32(block + 24);
	d->rootfs_size = be32(block + 28);
	d->flags = be32(block + 32);

	len = strnlen(cmd, DIR_CMDLINE_SIZE);
	if (len == DIR_CMDLINE_SIZE)
		return fail(err, "cmdline is not NUL-terminated");
	for (i = len; i < DIR_CMDLINE_SIZE; i++)
		if (cmd[i])
			return fail(err, "bytes after the cmdline terminator are not zero");
	for (i = DIR_CMDLINE_OFFSET + DIR_CMDLINE_SIZE; i < DIR_SIZE; i++)
		if (block[i])
			return fail(err, "reserved bytes are not zero");
	for (i = 0; i < len; i++)
		if (!printable(cmd[i]))
			return fail(err, "cmdline must be printable ASCII");
	memcpy(d->cmdline, cmd, len + 1);

	if (d->flags)
		return fail(err, "directory flags 0x%x set (reserved, must be 0)",
			    (unsigned)d->flags);
	if (d->kernel_offset % PAYLOAD_ALIGN)
		return fail(err, "kernel offset 0x%x is not 64 KiB aligned",
			    (unsigned)d->kernel_offset);
	if (d->rootfs_offset % PAYLOAD_ALIGN)
		return fail(err, "rootfs offset 0x%x is not 64 KiB aligned",
			    (unsigned)d->rootfs_offset);
	if (!d->kernel_size)
		return fail(err, "kernel size is zero");
	if (!d->rootfs_size)
		return fail(err, "rootfs size is zero");
	if (d->kernel_offset < KERNEL_MIN_OFFSET)
		return fail(err, "kernel offset 0x%x overlaps the loader or directory",
			    (unsigned)d->kernel_offset);
	kernel_end = d->kernel_offset + d->kernel_size;
	if (kernel_end < d->kernel_offset || d->rootfs_offset < kernel_end)
		return fail(err, "rootfs at 0x%x overlaps the kernel (ends 0x%x)",
			    (unsigned)d->rootfs_offset, (unsigned)kernel_end);

	/* The loader sets the n64cart window itself. */
	for (i = 0; i < len; i++) {
		if ((i == 0 || cmd[i - 1] == ' ') &&
		    (strncmp(cmd + i, "n64cart.start=", 14) == 0 ||
		     strncmp(cmd + i, "n64cart.size=", 13) == 0))
			return fail(err, "cmdline must not set n64cart.start or n64cart.size");
	}
	return 0;
}

int boot_elf_plan(const uint8_t *head, size_t head_len, uint32_t kernel_size,
		  struct boot_plan *k, char *err)
{
	uint32_t phoff, entry;
	uint16_t etype, machine, phentsize, phnum;
	int i, j;

	if (head_len < 52 || kernel_size < 52 || memcmp(head, "\177ELF", 4) != 0)
		return fail(err, "kernel is not an ELF file");
	if (head[4] != 1)
		return fail(err, "kernel ELF is not ELF32 (use vmlinux.32)");
	if (head[5] != 2)
		return fail(err, "kernel ELF is not big-endian");
	etype = be16(head + 16);
	machine = be16(head + 18);
	entry = be32(head + 24);
	phoff = be32(head + 28);
	phentsize = be16(head + 42);
	phnum = be16(head + 44);
	if (machine != 8)
		return fail(err, "kernel ELF machine %u is not MIPS", machine);
	if (etype != 2)
		return fail(err, "kernel ELF type %u is not ET_EXEC", etype);
	if (entry < KSEG0 || entry >= KSEG1)
		return fail(err, "entry point 0x%08x is not in KSEG0", (unsigned)entry);
	if (phentsize != 32 || (uint64_t)phoff + phnum * 32u > kernel_size)
		return fail(err, "kernel ELF program header table is invalid");
	if ((uint64_t)phoff + phnum * 32u > ELF_HEAD_SIZE || phoff + phnum * 32u > head_len)
		return fail(err, "kernel ELF program headers end past the first %u bytes",
			    ELF_HEAD_SIZE);

	memset(k, 0, sizeof(*k));
	k->entry = entry;
	for (i = 0; i < phnum; i++) {
		const uint8_t *ph = head + phoff + i * 32;
		struct boot_seg s;

		if (be32(ph) != 1 || be32(ph + 20) == 0)	/* PT_LOAD, memsz */
			continue;
		if (k->nseg == MAX_SEGMENTS)
			return fail(err, "kernel ELF has more than %d PT_LOAD segments",
				    MAX_SEGMENTS);
		s.offset = be32(ph + 4);
		s.vaddr = be32(ph + 8);
		s.phys = be32(ph + 12) & PHYS_MASK;
		s.filesz = be32(ph + 16);
		s.memsz = be32(ph + 20);
		if (be32(ph + 12) < KSEG0 || be32(ph + 12) >= KSEG1)
			return fail(err, "PT_LOAD %d p_paddr 0x%08x is not a KSEG0 address",
				    k->nseg + 1, (unsigned)be32(ph + 12));
		if (s.filesz > s.memsz)
			return fail(err, "PT_LOAD %d file size exceeds memory size", k->nseg + 1);
		if ((uint64_t)s.offset + s.filesz > kernel_size)
			return fail(err, "PT_LOAD %d extends past the end of the file", k->nseg + 1);
		if (s.phys < KERNEL_PHYS_MIN || (uint64_t)s.phys + s.memsz > KERNEL_PHYS_MAX)
			return fail(err, "PT_LOAD %d loads to 0x%06x-0x%06x, outside 0x%06x-0x%06x",
				    k->nseg + 1, (unsigned)s.phys, (unsigned)(s.phys + s.memsz),
				    KERNEL_PHYS_MIN, KERNEL_PHYS_MAX);
		if ((s.phys ^ s.offset) & 1)
			return fail(err, "PT_LOAD %d file offset and load address differ in "
				    "odd/even alignment", k->nseg + 1);
		k->seg[k->nseg++] = s;
	}
	if (!k->nseg)
		return fail(err, "kernel ELF has no PT_LOAD segments");

	k->phys_start = 0xFFFFFFFFu;
	k->phys_end = 0;
	for (i = 0; i < k->nseg; i++) {
		const struct boot_seg *a = &k->seg[i];

		if (a->phys < k->phys_start)
			k->phys_start = a->phys;
		if (a->phys + a->memsz > k->phys_end)
			k->phys_end = a->phys + a->memsz;
		for (j = i + 1; j < k->nseg; j++) {
			const struct boot_seg *b = &k->seg[j];

			if (a->phys < b->phys + b->memsz && b->phys < a->phys + a->memsz)
				return fail(err, "PT_LOAD segments overlap at 0x%06x",
					    (unsigned)(a->phys > b->phys ? a->phys : b->phys));
		}
	}
	for (i = 0; i < k->nseg; i++)
		if (entry >= k->seg[i].vaddr && entry - k->seg[i].vaddr < k->seg[i].memsz)
			return 0;
	return fail(err, "entry point 0x%08x is outside every PT_LOAD segment",
		    (unsigned)entry);
}

static int add_arg(char *buf, size_t size, size_t *used, int *offsets, int *argc,
		   int max, const char *s, size_t len, char *err)
{
	if (*argc >= max)
		return fail(err, "too many command-line arguments (maximum %d)", max);
	if (*used + len + 1 > size)
		return fail(err, "command line too long");
	offsets[(*argc)++] = (int)*used;
	memcpy(buf + *used, s, len);
	buf[*used + len] = 0;
	*used += len + 1;
	return 0;
}

int boot_build_args(const struct boot_dir *d, char *buf, size_t size,
		    int *offsets, int max, char *err)
{
	char tmp[48];
	size_t used = 0;
	const char *p = d->cmdline;
	uint32_t window = (d->rootfs_size + N64CART_BLOCK - 1) / N64CART_BLOCK * N64CART_BLOCK;
	int argc = 0, n;

	if (add_arg(buf, size, &used, offsets, &argc, max, "n64boot", 7, err))
		return -1;
	n = snprintf(tmp, sizeof(tmp), "n64cart.start=0x%x", (unsigned)d->rootfs_offset);
	if (add_arg(buf, size, &used, offsets, &argc, max, tmp, (size_t)n, err))
		return -1;
	n = snprintf(tmp, sizeof(tmp), "n64cart.size=0x%x", (unsigned)window);
	if (add_arg(buf, size, &used, offsets, &argc, max, tmp, (size_t)n, err))
		return -1;

	while (*p) {
		size_t len;

		while (*p == ' ')
			p++;
		len = strcspn(p, " ");
		if (len && add_arg(buf, size, &used, offsets, &argc, max, p, len, err))
			return -1;
		p += len;
	}
	return argc;
}

int boot_append_arg(char *buf, size_t size, int *offsets, int argc, int max,
		    const char *s, char *err)
{
	size_t used = 0;

	if (argc > 0)
		used = (size_t)offsets[argc - 1] + strlen(buf + offsets[argc - 1]) + 1;
	if (add_arg(buf, size, &used, offsets, &argc, max, s, strlen(s), err))
		return -1;
	return argc;
}

const struct boot_border boot_border_default = { { 16, 8, 16, 8 } };

int boot_border_valid(const struct boot_border *b)
{
	return b->side[BORDER_LEFT] + b->side[BORDER_RIGHT] <= BORDER_MAX_H &&
	       b->side[BORDER_TOP] + b->side[BORDER_BOTTOM] <= BORDER_MAX_V;
}

void boot_border_encode(const struct boot_border *b, uint8_t block[8])
{
	unsigned int sum = 0, i;

	block[0] = 'N';
	block[1] = 'B';
	block[2] = BORDER_VERSION;
	for (i = 0; i < 4; i++)
		block[3 + i] = b->side[i];
	for (i = 0; i < 7; i++)
		sum += block[i];
	block[7] = (uint8_t)(0xff - (sum & 0xff));
}

int boot_border_decode(const uint8_t block[8], struct boot_border *b)
{
	struct boot_border t;
	unsigned int sum = 0, i;

	for (i = 0; i < 8; i++)
		sum += block[i];
	if (block[0] != 'N' || block[1] != 'B' || block[2] != BORDER_VERSION ||
	    (sum & 0xff) != 0xff)
		return -1;
	for (i = 0; i < 4; i++)
		t.side[i] = block[3 + i];
	if (!boot_border_valid(&t))
		return -1;
	*b = t;
	return 0;
}

int boot_border_token(const struct boot_border *b, char *buf, size_t size)
{
	int n = snprintf(buf, size, "n64_border=%u,%u,%u,%u",
			 b->side[0], b->side[1], b->side[2], b->side[3]);

	return n < 0 || (size_t)n >= size ? -1 : n;
}

int boot_border_move(struct boot_border *b, int edge, int dx, int dy)
{
	struct boot_border t = *b;
	int v, d;

	switch (edge) {
	case BORDER_LEFT:	d = dx;		break;
	case BORDER_RIGHT:	d = -dx;	break;
	case BORDER_TOP:	d = dy;		break;
	case BORDER_BOTTOM:	d = -dy;	break;
	default:		return 0;
	}
	if (!d)
		return 0;
	v = t.side[edge] + d * BORDER_STEP;
	if (v < 0 || v > 255)
		return 0;
	t.side[edge] = (uint8_t)v;
	if (!boot_border_valid(&t))
		return 0;
	*b = t;
	return 1;
}
