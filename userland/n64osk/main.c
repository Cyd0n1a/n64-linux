/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * n64osk - on-screen keyboard for the N64 Linux console.
 *
 * Reads the N64 controllers (n64joy evdev devices), draws a keyboard as an
 * overlay on the framebuffer, and types the selected keys into the console
 * through a uinput virtual keyboard, which the VT keyboard handler treats
 * like a real one.
 *
 * The overlay is drawn over the console's own pixels; the console text
 * buffer is never modified. /dev/vcsa signals every console update (poll
 * POLLPRI), after which the overlay is redrawn, and gives the cursor
 * position, so the overlay sits in whichever half of the screen does not
 * hold the cursor. Hiding it writes the covered rows of /dev/vcsa back
 * unchanged, which makes the console repaint them.
 *
 * Controls (overlay shown):
 *   stick / D-pad  move the selection     A      type the selected key
 *   B              Backspace              Start  Enter
 *   C buttons      arrow keys             L / R  hold Shift / Ctrl
 *   Z              show or hide the keyboard (always active)
 * While hidden, only Z is acted on, so other programs can use the controller.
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

#define _GNU_SOURCE
#include "osk.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <linux/fb.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>

#define CONTROLLER_NAME	"N64 controller"	/* drivers/input/joystick/n64joy.c */
#define MAX_PADS	4
#define SETTLE_MS	30	/* wait for console output to settle ... */
#define SETTLE_MAX_MS	200	/* ... but redraw at least this often */

static const char *prog = "n64osk";
static volatile sig_atomic_t stop;

struct fb {
	int fd;
	int xres, yres, bytespp, line;
	uint32_t pixel[OSK_C_COUNT];
};

struct ctx {
	struct osk_state st;
	struct osk_font font;
	struct fb fb;
	int pads[MAX_PADS], npads;
	int uinput;
	int vcsa;
	int width, height;	/* overlay pixels */
	int cell_h;		/* console character cell height, pixels */
	int band_rows;		/* console rows covered */
	int drawn, band_r0;	/* where the overlay currently is */
	uint8_t *idx;		/* one line of palette indices */
	uint8_t *pix;		/* one line of framebuffer pixels */
};

static void die(const char *what)
{
	fprintf(stderr, "%s: %s: %s\n", prog, what, strerror(errno));
	exit(1);
}

static void fail(const char *msg)
{
	fprintf(stderr, "%s: %s\n", prog, msg);
	exit(1);
}

static long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void on_signal(int sig)
{
	(void)sig;
	stop = 1;
}

/* --- Setup ------------------------------------------------------------------ */

/* The built-in font (font8x8.c). Reading the console's own font with
 * KDFONTOP would match it exactly, but KD_FONT_OP_GET makes the kernel
 * kvzalloc() its maximum font size, 4 MiB, whatever the request: more than
 * an 8 MiB N64 has free, so the call ends in the OOM killer. */
static void load_font(struct osk_font *font)
{
	font->width = 8;
	font->height = 8;
	font->glyphs = osk_font8x8_glyphs;
}

static uint32_t pack(const struct fb_var_screeninfo *v, uint32_t rgb)
{
	uint32_t r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
	uint32_t px;

	px = (r >> (8 - v->red.length)) << v->red.offset |
	     (g >> (8 - v->green.length)) << v->green.offset |
	     (b >> (8 - v->blue.length)) << v->blue.offset;
	/* Opaque alpha, as simplefb's palette does (r5g5b5a1 on the N64). */
	if (v->transp.length)
		px |= ((1u << v->transp.length) - 1) << v->transp.offset;
	return px;
}

static void open_fb(struct fb *fb)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	int i;

	fb->fd = open("/dev/fb0", O_RDWR);
	if (fb->fd < 0)
		die("/dev/fb0");
	if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &v) < 0 ||
	    ioctl(fb->fd, FBIOGET_FSCREENINFO, &f) < 0)
		die("framebuffer info");
	if (f.visual != FB_VISUAL_TRUECOLOR ||
	    (v.bits_per_pixel != 16 && v.bits_per_pixel != 32) ||
	    v.red.length > 8 || v.green.length > 8 || v.blue.length > 8)
		fail("unsupported framebuffer format (need 16 or 32 bpp truecolour)");

	fb->xres = (int)v.xres;
	fb->yres = (int)v.yres;
	fb->bytespp = (int)v.bits_per_pixel / 8;
	fb->line = (int)f.line_length;
	for (i = 0; i < OSK_C_COUNT; i++)
		fb->pixel[i] = pack(&v, osk_palette[i]);
}

static int open_pads(int *pads, int argc, char **argv)
{
	char path[32], name[64];
	int n = 0, i, fd;

	if (argc > 0) {
		for (i = 0; i < argc && n < MAX_PADS; i++) {
			fd = open(argv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
			if (fd < 0)
				die(argv[i]);
			pads[n++] = fd;
		}
		return n;
	}
	for (i = 0; i < 32 && n < MAX_PADS; i++) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			continue;
		memset(name, 0, sizeof(name));
		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 &&
		    strcmp(name, CONTROLLER_NAME) == 0)
			pads[n++] = fd;
		else
			close(fd);
	}
	return n;
}

static int open_uinput(void)
{
	struct uinput_setup us;
	uint16_t codes[96];
	int fd, n, i;

	fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		die("/dev/uinput");
	if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0)
		die("UI_SET_EVBIT");
	n = osk_collect_codes(codes, (int)(sizeof(codes) / sizeof(codes[0])));
	for (i = 0; i < n; i++)
		if (ioctl(fd, UI_SET_KEYBIT, codes[i]) < 0)
			die("UI_SET_KEYBIT");

	memset(&us, 0, sizeof(us));
	us.id.bustype = BUS_VIRTUAL;
	snprintf(us.name, sizeof(us.name), "N64 on-screen keyboard");
	if (ioctl(fd, UI_DEV_SETUP, &us) < 0 || ioctl(fd, UI_DEV_CREATE) < 0)
		die("uinput device creation");
	return fd;
}

/* --- Output ------------------------------------------------------------------ */

static void send_event(int fd, uint16_t type, uint16_t code, int32_t value)
{
	struct input_event ev;

	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	ev.code = code;
	ev.value = value;
	if (write(fd, &ev, sizeof(ev)) != (ssize_t)sizeof(ev))
		fprintf(stderr, "%s: uinput write: %s\n", prog, strerror(errno));
}

static void inject(struct ctx *c, const struct osk_out *out)
{
	int i;

	/* One report per transition keeps modifier ordering explicit. */
	for (i = 0; i < out->n; i++) {
		send_event(c->uinput, EV_KEY, out->ev[i].code, out->ev[i].value);
		send_event(c->uinput, EV_SYN, SYN_REPORT, 0);
	}
}

/* Console rows, columns and cursor row from the /dev/vcsa header. Reading
 * it also re-arms POLLPRI. */
static int vcsa_header(struct ctx *c, int *rows, int *cols, int *cy)
{
	unsigned char h[4];

	if (pread(c->vcsa, h, sizeof(h), 0) != (ssize_t)sizeof(h))
		return -1;
	*rows = h[0];
	*cols = h[1];
	*cy = h[3];
	return 0;
}

/* Make the console repaint rows [r0, r0 + n) by writing them back. */
static void repaint_rows(struct ctx *c, int r0, int n)
{
	int rows, cols, cy;
	size_t len;
	off_t off;
	char *buf;

	if (vcsa_header(c, &rows, &cols, &cy) < 0 || r0 >= rows)
		return;
	if (r0 + n > rows)
		n = rows - r0;
	len = (size_t)n * cols * 2;
	off = 4 + (off_t)r0 * cols * 2;	/* skip the header: writing it moves the cursor */
	buf = malloc(len);
	if (!buf)
		return;
	if (pread(c->vcsa, buf, len, off) == (ssize_t)len &&
	    pwrite(c->vcsa, buf, len, off) != (ssize_t)len)
		fprintf(stderr, "%s: console repaint: %s\n", prog, strerror(errno));
	free(buf);
}

static void draw(struct ctx *c)
{
	int rows, cols, cy, r0, y, x, x0;
	const struct osk_font *f = &c->font;

	if (vcsa_header(c, &rows, &cols, &cy) < 0)
		return;
	/* Bottom band unless the cursor is in it. */
	r0 = (cy < rows - c->band_rows) ? rows - c->band_rows : 0;
	if (r0 < 0)
		r0 = 0;
	if (c->drawn && r0 != c->band_r0)
		repaint_rows(c, c->band_r0, c->band_rows);

	x0 = (c->fb.xres - c->width) / 2;
	for (y = 0; y < c->band_rows * c->cell_h; y++) {
		off_t off = (off_t)(r0 * c->cell_h + y) * c->fb.line +
			    (off_t)x0 * c->fb.bytespp;

		if (r0 * c->cell_h + y >= c->fb.yres)
			break;
		if (y < c->height)
			osk_render_line_w(&c->st, f, y, c->idx, c->width);
		else
			memset(c->idx, OSK_C_PANEL, (size_t)c->width);
		for (x = 0; x < c->width; x++) {
			uint32_t px = c->fb.pixel[c->idx[x]];

			if (c->fb.bytespp == 2)
				((uint16_t *)c->pix)[x] = (uint16_t)px;
			else
				((uint32_t *)c->pix)[x] = px;
		}
		if (pwrite(c->fb.fd, c->pix, (size_t)c->width * c->fb.bytespp, off) < 0) {
			fprintf(stderr, "%s: framebuffer write: %s\n", prog, strerror(errno));
			break;
		}
	}
	c->drawn = 1;
	c->band_r0 = r0;
}

static void hide(struct ctx *c)
{
	if (c->drawn)
		repaint_rows(c, c->band_r0, c->band_rows);
	c->drawn = 0;
}

static void apply(struct ctx *c, const struct osk_out *out)
{
	if (out->n)
		inject(c, out);
	if (out->toggled && !c->st.visible)
		hide(c);
	if (c->st.visible && (out->redraw || out->toggled))
		draw(c);
}

/* --- Main loop ----------------------------------------------------------------- */

static void handle_pad(struct ctx *c, int i)
{
	struct input_event ev[16];
	struct osk_out out;
	ssize_t n;
	int k;

	for (;;) {
		n = read(c->pads[i], ev, sizeof(ev));
		if (n < 0) {
			if (errno == EAGAIN || errno == EINTR)
				return;
			fprintf(stderr, "%s: controller: %s\n", prog, strerror(errno));
			close(c->pads[i]);
			c->pads[i] = c->pads[--c->npads];
			return;
		}
		for (k = 0; k < (int)(n / (ssize_t)sizeof(ev[0])); k++) {
			long t = now_ms();

			if (ev[k].type == EV_KEY && ev[k].value != 2) {
				osk_button(&c->st, osk_map_evdev_key(ev[k].code),
					   ev[k].value, t, &out);
				apply(c, &out);
			} else if (ev[k].type == EV_ABS &&
				   (ev[k].code == ABS_X || ev[k].code == ABS_Y)) {
				osk_axis(&c->st, ev[k].code == ABS_X ? 0 : 1,
					 ev[k].value, t, &out);
				apply(c, &out);
			}
		}
	}
}

static void usage(void)
{
	fprintf(stderr,
		"usage: %s [-b] [-H] [event-device...]\n"
		"  -b  detach and run in the background once set up\n"
		"  -H  start with the keyboard hidden (Z shows it)\n"
		"Without devices, every input device named \"%s\" is used.\n",
		prog, CONTROLLER_NAME);
	exit(2);
}

int main(int argc, char **argv)
{
	struct ctx c;
	struct pollfd pfd[MAX_PADS + 1];
	struct sigaction sa;
	long settle_start = -1, redraw_at = -1;
	int background = 0, visible = 1, opt, i;

	while ((opt = getopt(argc, argv, "bHh")) != -1) {
		switch (opt) {
		case 'b': background = 1; break;
		case 'H': visible = 0; break;
		default: usage();
		}
	}

	memset(&c, 0, sizeof(c));
	c.npads = open_pads(c.pads, argc - optind, argv + optind);
	if (!c.npads)
		fail("no N64 controller found");
	load_font(&c.font);
	open_fb(&c.fb);
	/* Full width, or the framebuffer's if a border (n64_border=)
	 * narrows it: the keys shrink, the glyphs do not. */
	c.width = osk_width(&c.font);
	if (c.width > c.fb.xres)
		c.width = c.fb.xres;
	if (!osk_fits(&c.font, c.width))
		fail("framebuffer too narrow for the keyboard");
	c.height = osk_height(&c.font);
	c.vcsa = open("/dev/vcsa", O_RDWR | O_CLOEXEC);
	if (c.vcsa < 0)
		die("/dev/vcsa");
	{
		int rows, cols, cy;

		if (vcsa_header(&c, &rows, &cols, &cy) < 0 || rows < 1)
			die("/dev/vcsa header");
		c.cell_h = c.fb.yres / rows;
	}
	if (c.cell_h < 1)
		fail("unexpected console geometry");
	c.band_rows = (c.height + c.cell_h - 1) / c.cell_h;
	if (c.width > c.fb.xres || c.band_rows * c.cell_h > c.fb.yres)
		fail("framebuffer too small for the keyboard");
	c.idx = malloc((size_t)c.width);
	c.pix = malloc((size_t)c.width * 4);
	if (!c.idx || !c.pix)
		die("malloc");
	c.uinput = open_uinput();
	osk_init(&c.st, visible);

	fprintf(stderr, "%s: %d controller(s); Z shows or hides the keyboard\n",
		prog, c.npads);

	if (background) {
		pid_t pid = fork();

		if (pid < 0)
			die("fork");
		if (pid > 0)
			_exit(0);
		setsid();	/* leave the start-up script's session */
		i = open("/dev/null", O_RDONLY);
		if (i >= 0) {
			dup2(i, STDIN_FILENO);
			if (i != STDIN_FILENO)
				close(i);
		}
	}

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGHUP, &sa, NULL);

	if (c.st.visible)
		draw(&c);

	while (!stop && c.npads > 0) {
		struct osk_out out;
		long t = now_ms(), timeout = osk_timeout(&c.st, t);
		int n;

		if (redraw_at >= 0) {
			long d = redraw_at > t ? redraw_at - t : 0;

			if (timeout < 0 || d < timeout)
				timeout = d;
		}
		for (i = 0; i < c.npads; i++) {
			pfd[i].fd = c.pads[i];
			pfd[i].events = POLLIN;
		}
		pfd[c.npads].fd = c.vcsa;
		pfd[c.npads].events = POLLPRI;

		n = poll(pfd, (nfds_t)c.npads + 1, (int)timeout);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			die("poll");
		}
		t = now_ms();

		if (pfd[c.npads].revents & (POLLPRI | POLLERR)) {
			int rows, cols, cy;

			vcsa_header(&c, &rows, &cols, &cy);	/* re-arms POLLPRI */
			if (c.st.visible) {
				/* Console changed under the overlay: redraw once
				 * output pauses, or after SETTLE_MAX_MS. */
				if (settle_start < 0)
					settle_start = t;
				redraw_at = t + SETTLE_MS;
				if (redraw_at > settle_start + SETTLE_MAX_MS)
					redraw_at = settle_start + SETTLE_MAX_MS;
			}
		}
		for (i = c.npads - 1; i >= 0; i--)
			if (pfd[i].revents & (POLLIN | POLLERR | POLLHUP))
				handle_pad(&c, i);

		osk_tick(&c.st, t, &out);
		apply(&c, &out);

		if (redraw_at >= 0 && t >= redraw_at) {
			redraw_at = settle_start = -1;
			if (c.st.visible)
				draw(&c);
		}
	}

	hide(&c);
	ioctl(c.uinput, UI_DEV_DESTROY);
	return 0;
}
