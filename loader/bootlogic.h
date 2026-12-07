/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * bootlogic.h - n64boot's ROM and kernel checks, free of libdragon so the
 * same code runs on the build host for testing (loader/tests/romcheck.c,
 * tools/tests/test_loader_logic.py).
 *
 * The constants and rules mirror tools/romlib.py (DESIGN.md 5.2, 5.3, 6.2,
 * 6.3); the host test checks that both accept and reject the same ROMs.
 */
#ifndef BOOTLOGIC_H
#define BOOTLOGIC_H

#include <stddef.h>
#include <stdint.h>

/* ROM layout */
#define DIR_OFFSET		0x100000u
#define DIR_SIZE		4096u
#define DIR_VERSION		1u
#define DIR_CRC_OFFSET		12u
#define DIR_CMDLINE_OFFSET	36u
#define DIR_CMDLINE_SIZE	1024u
#define PAYLOAD_ALIGN		0x10000u
#define KERNEL_MIN_OFFSET	0x110000u
#define N64CART_BLOCK		4096u

/* Memory map */
#define RAM_SIZE		0x800000u
#define KERNEL_PHYS_MIN		0x101000u
#define LOADER_STACK_RESERVE	0x10000u	/* libdragon's stack, top of RAM */
#define KERNEL_PHYS_MAX		(RAM_SIZE - LOADER_STACK_RESERVE)
#define KSEG0			0x80000000u
#define KSEG1			0xA0000000u
#define PHYS_MASK		0x1FFFFFFFu

/* Kernel ELF */
#define ELF_HEAD_SIZE		4096u	/* ELF header and program headers */
#define MAX_SEGMENTS		8
#define MAX_ARGS		64
#define ARGBUF_SIZE		(DIR_CMDLINE_SIZE + 64)

#define BOOT_ERR_SIZE		128

struct boot_dir {
	uint32_t kernel_offset;
	uint32_t kernel_size;
	uint32_t rootfs_offset;
	uint32_t rootfs_size;
	uint32_t flags;
	char cmdline[DIR_CMDLINE_SIZE];
};

struct boot_seg {
	uint32_t offset;	/* in the kernel ELF */
	uint32_t vaddr;
	uint32_t phys;		/* p_paddr & PHYS_MASK */
	uint32_t filesz;
	uint32_t memsz;
};

struct boot_plan {
	uint32_t entry;
	int nseg;
	struct boot_seg seg[MAX_SEGMENTS];
	uint32_t phys_start, phys_end;
};

/* CRC-32 (IEEE) of the directory block with its CRC field taken as zero. */
uint32_t boot_dir_crc(const uint8_t *block);

/* Each returns 0 on success, or -1 with a message in err (BOOT_ERR_SIZE). */
int boot_dir_parse(const uint8_t *block, struct boot_dir *d, char *err);
int boot_elf_plan(const uint8_t *head, size_t head_len, uint32_t kernel_size,
		  struct boot_plan *k, char *err);

/*
 * Build the kernel argv strings in buf: "n64boot", the n64cart window,
 * then the directory's command-line tokens. Stores each string's offset in
 * buf in offsets[] and returns argc, or -1 with a message in err.
 */
int boot_build_args(const struct boot_dir *d, char *buf, size_t size,
		    int *offsets, int max, char *err);

#endif
