#!/usr/bin/env bash
# One-time WSL/CI setup: packages (needs sudo) + kernel source (no sudo).
# Usage: bash scripts/setup-wsl.sh            (installs packages via sudo, then clones)
#        bash scripts/setup-wsl.sh --no-apt   (only clones the kernel source)
set -euo pipefail
PKGS=(build-essential gcc-aarch64-linux-gnu bc bison flex libssl-dev libncurses-dev
      git device-tree-compiler qemu-system-arm busybox-static cpio rsync kmod
      ccache sparse cppcheck shellcheck cbmc gcovr libelf-dev python3)
if [ "${1:-}" != "--no-apt" ]; then
	missing=()
	for p in "${PKGS[@]}"; do dpkg -s "$p" >/dev/null 2>&1 || missing+=("$p"); done
	if [ "${#missing[@]}" -gt 0 ]; then
		sudo apt-get update
		sudo apt-get install -y "${missing[@]}"
	fi
fi
KSRC=${KSRC:-$HOME/emsy/linux}
if [ ! -d "$KSRC/.git" ]; then
	mkdir -p "$(dirname "$KSRC")"
	git clone --depth=1 --branch rpi-6.12.y https://github.com/raspberrypi/linux "$KSRC"
fi
echo "setup ok: $(make -s -C "$KSRC" kernelversion)"
