#!/usr/bin/env bash
# One-time WSL/CI setup: packages (needs sudo), kernel source, aarch64 busybox.
# Usage: bash scripts/setup-wsl.sh [--no-apt] [--no-busybox]
#   --no-apt      skip the package install (no sudo needed)
#   --no-busybox  skip the busybox build (only the QEMU tests need it)
set -euo pipefail
apt=1
busybox=1
for arg in "$@"; do
	case "$arg" in
	--no-apt) apt=0 ;;
	--no-busybox) busybox=0 ;;
	*) echo "unknown option: $arg" >&2; exit 2 ;;
	esac
done

PKGS=(build-essential gcc-aarch64-linux-gnu bc bison flex libssl-dev libncurses-dev
      git device-tree-compiler qemu-system-arm busybox-static cpio rsync kmod
      ccache sparse cppcheck shellcheck cbmc gcovr libelf-dev python3 file)
if [ "$apt" -eq 1 ]; then
	missing=()
	for p in "${PKGS[@]}"; do dpkg -s "$p" >/dev/null 2>&1 || missing+=("$p"); done
	if [ "${#missing[@]}" -gt 0 ]; then
		sudo apt-get update
		sudo apt-get install -y "${missing[@]}"
	fi
fi

# clone_ref <url> <ref> <dir>: shallow clone of one branch/tag, retried (CI networks are flaky)
clone_ref() {
	local i
	for i in 1 2 3; do
		rm -rf -- "${3:?}"
		if git clone --depth=1 --branch "$2" "$1" "$3"; then
			return 0
		fi
		echo "clone of $1 failed (attempt $i)" >&2
		sleep $((i * 10))
	done
	return 1
}

KSRC=${KSRC:-$HOME/emsy/linux}
if [ ! -d "$KSRC/.git" ]; then
	mkdir -p "$(dirname "$KSRC")"
	clone_ref https://github.com/raspberrypi/linux rpi-6.12.y "$KSRC"
fi
echo "kernel source: $(make -s -C "$KSRC" kernelversion)"

[ "$busybox" -eq 1 ] || exit 0

# Static aarch64 busybox for the QEMU initramfs (the distro busybox is x86_64),
# from the official server, pinned to the commit of tag 1_37_0.
BB=${BB:-$HOME/emsy/busybox}
BB_COMMIT=be7d1b7b1701d225379bc1665487ed0871b592a5
if [ ! -x "$BB/busybox" ] || ! file "$BB/busybox" | grep -q 'ARM aarch64'; then
	if [ ! -d "$BB/.git" ]; then
		mkdir -p "$(dirname "$BB")"
		clone_ref https://git.busybox.net/busybox 1_37_0 "$BB"
	fi
	got=$(git -C "$BB" rev-parse HEAD)
	if [ "$got" != "$BB_COMMIT" ]; then
		echo "busybox source is $got, expected $BB_COMMIT (tag 1_37_0); refusing to build" >&2
		exit 1
	fi
	make -C "$BB" -s defconfig
	sed -i -e 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' \
		-e 's/^CONFIG_TC=y/# CONFIG_TC is not set/' \
		-e 's/^CONFIG_SHA1_HWACCEL=y/# CONFIG_SHA1_HWACCEL is not set/' \
		-e 's/^CONFIG_SHA256_HWACCEL=y/# CONFIG_SHA256_HWACCEL is not set/' "$BB/.config"
	make -C "$BB" -s CROSS_COMPILE=aarch64-linux-gnu- -j"$(nproc)" busybox
fi
echo "busybox: $(file -b "$BB/busybox" | cut -d, -f1-2)"
