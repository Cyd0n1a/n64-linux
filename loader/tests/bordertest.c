/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * bordertest - host tests for the loader's overscan border logic and
 * boot_append_arg (bootlogic.c). Run by tools/tests/test_loader_logic.py.
 */
#include "bootlogic.h"

#include <stdio.h>
#include <string.h>

static int failures, checks;

#define CHECK(c) do { checks++; if (!(c)) { failures++; \
	fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); } } while (0)

int main(void)
{
	struct boot_border b = boot_border_default, r;
	uint8_t blk[8];
	char tok[40], buf[64], err[BOOT_ERR_SIZE];
	int offsets[4], argc, i, n;

	/* Default: the kernel command line's value, valid. */
	CHECK(b.side[0] == 16 && b.side[1] == 8 && b.side[2] == 16 && b.side[3] == 8);
	CHECK(boot_border_valid(&b));

	/* Encode, decode, and the checksum covers every byte. */
	boot_border_encode(&b, blk);
	CHECK(blk[0] == 'N' && blk[1] == 'B' && blk[2] == BORDER_VERSION);
	CHECK(boot_border_decode(blk, &r) == 0 && !memcmp(&r, &b, sizeof(b)));
	for (i = 0; i < 8; i++) {
		blk[i] ^= 0x10;
		CHECK(boot_border_decode(blk, &r) == -1);
		blk[i] ^= 0x10;
	}
	memset(blk, 0xff, sizeof(blk));		/* erased EEPROM */
	CHECK(boot_border_decode(blk, &r) == -1);
	memset(blk, 0, sizeof(blk));
	CHECK(boot_border_decode(blk, &r) == -1);
	r = b;
	r.side[BORDER_LEFT] = 50;		/* 50 + 16 > BORDER_MAX_H */
	boot_border_encode(&r, blk);		/* well-formed but out of range */
	CHECK(boot_border_decode(blk, &r) == -1);

	/* Token. */
	n = boot_border_token(&b, tok, sizeof(tok));
	CHECK(n == (int)strlen("n64_border=16,8,16,8") && !strcmp(tok, "n64_border=16,8,16,8"));
	CHECK(boot_border_token(&b, tok, 10) == -1);

	/* Moves: each edge follows the D-pad. */
	r = b;
	CHECK(boot_border_move(&r, BORDER_LEFT, 1, 0) && r.side[0] == 18);
	CHECK(boot_border_move(&r, BORDER_LEFT, -1, 0) && r.side[0] == 16);
	CHECK(boot_border_move(&r, BORDER_RIGHT, 1, 0) && r.side[2] == 14);
	CHECK(boot_border_move(&r, BORDER_TOP, 0, 1) && r.side[1] == 10);
	CHECK(boot_border_move(&r, BORDER_BOTTOM, 0, -1) && r.side[3] == 10);
	CHECK(!boot_border_move(&r, BORDER_LEFT, 0, 1));	/* wrong axis */
	CHECK(!boot_border_move(&r, BORDER_TOP, 1, 0));
	CHECK(!boot_border_move(&r, 7, 1, 0));
	r = (struct boot_border){ { 0, 0, 0, 0 } };
	CHECK(!boot_border_move(&r, BORDER_LEFT, -1, 0));	/* below 0 */
	while (boot_border_move(&r, BORDER_LEFT, 1, 0))
		;
	CHECK(r.side[0] == BORDER_MAX_H);
	CHECK(!boot_border_move(&r, BORDER_RIGHT, -1, 0));	/* sum limit */
	while (boot_border_move(&r, BORDER_BOTTOM, 0, -1))
		;
	CHECK(r.side[3] == BORDER_MAX_V && boot_border_valid(&r));

	/* boot_append_arg continues where boot_build_args stopped. */
	boot_border_token(&b, tok, sizeof(tok));
	argc = 0;
	argc = boot_append_arg(buf, sizeof(buf), offsets, argc, 4, "n64boot", err);
	argc = boot_append_arg(buf, sizeof(buf), offsets, argc, 4, "root=/dev/x", err);
	argc = boot_append_arg(buf, sizeof(buf), offsets, argc, 4, tok, err);
	CHECK(argc == 3);
	CHECK(!strcmp(buf + offsets[0], "n64boot") && !strcmp(buf + offsets[1], "root=/dev/x") &&
	      !strcmp(buf + offsets[2], "n64_border=16,8,16,8"));
	CHECK(boot_append_arg(buf, sizeof(buf), offsets, 3, 3, "x", err) == -1);
	CHECK(boot_append_arg(buf, 30, offsets, 3, 4, "toolong", err) == -1);

	printf("bordertest: %d checks, %d failures\n", checks, failures);
	return failures != 0;
}
