# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# n64boot - N64 Linux loader (DESIGN.md 6.2), a libdragon application.
#
# Built by loader/build.sh (make loader), which copies this directory to
# out/build/loader and runs make there with N64_INST pointing at the
# libdragon toolchain and library built from the pinned submodule.

all: n64boot.z64
.PHONY: all

BUILD_DIR = build
include $(N64_INST)/include/n64.mk

N64_CFLAGS += -Wall -Wextra -Werror

OBJS = $(BUILD_DIR)/n64boot.o $(BUILD_DIR)/bootlogic.o

n64boot.z64: N64_ROM_TITLE = "N64 Linux"
# EverDrive header flag; ignored by other carts and emulators.
n64boot.z64: N64_ROM_EXPANSIONPAK = required
# Overscan border setting (n64boot.c, border_setup).
n64boot.z64: N64_ROM_SAVETYPE = eeprom4k

$(BUILD_DIR)/n64boot.elf: $(OBJS)

clean:
	rm -rf $(BUILD_DIR) *.z64
.PHONY: clean

-include $(wildcard $(BUILD_DIR)/*.d)
