#!/usr/bin/env bash
# Puts everything the lab needs on the SD card's boot (FAT) partition, from WSL.
# Run after Raspberry Pi Imager wrote "Raspberry Pi OS Lite (64-bit)" with SSH enabled.
#   bash scripts/sd/install-sdcard.sh /mnt/e        (the boot partition, e.g. drive E:)
# Windows cannot write the Pi's ext4 root partition, so the rest is done once on the
# Pi by /boot/firmware/emsy/install.sh. The stock kernel still boots first: this
# script never sets "kernel=".
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/../.." && pwd)"
BOOT=${1:?usage: install-sdcard.sh <boot-partition-dir>}
PI_OUT=${PI_OUT:-$PROJ/out/pi}
USER_BIN=${USER_BIN:-$PROJ/user/build/aarch64}
[ -f "$BOOT/config.txt" ] || { echo "$BOOT does not look like a Pi boot partition (no config.txt)" >&2; exit 1; }

cp "$PI_OUT/kernel8-mod.img" "$PI_OUT/kernel8-builtin.img" "$BOOT/"
mkdir -p "$BOOT/overlays" "$BOOT/emsy/bin"
cp "$PI_OUT/overlays/emsy-lcd.dtbo" "$BOOT/overlays/"

for t in mod builtin; do
	tar -czf "$BOOT/emsy/modules-$t.tar.gz" -C "$PI_OUT/modules-$t/lib/modules" \
		--exclude='./*/build' --exclude='./*/source' .
done
cp "$PI_OUT/emsy_lcd.ko" "$BOOT/emsy/"
for f in lcd_menu lcd_test btn_dump lcd_lat gpio_edges; do cp "$USER_BIN/$f" "$BOOT/emsy/bin/"; done
for f in lcd-menu.service install.sh switch-kernel.sh measure.sh emsy-measure-insmod.service; do
	cp "$PROJ/scripts/sd/$f" "$BOOT/emsy/"
done

# config.txt: overlay + serial console, once, in the [all] section
cfg="$BOOT/config.txt"
add_line() {
	grep -qx "$1" "$cfg" && return 0
	if [ "$(grep -E '^\[' "$cfg" | tail -n 1)" != "[all]" ]; then
		printf '\n[all]\n' >>"$cfg"
	fi
	[ -z "$(tail -c 1 "$cfg")" ] || printf '\n' >>"$cfg"
	printf '%s\n' "$1" >>"$cfg"
}
add_line 'dtoverlay=emsy-lcd'
add_line 'enable_uart=1'
echo "SD card ready. On the Pi: sudo bash /boot/firmware/emsy/install.sh"
