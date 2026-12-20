/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * osk.c - N64 on-screen keyboard: layout, input state machine, rendering.
 * No system calls; see osk.h.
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

#include "osk.h"

#include <linux/input-event-codes.h>
#include <string.h>

/* --- Layout ------------------------------------------------------------- */

/* Normal key: label, shifted label, code, width 3 cells. */
#define K(l, s, c)	{ l, s, c, 3, 0 }

static const struct osk_key row0[] = {
	K("1", "!", KEY_1), K("2", "@", KEY_2), K("3", "#", KEY_3),
	K("4", "$", KEY_4), K("5", "%", KEY_5), K("6", "^", KEY_6),
	K("7", "&", KEY_7), K("8", "*", KEY_8), K("9", "(", KEY_9),
	K("0", ")", KEY_0), K("-", "_", KEY_MINUS), K("=", "+", KEY_EQUAL),
	{ "Bs", NULL, KEY_BACKSPACE, 4, 0 },
};
static const struct osk_key row1[] = {
	{ "Tab", NULL, KEY_TAB, 4, 0 },
	K("q", "Q", KEY_Q), K("w", "W", KEY_W), K("e", "E", KEY_E),
	K("r", "R", KEY_R), K("t", "T", KEY_T), K("y", "Y", KEY_Y),
	K("u", "U", KEY_U), K("i", "I", KEY_I), K("o", "O", KEY_O),
	K("p", "P", KEY_P), K("[", "{", KEY_LEFTBRACE),
	K("]", "}", KEY_RIGHTBRACE),
};
static const struct osk_key row2[] = {
	{ "Ctl", NULL, 0, 4, OSK_F_CTRL },
	K("a", "A", KEY_A), K("s", "S", KEY_S), K("d", "D", KEY_D),
	K("f", "F", KEY_F), K("g", "G", KEY_G), K("h", "H", KEY_H),
	K("j", "J", KEY_J), K("k", "K", KEY_K), K("l", "L", KEY_L),
	K(";", ":", KEY_SEMICOLON), K("'", "\"", KEY_APOSTROPHE),
	K("\\", "|", KEY_BACKSLASH),
};
static const struct osk_key row3[] = {
	{ "Shf", NULL, 0, 4, OSK_F_SHIFT },
	K("z", "Z", KEY_Z), K("x", "X", KEY_X), K("c", "C", KEY_C),
	K("v", "V", KEY_V), K("b", "B", KEY_B), K("n", "N", KEY_N),
	K("m", "M", KEY_M), K(",", "<", KEY_COMMA), K(".", ">", KEY_DOT),
	K("/", "?", KEY_SLASH),
	{ "Ent", NULL, KEY_ENTER, 6, 0 },
};
/* Arrows use the console font's CP437 arrow glyphs 0x18-0x1b. */
static const struct osk_key row4[] = {
	{ "Esc", NULL, KEY_ESC, 4, 0 },
	K("`", "~", KEY_GRAVE),
	{ "Space", NULL, KEY_SPACE, 15, 0 },
	{ "\x1b", NULL, KEY_LEFT, 3, 0 },
	{ "\x19", NULL, KEY_DOWN, 3, 0 },
	{ "\x18", NULL, KEY_UP, 3, 0 },
	{ "\x1a", NULL, KEY_RIGHT, 3, 0 },
	{ "Del", NULL, KEY_DELETE, 6, 0 },
};

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

const struct osk_row osk_layout[OSK_ROWS] = {
	{ row0, N(row0) }, { row1, N(row1) }, { row2, N(row2) },
	{ row3, N(row3) }, { row4, N(row4) },
};

/* Codes emitted outside the layout (buttons and modifiers). */
static const uint16_t extra_codes[] = {
	KEY_LEFTSHIFT, KEY_LEFTCTRL, KEY_BACKSPACE, KEY_ENTER,
	KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
};

static int add_code(uint16_t *codes, int n, int max, uint16_t c)
{
	int i;

	if (!c)
		return n;
	for (i = 0; i < n; i++)
		if (codes[i] == c)
			return n;
	if (n < max)
		codes[n++] = c;
	return n;
}

int osk_collect_codes(uint16_t *codes, int max)
{
	int n = 0, r, i;

	for (i = 0; i < N(extra_codes); i++)
		n = add_code(codes, n, max, extra_codes[i]);
	for (r = 0; r < OSK_ROWS; r++)
		for (i = 0; i < osk_layout[r].count; i++)
			n = add_code(codes, n, max, osk_layout[r].keys[i].code);
	return n;
}

/* --- Controller mapping --------------------------------------------------- */

int osk_map_evdev_key(int code)
{
	/* drivers/input/joystick/n64joy.c */
	switch (code) {
	case BTN_0:		return OSK_BTN_A;
	case BTN_1:		return OSK_BTN_B;
	case BTN_2:		return OSK_BTN_L;
	case BTN_3:		return OSK_BTN_R;
	case BTN_Z:		return OSK_BTN_Z;
	case BTN_START:		return OSK_BTN_START;
	case BTN_DPAD_UP:	return OSK_BTN_DUP;
	case BTN_DPAD_DOWN:	return OSK_BTN_DDOWN;
	case BTN_DPAD_LEFT:	return OSK_BTN_DLEFT;
	case BTN_DPAD_RIGHT:	return OSK_BTN_DRIGHT;
	case BTN_FORWARD:	return OSK_BTN_CUP;
	case BTN_BACK:		return OSK_BTN_CDOWN;
	case BTN_LEFT:		return OSK_BTN_CLEFT;
	case BTN_RIGHT:		return OSK_BTN_CRIGHT;
	default:		return OSK_BTN_NONE;
	}
}

/* --- State machine -------------------------------------------------------- */

void osk_init(struct osk_state *s, int visible)
{
	memset(s, 0, sizeof(*s));
	s->visible = visible;
	s->rep_btn = OSK_BTN_NONE;
	s->row = 1;		/* start on 'q' */
	s->col = 1;
}

int osk_shift_active(const struct osk_state *s)
{
	return s->shift_sticky || s->shift_held;
}

int osk_ctrl_active(const struct osk_state *s)
{
	return s->ctrl_sticky || s->ctrl_held;
}

static void push(struct osk_out *out, uint16_t code, int value)
{
	if (out->n < OSK_OUT_MAX) {
		out->ev[out->n].code = code;
		out->ev[out->n].value = (uint8_t)value;
		out->n++;
	}
}

/* Emit a key press and release, wrapped in the active modifiers, then
 * consume one-shot modifiers. */
static void emit_key(struct osk_state *s, uint16_t code, struct osk_out *out)
{
	int shift = osk_shift_active(s), ctrl = osk_ctrl_active(s);

	if (ctrl)
		push(out, KEY_LEFTCTRL, 1);
	if (shift)
		push(out, KEY_LEFTSHIFT, 1);
	push(out, code, 1);
	push(out, code, 0);
	if (shift)
		push(out, KEY_LEFTSHIFT, 0);
	if (ctrl)
		push(out, KEY_LEFTCTRL, 0);
	if (s->shift_sticky || s->ctrl_sticky) {
		s->shift_sticky = s->ctrl_sticky = 0;
		out->redraw = 1;
	}
}

static int key_x(int row, int col)
{
	int x = 0, i;

	for (i = 0; i < col; i++)
		x += osk_layout[row].keys[i].width;
	return x;
}

static void move(struct osk_state *s, int dx, int dy)
{
	if (dx) {
		int n = osk_layout[s->row].count;

		s->col = (s->col + dx + n) % n;
	}
	if (dy) {
		/* Keep the column: pick the key under the current key's centre
		 * (doubled to stay in integers). */
		int centre = 2 * key_x(s->row, s->col) +
			     osk_layout[s->row].keys[s->col].width;
		int r = (s->row + dy + OSK_ROWS) % OSK_ROWS;
		int i, x = 0, pick = osk_layout[r].count - 1;

		for (i = 0; i < osk_layout[r].count; i++) {
			int w = osk_layout[r].keys[i].width;

			if (centre >= 2 * x && centre < 2 * (x + w)) {
				pick = i;
				break;
			}
			x += w;
		}
		s->row = r;
		s->col = pick;
	}
}

static void activate_selected(struct osk_state *s, struct osk_out *out)
{
	const struct osk_key *k = &osk_layout[s->row].keys[s->col];

	if (k->flags & OSK_F_SHIFT) {
		s->shift_sticky = !s->shift_sticky;
		out->redraw = 1;
	} else if (k->flags & OSK_F_CTRL) {
		s->ctrl_sticky = !s->ctrl_sticky;
		out->redraw = 1;
	} else {
		emit_key(s, k->code, out);
	}
}

static void start_repeat(struct osk_state *s, enum osk_repeat_kind kind,
			 int btn, long now)
{
	s->rep_kind = kind;
	s->rep_btn = btn;
	s->rep_next = now + OSK_REPEAT_DELAY;
}

static void nav(struct osk_state *s, int btn, int dx, int dy, long now,
		struct osk_out *out)
{
	move(s, dx, dy);
	out->redraw = 1;
	s->rep_dx = dx;
	s->rep_dy = dy;
	start_repeat(s, OSK_REP_NAV, btn, now);
}

/* code 0 means the selected key (the A button). */
static void key_with_repeat(struct osk_state *s, int btn, uint16_t code,
			    long now, struct osk_out *out)
{
	if (code)
		emit_key(s, code, out);
	else
		activate_selected(s, out);
	s->rep_code = code;
	start_repeat(s, OSK_REP_KEY, btn, now);
}

void osk_button(struct osk_state *s, int btn, int pressed, long now,
		struct osk_out *out)
{
	memset(out, 0, sizeof(*out));
	if (btn < 0 || btn >= OSK_BTN_COUNT)
		return;

	/* Releases and the triggers are tracked even while hidden, so no
	 * state is left stuck when the overlay is shown again. */
	if (!pressed) {
		if (s->rep_kind != OSK_REP_NONE && s->rep_btn == btn)
			s->rep_kind = OSK_REP_NONE;
		if (btn == OSK_BTN_L || btn == OSK_BTN_R) {
			if (btn == OSK_BTN_L)
				s->shift_held = 0;
			else
				s->ctrl_held = 0;
			out->redraw = s->visible;
		}
		return;
	}

	if (btn == OSK_BTN_L || btn == OSK_BTN_R) {
		if (btn == OSK_BTN_L)
			s->shift_held = 1;
		else
			s->ctrl_held = 1;
		out->redraw = s->visible;
		return;
	}

	if (btn == OSK_BTN_Z) {
		s->visible = !s->visible;
		s->rep_kind = OSK_REP_NONE;
		out->toggled = 1;
		out->redraw = s->visible;
		return;
	}

	/* Hidden: leave the controller to other programs. */
	if (!s->visible)
		return;

	switch (btn) {
	case OSK_BTN_DUP:	nav(s, btn, 0, -1, now, out); break;
	case OSK_BTN_DDOWN:	nav(s, btn, 0, 1, now, out); break;
	case OSK_BTN_DLEFT:	nav(s, btn, -1, 0, now, out); break;
	case OSK_BTN_DRIGHT:	nav(s, btn, 1, 0, now, out); break;
	case OSK_BTN_A: {
		const struct osk_key *k = &osk_layout[s->row].keys[s->col];

		if (k->flags & (OSK_F_SHIFT | OSK_F_CTRL))
			activate_selected(s, out);	/* no repeat */
		else
			key_with_repeat(s, btn, 0, now, out);
		break;
	}
	case OSK_BTN_B:	key_with_repeat(s, btn, KEY_BACKSPACE, now, out); break;
	case OSK_BTN_START:	emit_key(s, KEY_ENTER, out); break;
	case OSK_BTN_CUP:	key_with_repeat(s, btn, KEY_UP, now, out); break;
	case OSK_BTN_CDOWN:	key_with_repeat(s, btn, KEY_DOWN, now, out); break;
	case OSK_BTN_CLEFT:	key_with_repeat(s, btn, KEY_LEFT, now, out); break;
	case OSK_BTN_CRIGHT:	key_with_repeat(s, btn, KEY_RIGHT, now, out); break;
	}
}

/* Per-axis hysteresis: on at |v| >= ON, off at |v| < OFF. */
static int axis_state(int prev, int v)
{
	int mag = v < 0 ? -v : v;

	if (mag >= OSK_STICK_ON)
		return v < 0 ? -1 : 1;
	if (mag < OSK_STICK_OFF)
		return 0;
	return (prev && (prev < 0) == (v < 0)) ? prev : 0;
}

void osk_axis(struct osk_state *s, int axis, int value, long now,
	      struct osk_out *out)
{
	int dx = 0, dy = 0;

	memset(out, 0, sizeof(*out));
	if (axis == 0) {
		s->stick_x = value;
		s->stick_ax = axis_state(s->stick_ax, value);
	} else if (axis == 1) {
		s->stick_y = value;
		s->stick_ay = axis_state(s->stick_ay, value);
	} else {
		return;
	}

	/* One direction at a time: the axis deflected further wins.
	 * Stick up is positive Y, which is the row above. */
	if (s->stick_ax || s->stick_ay) {
		int mx = s->stick_x < 0 ? -s->stick_x : s->stick_x;
		int my = s->stick_y < 0 ? -s->stick_y : s->stick_y;

		if (s->stick_ax && (!s->stick_ay || mx >= my))
			dx = s->stick_ax;
		else
			dy = -s->stick_ay;
	}

	if (dx == s->stick_dx && dy == s->stick_dy)
		return;
	s->stick_dx = dx;
	s->stick_dy = dy;

	if (!s->visible)
		return;
	if (dx || dy)
		nav(s, OSK_BTN_NONE, dx, dy, now, out);
	else if (s->rep_kind == OSK_REP_NAV && s->rep_btn == OSK_BTN_NONE)
		s->rep_kind = OSK_REP_NONE;
}

long osk_timeout(const struct osk_state *s, long now)
{
	if (!s->visible || s->rep_kind == OSK_REP_NONE)
		return -1;
	return s->rep_next > now ? s->rep_next - now : 0;
}

void osk_tick(struct osk_state *s, long now, struct osk_out *out)
{
	memset(out, 0, sizeof(*out));
	if (!s->visible || s->rep_kind == OSK_REP_NONE || now < s->rep_next)
		return;

	if (s->rep_kind == OSK_REP_NAV) {
		move(s, s->rep_dx, s->rep_dy);
		out->redraw = 1;
	} else if (s->rep_code) {
		emit_key(s, s->rep_code, out);
	} else {
		activate_selected(s, out);
	}

	/* Do not try to catch up after a stall: one repeat per tick. */
	s->rep_next += OSK_REPEAT_RATE;
	if (s->rep_next <= now)
		s->rep_next = now + OSK_REPEAT_RATE;
}

/* --- Rendering ------------------------------------------------------------ */

const uint32_t osk_palette[OSK_C_COUNT] = {
	[OSK_C_PANEL]	 = 0x202020,
	[OSK_C_KEY]	 = 0x505860,
	[OSK_C_TEXT]	 = 0xf0f0f0,
	[OSK_C_SEL]	 = 0xf0c000,
	[OSK_C_SEL_TEXT] = 0x000000,
	[OSK_C_MOD]	 = 0x2060c0,
};

/* Vertical geometry: 1 px border, then per row: key (height + 2 px
 * padding) and a 1 px gap, ending with the bottom border. */
static int row_pitch(const struct osk_font *f)
{
	return f->height + 3;
}

int osk_width(const struct osk_font *f)
{
	return OSK_COLS * f->width;
}

int osk_height(const struct osk_font *f)
{
	return 1 + OSK_ROWS * row_pitch(f);
}

/* Left pixel edge of layout cell c when the overlay is `width` pixels
 * wide: at the natural width every cell is one glyph wide; narrower, the
 * keys shrink and the glyphs keep their size. */
static int cell_edge(int c, int width)
{
	return c * width / OSK_COLS;
}

int osk_fits(const struct osk_font *f, int width)
{
	int r, i, x;

	if (width > osk_width(f))
		return 0;
	for (r = 0; r < OSK_ROWS; r++) {
		for (i = 0, x = 0; i < osk_layout[r].count; i++) {
			const struct osk_key *k = &osk_layout[r].keys[i];
			int inner = cell_edge(x + k->width, width) - cell_edge(x, width) - 2;
			int len = (int)strlen(k->label);

			if (k->shifted && (int)strlen(k->shifted) > len)
				len = (int)strlen(k->shifted);
			if (len * f->width > inner)
				return 0;
			x += k->width;
		}
	}
	return 1;
}

void osk_render_line(const struct osk_state *s, const struct osk_font *f,
		     int y, uint8_t *out)
{
	osk_render_line_w(s, f, y, out, osk_width(f));
}

void osk_render_line_w(const struct osk_state *s, const struct osk_font *f,
		       int y, uint8_t *out, int width)
{
	int fw = f->width;
	int r, ky, i, x;
	int shift = osk_shift_active(s), ctrl = osk_ctrl_active(s);

	memset(out, OSK_C_PANEL, (size_t)width);
	if (y < 1)
		return;
	r = (y - 1) / row_pitch(f);
	ky = (y - 1) % row_pitch(f);	/* 0..height+1 key, height+2 gap */
	if (r >= OSK_ROWS || ky > f->height + 1)
		return;

	for (i = 0, x = 0; i < osk_layout[r].count; i++) {
		const struct osk_key *k = &osk_layout[r].keys[i];
		int x0 = cell_edge(x, width) + 1;
		int x1 = cell_edge(x + k->width, width) - 1;
		int sel = (r == s->row && i == s->col);
		int mod = ((k->flags & OSK_F_SHIFT) && shift) ||
			  ((k->flags & OSK_F_CTRL) && ctrl);
		uint8_t bg = sel ? OSK_C_SEL : mod ? OSK_C_MOD : OSK_C_KEY;
		uint8_t fg = sel ? OSK_C_SEL_TEXT : OSK_C_TEXT;
		const char *label = (shift && k->shifted) ? k->shifted : k->label;
		int px;

		x += k->width;
		if (x1 > width)
			x1 = width;
		memset(out + x0, bg, (size_t)(x1 - x0));

		if (ky >= 1 && ky <= f->height) {
			int len = (int)strlen(label);
			int lx = x0 - 1 + (x1 - x0 + 2 - len * fw) / 2;
			int c;

			for (c = 0; c < len; c++) {
				uint8_t bits = f->glyphs[(uint8_t)label[c] * f->height + ky - 1];

				for (px = 0; px < fw; px++) {
					int ox = lx + c * fw + px;

					if ((bits & (0x80 >> px)) && ox >= x0 && ox < x1)
						out[ox] = fg;
				}
			}
		}
	}
}
