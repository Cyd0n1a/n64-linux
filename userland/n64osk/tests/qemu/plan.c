/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * plan - turn a test description into a fakepad script by simulating the
 * on-screen keyboard (osk.c) to find the button presses that type text.
 *
 * Input lines (stdin):
 *   type TEXT   type TEXT; "\n" in TEXT is Enter (Start), "\\" a backslash
 *   raw CMDS    copy fakepad commands verbatim (see fakepad.c)
 *   at ROW COL  set the simulated selection, after raw commands moved it
 *   # ...       comment
 * Output: the fakepad script on stdout.
 */
#include "osk.h"

#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct osk_state st;

static void tap(int btn, char cmd)
{
	struct osk_out o;

	osk_button(&st, btn, 1, 0, &o);
	osk_button(&st, btn, 0, 0, &o);
	putchar(cmd);
}

static int find(char c, int *row, int *col, int *shift)
{
	int r, i;

	for (r = 0; r < OSK_ROWS; r++)
		for (i = 0; i < osk_layout[r].count; i++) {
			const struct osk_key *k = &osk_layout[r].keys[i];

			if ((c == ' ' && k->code == KEY_SPACE) ||
			    (k->code && strlen(k->label) == 1 && k->label[0] == c)) {
				*row = r, *col = i, *shift = 0;
				return 1;
			}
			if (k->shifted && strlen(k->shifted) == 1 && k->shifted[0] == c) {
				*row = r, *col = i, *shift = 1;
				return 1;
			}
		}
	return 0;
}

static void type_char(char c)
{
	int row, col, shift, n, d;

	if (c == '\n') {
		tap(OSK_BTN_START, 'S');
		return;
	}
	if (!find(c, &row, &col, &shift)) {
		fprintf(stderr, "plan: cannot type '%c'\n", c);
		exit(1);
	}
	while (st.row != row) {
		d = (row - st.row + OSK_ROWS) % OSK_ROWS;
		if (d <= OSK_ROWS / 2)
			tap(OSK_BTN_DDOWN, 'D');
		else
			tap(OSK_BTN_DUP, 'U');
	}
	n = osk_layout[row].count;
	d = (col - st.col + n) % n;
	if (d <= n / 2)
		while (d--)
			tap(OSK_BTN_DRIGHT, 'R');
	else
		for (d = n - d; d; d--)
			tap(OSK_BTN_DLEFT, 'L');
	if (shift)
		putchar('<');
	tap(OSK_BTN_A, 'A');
	if (shift)
		putchar('>');
}

int main(void)
{
	char line[512];

	osk_init(&st, 1);
	while (fgets(line, sizeof(line), stdin)) {
		line[strcspn(line, "\n")] = 0;
		if (strncmp(line, "type ", 5) == 0) {
			const char *p;

			for (p = line + 5; *p; p++) {
				if (p[0] == '\\' && p[1] == 'n') {
					type_char('\n');
					p++;
				} else if (p[0] == '\\' && p[1] == '\\') {
					type_char('\\');
					p++;
				} else {
					type_char(*p);
				}
			}
		} else if (strncmp(line, "raw ", 4) == 0) {
			fputs(line + 4, stdout);
		} else if (strncmp(line, "at ", 3) == 0) {
			if (sscanf(line + 3, "%d %d", &st.row, &st.col) != 2)
				return 1;
		} else if (line[0] && line[0] != '#') {
			fprintf(stderr, "plan: bad line: %s\n", line);
			return 1;
		}
		putchar('\n');
	}
	return 0;
}
