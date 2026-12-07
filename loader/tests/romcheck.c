/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * romcheck - run n64boot's checks (bootlogic.c) over a ROM file on the
 * build host. Prints the plan and argv, or "error: ..." and exits 1.
 * Used by tools/tests/test_loader_logic.py to compare with tools/romlib.py.
 */
#include "bootlogic.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	static uint8_t rom[64 << 20];
	struct boot_dir d;
	struct boot_plan k;
	char err[BOOT_ERR_SIZE], args[ARGBUF_SIZE];
	int offsets[MAX_ARGS], n, i;
	size_t len, head;
	FILE *f;

	if (argc != 2) {
		fprintf(stderr, "usage: romcheck ROM\n");
		return 2;
	}
	f = fopen(argv[1], "rb");
	if (!f) {
		perror(argv[1]);
		return 2;
	}
	len = fread(rom, 1, sizeof(rom), f);
	fclose(f);
	if (len < DIR_OFFSET + DIR_SIZE) {
		printf("error: ROM too small\n");
		return 1;
	}
	if (boot_dir_parse(rom + DIR_OFFSET, &d, err)) {
		printf("error: %s\n", err);
		return 1;
	}
	if ((size_t)d.kernel_offset + d.kernel_size > len) {
		printf("error: kernel past the end of the ROM\n");
		return 1;
	}
	head = d.kernel_size < ELF_HEAD_SIZE ? d.kernel_size : ELF_HEAD_SIZE;
	if (boot_elf_plan(rom + d.kernel_offset, head, d.kernel_size, &k, err)) {
		printf("error: %s\n", err);
		return 1;
	}
	n = boot_build_args(&d, args, sizeof(args), offsets, MAX_ARGS, err);
	if (n < 0) {
		printf("error: %s\n", err);
		return 1;
	}
	printf("entry 0x%08x\n", (unsigned)k.entry);
	for (i = 0; i < k.nseg; i++)
		printf("seg 0x%x 0x%x 0x%x 0x%x\n", (unsigned)k.seg[i].offset,
		       (unsigned)k.seg[i].phys, (unsigned)k.seg[i].filesz,
		       (unsigned)k.seg[i].memsz);
	for (i = 0; i < n; i++)
		printf("arg %s\n", args + offsets[i]);
	return 0;
}
