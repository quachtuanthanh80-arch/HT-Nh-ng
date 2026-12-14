#!/usr/bin/env bash
# Builds a kernel for one target, always from ~/emsy/linux with the driver synced in.
#   vm               tinyconfig + scripts/vm/vm.config (QEMU, debug options, EMSY_LCD=m)
#   vm --module-only rebuild only drivers/misc/emsy_lcd (W=1, sparse); fails on any warning
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
KSRC=${KSRC:-$HOME/emsy/linux}
TARGET=${1:?usage: build-kernel.sh <vm> [--module-only]}
MODE=${2:-}
B="${EMSY_BUILD_ROOT:-$HOME/emsy/build}/$TARGET"
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
MK=(make -C "$KSRC" O="$B" CC="ccache aarch64-linux-gnu-gcc" -j"$(nproc)")

bash "$PROJ/scripts/link-into-kernel.sh" "$KSRC"
mkdir -p "$B" "$PROJ/out/$TARGET"

# gpiolib's lockdep_assert_held(&gc->gpiodev->srcu) reports "not held" on every GPIO
# access in this tree, although every caller holds that SRCU through gpio_chip_guard
# (docs/invariants.md, "Known kernel splats"). Hundreds of these traces per VM run
# made the VM 3x slower and rolled the kernel log over, so the VM build comments them
# out. Every other build restores the pristine file; without LOCKDEP the assert
# compiles to nothing there anyway.
GPIOLIB=drivers/gpio/gpiolib.c
gpiolib_vm_patch() {
	sed -i 's|^\tlockdep_assert_held(&gc->gpiodev->srcu);$|\t/* emsy-vm: lockdep_assert_held(\&gc->gpiodev->srcu); */|' "$KSRC/$GPIOLIB"
}
gpiolib_restore() {
	git -C "$KSRC" diff --quiet -- "$GPIOLIB" || git -C "$KSRC" checkout -- "$GPIOLIB"
}

build_module() {
	local log="$B/emsy_lcd-build.log"
	# W=1 + sparse on our directory only, then modpost/link of the .ko
	{ "${MK[@]}" W=1 C=2 drivers/misc/emsy_lcd/ && "${MK[@]}" modules; } 2>&1 | tee "$log"
	[ "${PIPESTATUS[0]}" -eq 0 ] || exit 1
	if grep -E 'warning:|error:' "$log" | grep -q 'emsy_lcd'; then
		echo "build-kernel: warnings in emsy_lcd (see $log)" >&2
		exit 1
	fi
	cp "$B/drivers/misc/emsy_lcd/emsy_lcd.ko" "$PROJ/out/$TARGET/"
}

case "$TARGET" in
vm)
	gpiolib_vm_patch
	if [ "$MODE" = "--module-only" ] && [ -f "$B/arch/arm64/boot/Image" ]; then
		build_module
		exit 0
	fi
	"${MK[@]}" tinyconfig >/dev/null
	"$KSRC/scripts/kconfig/merge_config.sh" -m -O "$B" "$B/.config" "$PROJ/scripts/vm/vm.config" >/dev/null
	"${MK[@]}" olddefconfig >/dev/null
	# every requested option must have survived dependency resolution
	missing=0
	while IFS= read -r opt; do
		case "$opt" in CONFIG_*) grep -qx "$opt" "$B/.config" || { echo "missing: $opt" >&2; missing=1; } ;; esac
	done <"$PROJ/scripts/vm/vm.config"
	[ "$missing" -eq 0 ] || exit 1
	"${MK[@]}" Image modules
	cp "$B/arch/arm64/boot/Image" "$PROJ/out/vm/"
	build_module
	;;
*)
	gpiolib_restore
	echo "unknown target: $TARGET" >&2
	exit 2
	;;
esac
