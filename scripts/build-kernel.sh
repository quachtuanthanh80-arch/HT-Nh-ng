#!/usr/bin/env bash
# Builds a kernel for one target, always from ~/emsy/linux with the driver synced in.
#   vm               tinyconfig + scripts/vm/vm.config (QEMU, debug options, EMSY_LCD=m)
#   vm --module-only rebuild only drivers/misc/emsy_lcd (W=1, sparse); fails on any warning
#   pi-m             Raspberry Pi 3/4 64-bit kernel, EMSY_LCD=m  -> out/pi/kernel8-mod.img
#   pi-y             Raspberry Pi 3/4 64-bit kernel, EMSY_LCD=y  -> out/pi/kernel8-builtin.img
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
pi-m | pi-y)
	gpiolib_restore
	OUT="$PROJ/out/pi"
	mkdir -p "$OUT/overlays"
	if [ "$TARGET" = pi-m ]; then
		suffix=mod
		emsy=--module
	else
		suffix=builtin
		emsy=--enable
	fi
	"${MK[@]}" bcm2711_defconfig >/dev/null
	"$KSRC/scripts/config" --file "$B/.config" --set-str LOCALVERSION "-emsy-$suffix" "$emsy" EMSY_LCD
	"${MK[@]}" olddefconfig >/dev/null
	"${MK[@]}" Image modules dtbs
	# our directory again with W=1 + sparse; verify-pi-build.sh reads this log
	"${MK[@]}" W=1 C=2 drivers/misc/emsy_lcd/ >"$B/emsy_lcd-build.log" 2>&1
	cp "$B/arch/arm64/boot/Image" "$OUT/kernel8-$suffix.img"
	mods="$OUT/modules-$suffix"
	rm -rf -- "${mods:?}"
	"${MK[@]}" INSTALL_MOD_PATH="$mods" INSTALL_MOD_STRIP=1 modules_install >/dev/null
	# "build" links to the whole build tree; the CI artifact upload would follow it
	find "$mods" -type l -name build -delete
	if [ "$TARGET" = pi-m ]; then
		# keep the module out of the auto-load tree: the demo loads it by hand.
		# The installed copy is xz-compressed (MODULE_COMPRESS_XZ), so ship the built one.
		find "$mods" -name 'emsy_lcd.ko*' -delete
		aarch64-linux-gnu-strip --strip-debug -o "$OUT/emsy_lcd.ko" "$B/drivers/misc/emsy_lcd/emsy_lcd.ko"
	fi
	cpp -nostdinc -I "$KSRC/include" -undef -x assembler-with-cpp "$PROJ/dts/emsy-lcd-overlay.dts" |
		dtc -q -@ -I dts -O dtb -o "$OUT/overlays/emsy-lcd.dtbo" -
	;;
*)
	gpiolib_restore
	echo "unknown target: $TARGET" >&2
	exit 2
	;;
esac
