/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/* Host unit tests for osk.c. Run: make test */
#include "osk.h"

#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures, checks;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
	} \
} while (0)

#define CHECK_EQ(a, b) do { \
	long _a = (long)(a), _b = (long)(b); \
	checks++; \
	if (_a != _b) { \
		failures++; \
		fprintf(stderr, "%s:%d: %s == %ld, expected %s == %ld\n", \
			__FILE__, __LINE__, #a, _a, #b, _b); \
	} \
} while (0)

/* Synthetic 8x8 font: every row of glyph c is the byte c, so the pixels of
 * a rendered label spell out its character codes. */
static uint8_t glyphs[256 * 8];
static const struct osk_font font = { 8, 8, glyphs };

static void init_font(void)
{
	int c, r;

	for (c = 0; c < 256; c++)
		for (r = 0; r < 8; r++)
			glyphs[c * 8 + r] = (uint8_t)c;
}

static const struct osk_key *selected(const struct osk_state *s)
{
	return &osk_layout[s->row].keys[s->col];
}

/* Move the selection to the key with the given code (layout search). */
static void select_code(struct osk_state *s, uint16_t code)
{
	int r, i;

	for (r = 0; r < OSK_ROWS; r++)
		for (i = 0; i < osk_layout[r].count; i++)
			if (osk_layout[r].keys[i].code == code) {
				s->row = r;
				s->col = i;
				return;
			}
	fprintf(stderr, "code %u not in layout\n", code);
	exit(1);
}

static void select_flag(struct osk_state *s, int flag)
{
	int r, i;

	for (r = 0; r < OSK_ROWS; r++)
		for (i = 0; i < osk_layout[r].count; i++)
			if (osk_layout[r].keys[i].flags & flag) {
				s->row = r;
				s->col = i;
				return;
			}
	exit(1);
}

static void press(struct osk_state *s, int btn, long t, struct osk_out *o)
{
	osk_button(s, btn, 1, t, o);
}

static void release(struct osk_state *s, int btn, long t)
{
	struct osk_out o;

	osk_button(s, btn, 0, t, &o);
}

static int out_is(const struct osk_out *o, const uint16_t *codes,
		  const uint8_t *values, int n)
{
	int i;

	if (o->n != n)
		return 0;
	for (i = 0; i < n; i++)
		if (o->ev[i].code != codes[i] || o->ev[i].value != values[i])
			return 0;
	return 1;
}

static void test_layout(void)
{
	uint16_t codes[128];
	int r, i, j, n;

	for (r = 0; r < OSK_ROWS; r++) {
		int w = 0;

		CHECK(osk_layout[r].count > 0);
		for (i = 0; i < osk_layout[r].count; i++) {
			const struct osk_key *k = &osk_layout[r].keys[i];
			int len = (int)strlen(k->label);

			w += k->width;
			/* Label fits inside the key with room for the gaps. */
			CHECK(len >= 1 && len <= k->width);
			if (k->shifted)
				CHECK_EQ(strlen(k->shifted), len);
			/* Every key does something. */
			CHECK(k->code != 0 || (k->flags & (OSK_F_SHIFT | OSK_F_CTRL)));
		}
		CHECK_EQ(w, OSK_COLS);
	}

	n = osk_collect_codes(codes, 128);
	CHECK(n > 40);
	for (i = 0; i < n; i++) {
		CHECK(codes[i] != 0 && codes[i] < BTN_MISC);	/* VT binds to these */
		for (j = i + 1; j < n; j++)
			CHECK(codes[i] != codes[j]);
	}
	/* Truncation is safe. */
	CHECK_EQ(osk_collect_codes(codes, 3), 3);
}

static void test_mapping(void)
{
	CHECK_EQ(osk_map_evdev_key(BTN_0), OSK_BTN_A);
	CHECK_EQ(osk_map_evdev_key(BTN_1), OSK_BTN_B);
	CHECK_EQ(osk_map_evdev_key(BTN_2), OSK_BTN_L);
	CHECK_EQ(osk_map_evdev_key(BTN_3), OSK_BTN_R);
	CHECK_EQ(osk_map_evdev_key(BTN_Z), OSK_BTN_Z);
	CHECK_EQ(osk_map_evdev_key(BTN_START), OSK_BTN_START);
	CHECK_EQ(osk_map_evdev_key(BTN_DPAD_LEFT), OSK_BTN_DLEFT);
	CHECK_EQ(osk_map_evdev_key(BTN_FORWARD), OSK_BTN_CUP);
	CHECK_EQ(osk_map_evdev_key(BTN_BACK), OSK_BTN_CDOWN);
	CHECK_EQ(osk_map_evdev_key(BTN_LEFT), OSK_BTN_CLEFT);
	CHECK_EQ(osk_map_evdev_key(BTN_RIGHT), OSK_BTN_CRIGHT);
	CHECK_EQ(osk_map_evdev_key(KEY_A), OSK_BTN_NONE);
}

static void test_navigation(void)
{
	struct osk_state s;
	struct osk_out o;
	int n0 = osk_layout[0].count;

	osk_init(&s, 1);
	CHECK_EQ(selected(&s)->code, KEY_Q);

	press(&s, OSK_BTN_DRIGHT, 0, &o);
	CHECK(o.redraw);
	CHECK_EQ(o.n, 0);
	CHECK_EQ(selected(&s)->code, KEY_W);
	release(&s, OSK_BTN_DRIGHT, 10);

	/* Up from 'w' picks the key above its centre. Tab is 4 cells wide, so
	 * the rows are staggered as on a real keyboard: '3'. */
	press(&s, OSK_BTN_DUP, 20, &o);
	release(&s, OSK_BTN_DUP, 30);
	CHECK_EQ(selected(&s)->code, KEY_3);

	/* Horizontal wrap. */
	s.row = 0;
	s.col = n0 - 1;
	press(&s, OSK_BTN_DRIGHT, 40, &o);
	release(&s, OSK_BTN_DRIGHT, 50);
	CHECK_EQ(s.col, 0);
	press(&s, OSK_BTN_DLEFT, 60, &o);
	release(&s, OSK_BTN_DLEFT, 70);
	CHECK_EQ(s.col, n0 - 1);

	/* Vertical wrap: up from the top row lands on the bottom row. */
	select_code(&s, KEY_5);
	press(&s, OSK_BTN_DUP, 80, &o);
	release(&s, OSK_BTN_DUP, 90);
	CHECK_EQ(s.row, OSK_ROWS - 1);
	CHECK_EQ(selected(&s)->code, KEY_SPACE);	/* the wide key under '5' */

	/* Down from Space returns to a key in the same columns. */
	press(&s, OSK_BTN_DDOWN, 100, &o);
	release(&s, OSK_BTN_DDOWN, 110);
	CHECK_EQ(s.row, 0);
	CHECK_EQ(selected(&s)->code, KEY_5);
}

static void test_typing(void)
{
	static const uint16_t q[] = { KEY_Q, KEY_Q };
	static const uint8_t pr[] = { 1, 0 };
	static const uint16_t sq[] = { KEY_LEFTSHIFT, KEY_Q, KEY_Q, KEY_LEFTSHIFT };
	static const uint8_t spr[] = { 1, 1, 0, 0 };
	static const uint16_t cc[] = { KEY_LEFTCTRL, KEY_C, KEY_C, KEY_LEFTCTRL };
	static const uint16_t csq[] = { KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_Q, KEY_Q,
					KEY_LEFTSHIFT, KEY_LEFTCTRL };
	static const uint8_t cspr[] = { 1, 1, 1, 0, 0, 0 };
	static const uint16_t bs[] = { KEY_BACKSPACE, KEY_BACKSPACE };
	static const uint16_t ent[] = { KEY_ENTER, KEY_ENTER };
	static const uint16_t up[] = { KEY_UP, KEY_UP };
	struct osk_state s;
	struct osk_out o;

	osk_init(&s, 1);
	press(&s, OSK_BTN_A, 0, &o);
	CHECK(out_is(&o, q, pr, 2));
	release(&s, OSK_BTN_A, 10);

	/* Sticky Shift: one key, then it clears. */
	select_flag(&s, OSK_F_SHIFT);
	press(&s, OSK_BTN_A, 20, &o);
	CHECK_EQ(o.n, 0);
	CHECK(o.redraw);
	CHECK(osk_shift_active(&s));
	release(&s, OSK_BTN_A, 30);
	CHECK_EQ(osk_timeout(&s, 30), -1);	/* modifiers do not repeat */
	select_code(&s, KEY_Q);
	press(&s, OSK_BTN_A, 40, &o);
	CHECK(out_is(&o, sq, spr, 4));
	CHECK(o.redraw);			/* Shf key highlight changes */
	CHECK(!osk_shift_active(&s));
	release(&s, OSK_BTN_A, 50);

	/* Toggling sticky Shift twice cancels it. */
	select_flag(&s, OSK_F_SHIFT);
	press(&s, OSK_BTN_A, 60, &o);
	release(&s, OSK_BTN_A, 70);
	press(&s, OSK_BTN_A, 80, &o);
	release(&s, OSK_BTN_A, 90);
	CHECK(!osk_shift_active(&s));

	/* R held = Ctrl for every key until released. */
	press(&s, OSK_BTN_R, 100, &o);
	CHECK(o.redraw);
	select_code(&s, KEY_C);
	press(&s, OSK_BTN_A, 110, &o);
	CHECK(out_is(&o, cc, spr, 4));
	release(&s, OSK_BTN_A, 120);
	press(&s, OSK_BTN_A, 130, &o);
	CHECK(out_is(&o, cc, spr, 4));
	release(&s, OSK_BTN_A, 140);
	release(&s, OSK_BTN_R, 150);
	CHECK(!osk_ctrl_active(&s));

	/* Held Ctrl plus sticky Shift: Ctrl outermost; sticky consumed. */
	select_flag(&s, OSK_F_SHIFT);
	press(&s, OSK_BTN_A, 160, &o);
	release(&s, OSK_BTN_A, 170);
	press(&s, OSK_BTN_R, 180, &o);
	select_code(&s, KEY_Q);
	press(&s, OSK_BTN_A, 190, &o);
	CHECK(out_is(&o, csq, cspr, 6));
	release(&s, OSK_BTN_A, 200);
	release(&s, OSK_BTN_R, 210);
	CHECK(!osk_shift_active(&s) && !osk_ctrl_active(&s));

	/* Dedicated buttons. */
	press(&s, OSK_BTN_B, 220, &o);
	CHECK(out_is(&o, bs, pr, 2));
	release(&s, OSK_BTN_B, 230);
	press(&s, OSK_BTN_START, 240, &o);
	CHECK(out_is(&o, ent, pr, 2));
	release(&s, OSK_BTN_START, 250);
	press(&s, OSK_BTN_CUP, 260, &o);
	CHECK(out_is(&o, up, pr, 2));
	release(&s, OSK_BTN_CUP, 270);

	/* Unknown button is ignored. */
	osk_button(&s, OSK_BTN_NONE, 1, 280, &o);
	CHECK_EQ(o.n, 0);
	CHECK(!o.redraw);
}

static void test_visibility(void)
{
	struct osk_state s;
	struct osk_out o;

	osk_init(&s, 1);
	press(&s, OSK_BTN_Z, 0, &o);
	CHECK(o.toggled);
	CHECK(!s.visible);
	release(&s, OSK_BTN_Z, 10);

	/* Hidden: buttons and the stick do nothing. */
	press(&s, OSK_BTN_A, 20, &o);
	CHECK_EQ(o.n, 0);
	release(&s, OSK_BTN_A, 30);
	press(&s, OSK_BTN_START, 40, &o);
	CHECK_EQ(o.n, 0);
	press(&s, OSK_BTN_DRIGHT, 50, &o);
	CHECK(!o.redraw);
	CHECK_EQ(selected(&s)->code, KEY_Q);
	osk_axis(&s, 0, 80, 60, &o);
	CHECK(!o.redraw);
	CHECK_EQ(selected(&s)->code, KEY_Q);
	CHECK_EQ(osk_timeout(&s, 60), -1);

	/* Trigger state is still tracked while hidden. */
	press(&s, OSK_BTN_L, 70, &o);
	CHECK(osk_shift_active(&s));
	release(&s, OSK_BTN_L, 80);
	CHECK(!osk_shift_active(&s));

	/* Pressing Z while a repeat is running cancels it. */
	osk_init(&s, 1);
	press(&s, OSK_BTN_B, 0, &o);
	CHECK(osk_timeout(&s, 0) >= 0);
	press(&s, OSK_BTN_Z, 10, &o);
	press(&s, OSK_BTN_Z, 20, &o);
	CHECK(s.visible);
	CHECK_EQ(osk_timeout(&s, 20), -1);
}

static void test_repeat(void)
{
	struct osk_state s;
	struct osk_out o;
	long t;
	int moves = 0, keys = 0;

	osk_init(&s, 1);
	press(&s, OSK_BTN_DRIGHT, 1000, &o);	/* immediate move */
	CHECK_EQ(osk_timeout(&s, 1000), OSK_REPEAT_DELAY);
	osk_tick(&s, 1000 + OSK_REPEAT_DELAY - 1, &o);
	CHECK(!o.redraw);
	for (t = 1000 + OSK_REPEAT_DELAY; t < 1000 + OSK_REPEAT_DELAY + 3 * OSK_REPEAT_RATE; t++) {
		osk_tick(&s, t, &o);
		moves += o.redraw;
	}
	CHECK_EQ(moves, 3);
	release(&s, OSK_BTN_DRIGHT, t);
	CHECK_EQ(osk_timeout(&s, t), -1);
	CHECK_EQ(s.col, 1 + 1 + 3);

	/* Releasing a different button does not stop the repeat. */
	press(&s, OSK_BTN_B, 5000, &o);
	release(&s, OSK_BTN_A, 5001);
	CHECK(osk_timeout(&s, 5001) >= 0);
	for (t = 5000; t <= 5000 + OSK_REPEAT_DELAY + OSK_REPEAT_RATE; t++) {
		osk_tick(&s, t, &o);
		keys += o.n;
	}
	CHECK_EQ(keys, 2 * 2);			/* two repeats, press + release */
	release(&s, OSK_BTN_B, t);

	/* A stall produces one repeat, not a burst. */
	press(&s, OSK_BTN_CLEFT, 10000, &o);
	osk_tick(&s, 20000, &o);
	CHECK_EQ(o.n, 2);
	osk_tick(&s, 20001, &o);
	CHECK_EQ(o.n, 0);
	CHECK_EQ(osk_timeout(&s, 20001), OSK_REPEAT_RATE - 1);
	release(&s, OSK_BTN_CLEFT, 20002);
}

static void test_stick(void)
{
	struct osk_state s;
	struct osk_out o;

	osk_init(&s, 1);
	/* Below threshold: nothing. */
	osk_axis(&s, 0, OSK_STICK_ON - 1, 0, &o);
	CHECK(!o.redraw);
	/* Right. */
	osk_axis(&s, 0, 70, 10, &o);
	CHECK(o.redraw);
	CHECK_EQ(selected(&s)->code, KEY_W);
	/* Still right (inside hysteresis): no new move, repeat continues. */
	osk_axis(&s, 0, OSK_STICK_OFF + 1, 20, &o);
	CHECK(!o.redraw);
	CHECK(osk_timeout(&s, 20) >= 0);
	/* Centre: repeat stops. */
	osk_axis(&s, 0, 0, 30, &o);
	CHECK_EQ(osk_timeout(&s, 30), -1);

	/* Up is positive Y on the N64 stick. */
	osk_axis(&s, 1, 70, 40, &o);
	CHECK_EQ(s.row, 0);
	osk_axis(&s, 1, 0, 50, &o);
	osk_axis(&s, 1, -70, 60, &o);
	CHECK_EQ(s.row, 1);
	osk_axis(&s, 1, 0, 70, &o);

	/* Diagonal: the larger deflection wins. */
	osk_axis(&s, 0, 50, 80, &o);
	CHECK_EQ(s.row, 1);
	osk_axis(&s, 1, -75, 90, &o);		/* now Y is larger */
	CHECK_EQ(s.row, 2);

	/* Stick release does not cancel a D-pad repeat. */
	osk_axis(&s, 0, 0, 100, &o);
	osk_axis(&s, 1, 0, 110, &o);
	press(&s, OSK_BTN_DDOWN, 120, &o);
	osk_axis(&s, 0, 60, 130, &o);
	osk_axis(&s, 0, 0, 140, &o);		/* stick took over, then let go */
	CHECK_EQ(osk_timeout(&s, 140), -1);
	release(&s, OSK_BTN_DDOWN, 150);

	/* Other axes are ignored. */
	osk_axis(&s, 2, 100, 160, &o);
	CHECK(!o.redraw);
}

static void test_render(void)
{
	struct osk_state s;
	uint8_t line[OSK_COLS * 8];
	int w = osk_width(&font), h = osk_height(&font), y, x, i;
	int key_top = 1 + 8 + 3;		/* row 1 (q...) starts here */

	CHECK_EQ(w, 320);
	CHECK_EQ(h, 56);

	osk_init(&s, 1);			/* 'q' selected */

	/* Border lines are plain panel. */
	osk_render_line(&s, &font, 0, line);
	for (x = 0; x < w; x++)
		CHECK_EQ(line[x], OSK_C_PANEL);
	osk_render_line(&s, &font, h - 1, line);
	for (x = 0; x < w; x++)
		CHECK_EQ(line[x], OSK_C_PANEL);

	/* Top padding line of row 1: Tab key, then selected 'q'. */
	osk_render_line(&s, &font, key_top, line);
	CHECK_EQ(line[0], OSK_C_PANEL);		/* left gap */
	CHECK_EQ(line[1], OSK_C_KEY);		/* Tab */
	CHECK_EQ(line[4 * 8 - 1], OSK_C_PANEL);	/* gap after Tab */
	CHECK_EQ(line[4 * 8 + 1], OSK_C_SEL);	/* q */
	CHECK_EQ(line[7 * 8 - 2], OSK_C_SEL);
	CHECK_EQ(line[7 * 8 - 1], OSK_C_PANEL);

	/* Glyph line: 'q' (0x71 = 01110001) centred in its 3-cell key, i.e.
	 * in the middle cell, x = 5*8 .. 5*8+7. */
	osk_render_line(&s, &font, key_top + 1, line);
	for (i = 0; i < 8; i++)
		CHECK_EQ(line[5 * 8 + i], (0x71 & (0x80 >> i)) ? OSK_C_SEL_TEXT : OSK_C_SEL);

	/* Unselected 'w' next to it uses normal colours. */
	for (i = 0; i < 8; i++)
		CHECK_EQ(line[8 * 8 + i], ('w' & (0x80 >> i)) ? OSK_C_TEXT : OSK_C_KEY);

	/* Shift active: labels change and Shf is highlighted. */
	s.shift_held = 1;
	osk_render_line(&s, &font, key_top + 1, line);
	for (i = 0; i < 8; i++)
		CHECK_EQ(line[8 * 8 + i], ('W' & (0x80 >> i)) ? OSK_C_TEXT : OSK_C_KEY);
	osk_render_line(&s, &font, 1 + 3 * 11, line);	/* row 3 top: Shf */
	CHECK_EQ(line[1], OSK_C_MOD);

	/* Every line renders without touching beyond the width. */
	for (y = 0; y < h; y++) {
		memset(line, 0xee, sizeof(line));
		osk_render_line(&s, &font, y, line);
		for (x = 0; x < w; x++)
			CHECK(line[x] < OSK_C_COUNT);
	}
}

static void test_render_narrow(void)
{
	struct osk_state s;
	uint8_t a[OSK_COLS * 8], b[OSK_COLS * 8];
	int h = osk_height(&font), y, x, w, n;
	int key_top = 1 + 8 + 3;

	/* Natural width: identical to osk_render_line. */
	osk_init(&s, 1);
	for (y = 0; y < h; y++) {
		osk_render_line(&s, &font, y, a);
		osk_render_line_w(&s, &font, y, b, 320);
		CHECK(!memcmp(a, b, 320));
	}

	CHECK(osk_fits(&font, 320));
	CHECK(osk_fits(&font, 288));		/* n64_border=16,8,16,8 */
	CHECK(!osk_fits(&font, 321));
	CHECK(!osk_fits(&font, 200));
	for (w = 320; osk_fits(&font, w - 1); w--)
		;
	CHECK(w >= 240 && w <= 288);		/* narrowest that fits */

	/* 288 px: stays inside, every pixel a palette index, and the
	 * selected 'q' keeps all its glyph pixels inside its key. */
	for (y = 0; y < h; y++) {
		memset(a, 0xee, sizeof(a));
		osk_render_line_w(&s, &font, y, a, 288);
		for (x = 0; x < 288; x++)
			CHECK(a[x] < OSK_C_COUNT);
		for (x = 288; x < 320; x++)
			CHECK_EQ(a[x], 0xee);
	}
	osk_render_line_w(&s, &font, key_top + 1, a, 288);
	for (x = 4 * 288 / 40 + 1, n = 0; x < 7 * 288 / 40 - 1; x++)
		n += a[x] == OSK_C_SEL_TEXT;
	CHECK_EQ(n, 4);				/* 'q' = 0x71: four bits */
}

int main(void)
{
	init_font();
	test_layout();
	test_mapping();
	test_navigation();
	test_typing();
	test_visibility();
	test_repeat();
	test_stick();
	test_render();
	test_render_narrow();
	printf("n64osk tests: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
