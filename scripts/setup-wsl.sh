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
echo "kernel source: $(make -s -C "$KSRC" kernelversion)"

# Static aarch64 busybox for the QEMU initramfs (the distro busybox is x86_64).
BB=${BB:-$HOME/emsy/busybox}
if [ ! -x "$BB/busybox" ] || ! file "$BB/busybox" | grep -q 'ARM aarch64'; then
	[ -d "$BB/.git" ] || git clone --depth=1 --branch 1_37_0 https://git.busybox.net/busybox "$BB"
	make -C "$BB" -s defconfig
	sed -i -e 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' \
		-e 's/^CONFIG_TC=y/# CONFIG_TC is not set/' \
		-e 's/^CONFIG_SHA1_HWACCEL=y/# CONFIG_SHA1_HWACCEL is not set/' \
		-e 's/^CONFIG_SHA256_HWACCEL=y/# CONFIG_SHA256_HWACCEL is not set/' "$BB/.config"
	make -C "$BB" -s CROSS_COMPILE=aarch64-linux-gnu- -j"$(nproc)" busybox
fi
echo "busybox: $(file -b "$BB/busybox" | cut -d, -f1-2)"
