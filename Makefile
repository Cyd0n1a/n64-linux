# N64 Linux - top-level build (DESIGN.md 6.6).
#
#   make toolchains        both toolchains (phase 0)
#   make check             unit tests, plus check-isa over built artefacts
#   make docker-<target>   run any target inside the pinned build container
#
# Phase 1+ targets exist so the interface is stable; they fail with a
# pointer to the phase that implements them.

TOP := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
include $(TOP)/versions.lock

OUT ?= $(TOP)/out
export OUT
PYTHON ?= python3

.PHONY: all toolchains toolchain-libdragon toolchain-linux loader kernel rootfs \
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

# ISA-check whatever has been built so far. Later phases add the kernel,
# loader and rootfs here.
ISA_ARTEFACTS = $(wildcard $(OUT)/build/smoke-libdragon/t.o $(OUT)/build/smoke-linux/t)

check-isa-artefacts:
	@if [ -n "$(strip $(ISA_ARTEFACTS))" ]; then \
		$(PYTHON) $(TOP)/tools/check-isa.py $(ISA_ARTEFACTS); \
	else \
		echo "check-isa: no built artefacts yet (run make toolchains)"; \
	fi

check: test check-isa-artefacts

# --- Later phases (not implemented yet) ----------------------------------

kernel rootfs:
	@echo "make $@: not implemented yet (DESIGN.md phase 1)"; exit 1

loader rom:
	@echo "make $@: not implemented yet (DESIGN.md phase 2)"; exit 1

measure-static:
	@echo "make $@: not implemented yet (DESIGN.md phase 4)"; exit 1

# --- Housekeeping ----------------------------------------------------------

# Removes build trees but keeps downloads and installed toolchains.
clean:
	rm -rf $(OUT)/build $(OUT)/stamps/buildroot-patched $(OUT)/buildroot-src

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

DOCKER_RUN = $(DOCKER) run --rm -it $(PROXY_VARS) $(DOCKER_RUN_FLAGS) \
	-v $(TOP):/work -w /work $(DOCKER_IMAGE)

docker-shell: docker-image
	$(DOCKER_RUN) bash

docker-%: docker-image
	$(DOCKER_RUN) make $*
