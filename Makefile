# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
# N64 Linux - top-level build (DESIGN.md 6.6).
#
#   make toolchains        both toolchains (phase 0)
#   make kernel            out/kernel/vmlinux.32 (phase 1)
#   make rootfs            out/rootfs/rootfs.squashfs (phase 1)
#   make loader            out/loader/n64boot.z64 (phase 2)
#   make rom               out/n64linux.z64, built and inspected (phase 2);
#                          ROM_CMDLINE adds kernel command-line tokens
#   make check             unit tests, plus check-isa over built artefacts
#   make osk-qemu-test     on-screen keyboard end-to-end test (QEMU x86-64)
#   make docker-<target>   run any target inside the pinned build container
#
# Targets for later phases exist so the interface is stable; they fail
# with a pointer to the phase that implements them.

TOP := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
include $(TOP)/versions.lock

OUT ?= $(TOP)/out
export OUT
PYTHON ?= python3

.PHONY: all toolchains toolchain-libdragon toolchain-linux loader kernel rootfs osk-qemu-test \
        rom check test check-isa-artefacts measure-static clean distclean \
        docker-image docker-pin docker-shell

all: rom

# --- Phase 0 -------------------------------------------------------------

toolchains: toolchain-libdragon toolchain-linux

toolchain-libdragon:
	$(TOP)/toolchains/build-libdragon-toolchain.sh

toolchain-linux:
	$(TOP)/toolchains/build-linux-toolchain.sh

test:
	$(PYTHON) -m unittest discover -s $(TOP)/tools/tests
	$(MAKE) -C $(TOP)/userland/n64osk test

# On-screen keyboard end-to-end test under QEMU x86-64 (needs make kernel
# for the source tree; see userland/n64osk/tests/qemu/run.sh).
osk-qemu-test:
	$(TOP)/userland/n64osk/tests/qemu/run.sh

# ISA-check whatever has been built so far. The kernel is checked with
# kernel/isa-allow.txt (runtime-guarded code for absent CPU features);
# everything else must be clean with no allow-list.
CHECK_ISA = $(PYTHON) $(TOP)/tools/check-isa.py -q
ISA_SMOKE = $(wildcard $(OUT)/build/smoke-libdragon/t.o $(OUT)/build/smoke-linux/t)
ISA_KERNEL = $(wildcard $(OUT)/kernel/vmlinux $(OUT)/kernel/vmlinux.32)
ISA_LOADER = $(wildcard $(OUT)/loader/n64boot.elf)
# Only once a rootfs image exists: a partial Buildroot run leaves an empty target/.
ISA_ROOTFS = $(if $(wildcard $(OUT)/rootfs/rootfs.squashfs),$(OUT)/build/buildroot/target)

check-isa-artefacts:
	@if [ -z "$(strip $(ISA_SMOKE)$(ISA_KERNEL)$(ISA_LOADER)$(ISA_ROOTFS))" ]; then \
		echo "check-isa: no built artefacts yet"; fi
	$(if $(strip $(ISA_SMOKE)),$(CHECK_ISA) $(ISA_SMOKE))
	$(if $(strip $(ISA_KERNEL)),$(CHECK_ISA) --allow $(TOP)/kernel/isa-allow.txt $(ISA_KERNEL))
	$(if $(strip $(ISA_LOADER)),$(CHECK_ISA) --allow $(TOP)/loader/isa-allow.txt $(ISA_LOADER))
	$(if $(strip $(ISA_ROOTFS)),$(CHECK_ISA) --allow $(TOP)/rootfs/isa-allow.txt $(ISA_ROOTFS))

check: test check-isa-artefacts

# --- Phase 1 -------------------------------------------------------------

kernel:
	$(TOP)/kernel/build.sh

rootfs:
	$(TOP)/rootfs/build.sh

# --- Phase 2 -------------------------------------------------------------

loader:
	$(TOP)/loader/build.sh

ROM = $(OUT)/n64linux.z64
ROM_CMDLINE ?=
# Set ROM_DEPS= to assemble from existing artefacts without rebuilding.
ROM_DEPS ?= loader kernel rootfs

rom: $(ROM_DEPS)
	$(PYTHON) $(TOP)/tools/mkrom.py --loader $(OUT)/loader/n64boot.z64 \
		--kernel $(OUT)/kernel/vmlinux.32 --rootfs $(OUT)/rootfs/rootfs.squashfs \
		--cmdline "$(ROM_CMDLINE)" -o $(ROM)
	$(PYTHON) $(TOP)/tools/inspect-rom.py $(ROM)

# --- Later phases (not implemented yet) ----------------------------------

measure-static:
	@echo "make $@: not implemented yet (DESIGN.md phase 4)"; exit 1

# --- Housekeeping ----------------------------------------------------------

# Removes build trees but keeps downloads and installed toolchains.
clean:
	rm -rf $(OUT)/build $(OUT)/kernel $(OUT)/rootfs $(OUT)/loader $(OUT)/n64linux.z64 \
		$(OUT)/buildroot-src $(OUT)/linux-src \
		$(OUT)/stamps/buildroot-patched $(OUT)/stamps/kernel-patched

# Removes everything under out/, including downloads and toolchains.
distclean:
	rm -rf $(OUT)

# --- Docker (pinned host environment) --------------------------------------

DOCKER ?= docker
DOCKER_IMAGE ?= n64linux-build
DOCKER_RUN_FLAGS ?=
ifeq ($(strip $(DOCKER_BASE_DIGEST)),)
DOCKER_BASE := $(DOCKER_BASE_IMAGE)
else
DOCKER_BASE := $(DOCKER_BASE_IMAGE)@$(DOCKER_BASE_DIGEST)
endif
# Proxy settings are passed through when set, for networks that need them.
PROXY_VARS := $(foreach v,HTTPS_PROXY https_proxy HTTP_PROXY http_proxy NO_PROXY no_proxy,\
              $(if $($(v)),--env $(v)))
PROXY_BUILD_ARGS := $(foreach v,HTTPS_PROXY https_proxy HTTP_PROXY http_proxy NO_PROXY no_proxy,\
              $(if $($(v)),--build-arg $(v)))

docker-image:
	@if [ -z "$(strip $(DOCKER_BASE_DIGEST))" ]; then \
		echo "warning: DOCKER_BASE_DIGEST is empty; base image is not pinned (run make docker-pin)"; \
	fi
	$(DOCKER) build $(PROXY_BUILD_ARGS) \
		--build-arg BASE=$(DOCKER_BASE) \
		--build-arg UID=$$(id -u) --build-arg GID=$$(id -g) \
		-t $(DOCKER_IMAGE) $(TOP)

# Pull the base image and record its digest in versions.lock.
docker-pin:
	$(DOCKER) pull $(DOCKER_BASE_IMAGE)
	@digest=$$($(DOCKER) image inspect --format '{{index .RepoDigests 0}}' $(DOCKER_BASE_IMAGE) | sed 's/.*@//'); \
	[ -n "$$digest" ] || { echo "could not read digest"; exit 1; }; \
	sed -i "s|^DOCKER_BASE_DIGEST=.*|DOCKER_BASE_DIGEST=$$digest|" $(TOP)/versions.lock; \
	echo "pinned $(DOCKER_BASE_IMAGE)@$$digest in versions.lock"

# -t only when stdin is a terminal, so docker targets also work from scripts.
DOCKER_TTY := $(shell [ -t 0 ] && echo -t)
DOCKER_RUN = $(DOCKER) run --rm -i $(DOCKER_TTY) $(PROXY_VARS) $(DOCKER_RUN_FLAGS) \
	-v $(TOP):/work -w /work $(DOCKER_IMAGE)

docker-shell: docker-image
	$(DOCKER_RUN) bash

# Variables given on the command line that are passed into the container,
# e.g. make docker-rom ROM_CMDLINE="ignore_loglevel".
DOCKER_MAKE_VARS = $(foreach v,ROM_CMDLINE ROM_DEPS STRICT_HASHES,\
	$(if $(filter command line,$(origin $(v))),'$(v)=$($(v))'))

docker-%: docker-image
	$(DOCKER_RUN) make $* $(DOCKER_MAKE_VARS)
