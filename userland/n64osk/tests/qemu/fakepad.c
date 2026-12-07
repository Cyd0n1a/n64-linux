/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Amanda Hariette Scott */
/*
 * fakepad - stand-in for an N64 controller in the QEMU test.
 *
 * Creates a uinput device with the name and capabilities n64joy gives a
 * real controller, waits until /tmp/go exists (the test is ready), then
 * plays a script of controller actions read from a file, and finally
 * creates /tmp/fakepad.done:
 *
 *   U D L R   D-pad          A B S Z   buttons (S = Start)
 *   k j h l   C up/down/left/right
 *   < >       L trigger down / up      { }   R trigger down / up
 *   X Y       stick pulse right / up (then back to centre)
 *   . w       wait 200 ms / 1 s        P     screenshot to /shots/shotN.fb
 *
 * Other characters (whitespace) are ignored.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <linux/fb.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>

static int ufd;

static void die(const char *what)
{
	fprintf(stderr, "fakepad: %s: %s\n", what, strerror(errno));
	exit(1);
}

static void msleep(int ms)
{
	struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000 };

	while (nanosleep(&ts, &ts) < 0 && errno == EINTR)
		;
}

static void ev(int type, int code, int value)
{
	struct input_event e;

	memset(&e, 0, sizeof(e));
	e.type = (uint16_t)type;
	e.code = (uint16_t)code;
	e.value = value;
	if (write(ufd, &e, sizeof(e)) != (ssize_t)sizeof(e))
		die("write");
}

static void set_key(int code, int value)
{
	ev(EV_KEY, code, value);
	ev(EV_SYN, SYN_REPORT, 0);
}

static void tap(int code)
{
	set_key(code, 1);
	msleep(25);
	set_key(code, 0);
	msleep(25);
}

static void stick(int axis, int value)
{
	ev(EV_ABS, axis, value);
	ev(EV_SYN, SYN_REPORT, 0);
	msleep(25);
	ev(EV_ABS, axis, 0);
	ev(EV_SYN, SYN_REPORT, 0);
	msleep(25);
}

static void screenshot(int n)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	char path[64];
	size_t len;
	char *buf;
	FILE *out;
	int fd;

	fd = open("/dev/fb0", O_RDONLY);
	if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) < 0 ||
	    ioctl(fd, FBIOGET_FSCREENINFO, &f) < 0)
		die("/dev/fb0");
	len = (size_t)f.line_length * v.yres;
	buf = malloc(len);
	if (!buf || pread(fd, buf, len, 0) != (ssize_t)len)
		die("fb read");
	close(fd);
	/* Not /tmp: the real fstab caps it at 256 KiB. */
	snprintf(path, sizeof(path), "/shots/shot%d.fb", n);
	out = fopen(path, "w");
	if (!out)
		die(path);
	/* Text header for the host-side converter, then the raw pixels. */
	fprintf(out, "%u %u %u %u %u %u %u %u %u %u\n", v.xres, v.yres,
		v.bits_per_pixel, f.line_length, v.red.offset, v.red.length,
		v.green.offset, v.green.length, v.blue.offset, v.blue.length);
	fwrite(buf, 1, len, out);
	fclose(out);
	free(buf);
}

int main(int argc, char **argv)
{
	static const int keys[] = {
		BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT,
		BTN_LEFT, BTN_RIGHT, BTN_FORWARD, BTN_BACK,
		BTN_START, BTN_Z, BTN_0, BTN_1, BTN_2, BTN_3,
	};
	struct uinput_setup us;
	struct uinput_abs_setup abs;
	int shots = 0, c, i;
	FILE *script;

	if (argc != 2) {
		fprintf(stderr, "usage: fakepad SCRIPT\n");
		return 2;
	}
	script = fopen(argv[1], "r");
	if (!script)
		die(argv[1]);

	ufd = open("/dev/uinput", O_WRONLY);
	if (ufd < 0)
		die("/dev/uinput");
	ioctl(ufd, UI_SET_EVBIT, EV_KEY);
	ioctl(ufd, UI_SET_EVBIT, EV_ABS);
	for (i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); i++)
		ioctl(ufd, UI_SET_KEYBIT, keys[i]);
	for (i = 0; i < 2; i++) {
		memset(&abs, 0, sizeof(abs));
		abs.code = (uint16_t)(ABS_X + i);
		abs.absinfo.minimum = -128;
		abs.absinfo.maximum = 127;
		if (ioctl(ufd, UI_ABS_SETUP, &abs) < 0)
			die("UI_ABS_SETUP");
	}
	memset(&us, 0, sizeof(us));
	us.id.bustype = BUS_HOST;
	snprintf(us.name, sizeof(us.name), "N64 controller");
	if (ioctl(ufd, UI_DEV_SETUP, &us) < 0 || ioctl(ufd, UI_DEV_CREATE) < 0)
		die("uinput create");
	fprintf(stderr, "fakepad: device created\n");

	for (i = 0; access("/tmp/go", F_OK) != 0; i++) {
		if (i == 1200)
			die("timed out waiting for /tmp/go");
		msleep(100);
	}

	while ((c = fgetc(script)) != EOF) {
		switch (c) {
		case 'U': tap(BTN_DPAD_UP); break;
		case 'D': tap(BTN_DPAD_DOWN); break;
		case 'L': tap(BTN_DPAD_LEFT); break;
		case 'R': tap(BTN_DPAD_RIGHT); break;
		case 'A': tap(BTN_0); break;
		case 'B': tap(BTN_1); break;
		case 'S': tap(BTN_START); break;
		case 'Z': tap(BTN_Z); break;
		case 'k': tap(BTN_FORWARD); break;
		case 'j': tap(BTN_BACK); break;
		case 'h': tap(BTN_LEFT); break;
		case 'l': tap(BTN_RIGHT); break;
		case '<': set_key(BTN_2, 1); msleep(25); break;
		case '>': set_key(BTN_2, 0); msleep(25); break;
		case '{': set_key(BTN_3, 1); msleep(25); break;
		case '}': set_key(BTN_3, 0); msleep(25); break;
		case 'X': stick(ABS_X, 70); break;
		case 'Y': stick(ABS_Y, 70); break;
		case '.': msleep(200); break;
		case 'w': msleep(1000); break;
		case 'P': screenshot(shots++); break;
		default: break;
		}
	}
	fprintf(stderr, "fakepad: script done, %d screenshot(s)\n", shots);
	msleep(500);
	fclose(fopen("/tmp/fakepad.done", "w"));
	/* Keep the device: n64osk exits when its last controller goes. */
	pause();
	return 0;
}
