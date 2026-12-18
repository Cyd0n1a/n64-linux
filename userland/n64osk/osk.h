/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * osk.h - N64 on-screen keyboard: layout, input state machine, rendering.
 *
 * Everything here is free of system calls so it can be unit-tested on the
 * build host. main.c does the I/O: controller events in, key events out
 * through uinput, pixels to the framebuffer.
 */
#ifndef OSK_H
#define OSK_H

#include <stdint.h>

/* Layout width in character cells (40 x 8 px = the N64's 320 px). */
#define OSK_COLS 40
#define OSK_ROWS 5

/* Controller buttons, independent of evdev codes (see osk_map_evdev_key). */
enum osk_btn {
	OSK_BTN_A, OSK_BTN_B, OSK_BTN_Z, OSK_BTN_START, OSK_BTN_L, OSK_BTN_R,
	OSK_BTN_DUP, OSK_BTN_DDOWN, OSK_BTN_DLEFT, OSK_BTN_DRIGHT,
	OSK_BTN_CUP, OSK_BTN_CDOWN, OSK_BTN_CLEFT, OSK_BTN_CRIGHT,
	OSK_BTN_COUNT,
	OSK_BTN_NONE = -1
};

/* Key flags. */
#define OSK_F_SHIFT  0x01	/* sticky (one-shot) Shift */
#define OSK_F_CTRL   0x02	/* sticky (one-shot) Ctrl */

struct osk_key {
	const char *label;	/* glyph indices (CP437-style console font) */
	const char *shifted;	/* label while Shift is active; NULL = label */
	uint16_t code;		/* Linux KEY_* code; 0 for sticky modifiers */
	uint8_t width;		/* in character cells */
	uint8_t flags;
};

struct osk_row {
	const struct osk_key *keys;
	int count;
};

extern const struct osk_row osk_layout[OSK_ROWS];

/*
 * Store every distinct key code the keyboard can emit (for uinput setup)
 * in codes[0..max) and return how many there are.
 */
int osk_collect_codes(uint16_t *codes, int max);

/* Repeat timing, milliseconds. */
#define OSK_REPEAT_DELAY 350
#define OSK_REPEAT_RATE  110

/* Stick thresholds (n64joy reports about -80..80 on real controllers). */
#define OSK_STICK_ON  40
#define OSK_STICK_OFF 25

enum osk_repeat_kind { OSK_REP_NONE, OSK_REP_NAV, OSK_REP_KEY };

struct osk_state {
	int row, col;		/* selected key */
	int visible;
	int shift_sticky, ctrl_sticky;	/* one-shot, from on-screen keys */
	int shift_held, ctrl_held;	/* from the L and R triggers */
	int stick_x, stick_y;	/* last raw stick values */
	int stick_ax, stick_ay;	/* per-axis state after hysteresis, -1/0/1 */
	int stick_dx, stick_dy;	/* navigation direction from the stick */
	/* One auto-repeat source at a time: the most recent press wins. */
	enum osk_repeat_kind rep_kind;
	int rep_btn;		/* button that started it, or -1 for the stick */
	int rep_dx, rep_dy;	/* OSK_REP_NAV */
	uint16_t rep_code;	/* OSK_REP_KEY: KEY_* code, 0 = selected key */
	long rep_next;		/* time of the next repeat, ms */
};

/* Results of one input step, applied by the caller. */
#define OSK_OUT_MAX 8
struct osk_out {
	int n;
	struct { uint16_t code; uint8_t value; } ev[OSK_OUT_MAX];
	int redraw;		/* overlay content changed */
	int toggled;		/* visibility changed (see state->visible) */
};

void osk_init(struct osk_state *s, int visible);

/* Map an evdev key code from the n64joy driver, or OSK_BTN_NONE. */
int osk_map_evdev_key(int code);

void osk_button(struct osk_state *s, int btn, int pressed, long now,
		struct osk_out *out);
/* axis: 0 = X (right positive), 1 = Y (up positive, as n64joy reports). */
void osk_axis(struct osk_state *s, int axis, int value, long now,
	      struct osk_out *out);
/* Milliseconds until osk_tick has work, or -1 if none. */
long osk_timeout(const struct osk_state *s, long now);
void osk_tick(struct osk_state *s, long now, struct osk_out *out);

int osk_shift_active(const struct osk_state *s);
int osk_ctrl_active(const struct osk_state *s);

/* --- Rendering ---------------------------------------------------------- */

/* Font: 256 glyphs, `height` bytes each, MSB = leftmost pixel. */
struct osk_font {
	int width;		/* 1..8 */
	int height;		/* 1..32 */
	const uint8_t *glyphs;
};

/* Built-in 8x8 font (font8x8.c), in the layout above. */
extern const uint8_t osk_font8x8_glyphs[256 * 8];

/* Palette indices produced by osk_render_line. */
enum osk_colour {
	OSK_C_PANEL, OSK_C_KEY, OSK_C_TEXT, OSK_C_SEL, OSK_C_SEL_TEXT,
	OSK_C_MOD, OSK_C_COUNT
};
/* RGB888 for each palette index. */
extern const uint32_t osk_palette[OSK_C_COUNT];

/* Pixel size of the overlay. */
int osk_width(const struct osk_font *f);
int osk_height(const struct osk_font *f);

/* Render overlay line y (0 <= y < osk_height) as osk_width palette indices. */
void osk_render_line(const struct osk_state *s, const struct osk_font *f,
		     int y, uint8_t *out);

/* Whether every key label fits when the overlay is `width` pixels wide
 * (at most osk_width): for framebuffers narrowed by a border. */
int osk_fits(const struct osk_font *f, int width);

/* As osk_render_line, for an overlay `width` pixels wide (osk_fits). */
void osk_render_line_w(const struct osk_state *s, const struct osk_font *f,
		       int y, uint8_t *out, int width);

#endif
