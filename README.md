# N64 Linux with a libdragon boot stage 🐧 🕹️

![Screenshot](docs/screenshots/shell.png) <br>

Current mainline Linux on a retail Nintendo 64 with the Expansion Pak,
booted by libdragon's open-source IPL3 and a small libdragon loader, built
from pinned sources by one set of scripts. See [DESIGN.md](DESIGN.md).

## Status

Phase 3 (first boot), waiting for the first ROM build and boot tests on
ares and hardware; the steps are in `docs/phase3-first-boot.md`. Earlier:
phase 0 (skeleton, pinned versions, toolchain scripts, ISA checker), phase 1
(kernel and root filesystem builds), phase 2 (loader, payload directory,
ROM tools) and the on-screen keyboard (`userland/n64osk`).

## Quick start

```sh
git clone --recurse-submodules <this repository>
cd n64linux
make docker-pin          # once, on a host that can reach Docker Hub
make docker-toolchains   # build both toolchains in the pinned container
make docker-rom          # loader, kernel, rootfs -> out/n64linux.z64
make docker-check        # unit tests and ISA checks
```

Without Docker, `make toolchains` and `make check` run directly on a
Debian or Ubuntu host with the packages listed in the Dockerfile.

## Layout

| Path | Contents |
|---|---|
| `versions.lock` | Every pinned version and commit |
| `toolchains/` | Toolchain build scripts and source hashes |
| `third_party/libdragon/` | libdragon at the pinned commit (submodule) |
| `rootfs/` | Buildroot external tree, defconfigs and patches |
| `kernel/` | Kernel config fragment and patch series (phase 1+) |
| `loader/` | `n64boot`, the libdragon boot stage |
| `userland/` | Project-written target programs (`n64osk`) |
| `tools/` | `check-isa.py`, ROM tools (`mkrom.py`, `inspect-rom.py`); tests in `tools/tests/`; headless ares helpers in `tools/ares/` |
| `docs/` | Measurements, boot logs, upstream material |
| `out/` | Build output (git-ignored) |

## Licence

Copyright (C) 2026 Amanda Hariette Scott.

The project's own code (loader, `userland/`, `tools/`, build scripts,
Makefiles, configuration fragments and the root filesystem overlay) is
licensed under the GNU General Public License, version 3 or (at your
option) any later version; see `LICENSE`. Each file carries an
`SPDX-License-Identifier: GPL-3.0-or-later` line.

Exceptions:

- Kernel patches in `kernel/patches/` are GPL-2.0-only, as the kernel
  requires, and say so in their own SPDX headers.
- Patches to Buildroot and its packages (`rootfs/buildroot-patches/`,
  `rootfs/patches/`) follow the licence of the code they patch.
- `third_party/libdragon` keeps its own licences.
