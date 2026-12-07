# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# n64osk - on-screen keyboard. Built for the target by the Buildroot
# package rootfs/package/n64osk; `make test` builds and runs the unit
# tests on the build host.

CC ?= cc
CFLAGS ?= -O2
# The Buildroot package passes WERROR= so a newer target compiler's new
# warnings cannot break the image build; host builds keep -Werror.
WERROR ?= -Werror
CFLAGS += -std=gnu11 -Wall -Wextra $(WERROR)
HOSTCC ?= cc
HOST_CFLAGS = -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined
PREFIX ?= /usr

all: n64osk

n64osk: main.o osk.o font8x8.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

main.o osk.o font8x8.o: osk.h

tests/test_osk: tests/test_osk.c osk.c osk.h
	$(HOSTCC) $(HOST_CFLAGS) -I. -o $@ tests/test_osk.c osk.c

test: tests/test_osk
	./tests/test_osk

# End-to-end test under QEMU (x86-64); see tests/qemu/run.sh.
qemu-test:
	tests/qemu/run.sh

install: n64osk
	install -D -m 0755 n64osk $(DESTDIR)$(PREFIX)/sbin/n64osk

clean:
	rm -f n64osk *.o tests/test_osk

.PHONY: all test qemu-test install clean
