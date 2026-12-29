#!/usr/bin/env bash
# Checks the Pi build outputs: both kernels configured as intended, the module
# kept out of the auto-load tree, the overlay well-formed, no driver warnings.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
B="${EMSY_BUILD_ROOT:-$HOME/emsy/build}"
OUT="$PROJ/out/pi"
fail=0

check() { # check <name> <command...>
	local name="$1"
	shift
	if "$@" >/dev/null 2>&1; then echo "PASS $name"; else echo "FAIL $name"; fail=1; fi
}

check config_module grep -qx 'CONFIG_EMSY_LCD=m' "$B/pi-m/.config"
check config_builtin grep -qx 'CONFIG_EMSY_LCD=y' "$B/pi-y/.config"
check builtin_symbol grep -q ' emsy_lcd_probe$' "$B/pi-y/System.map"
check images_present test -s "$OUT/kernel8-mod.img" -a -s "$OUT/kernel8-builtin.img"
check module_vermagic sh -c "modinfo -F vermagic '$OUT/emsy_lcd.ko' | grep -q -- '-emsy-mod'"
check module_is_plain_elf sh -c "[ \"\$(head -c 4 '$OUT/emsy_lcd.ko' | od -An -tx1 | tr -d ' ')\" = 7f454c46 ]"
check no_symlinks_in_payload sh -c "[ -d '$OUT/modules-mod' ] && [ -z \"\$(find '$OUT' -type l)\" ]"
check config_debugfs grep -qx 'CONFIG_DEBUG_FS=y' "$B/pi-y/.config"
# SD card and root filesystem built in: these kernels boot without an initramfs
check boots_without_initramfs sh -c "for o in MMC_SDHCI_IPROC MMC_BLOCK EXT4_FS; do grep -qx \"CONFIG_\$o=y\" '$B/pi-y/.config' && grep -qx \"CONFIG_\$o=y\" '$B/pi-m/.config' || exit 1; done"
check module_alias sh -c "modinfo -F alias '$OUT/emsy_lcd.ko' | grep -q 'of:N\*T\*Chcmute,emsy-lcd'"
check module_not_autoloaded sh -c "[ -d '$OUT/modules-mod' ] && [ -z \"\$(find '$OUT/modules-mod' -name 'emsy_lcd.ko*')\" ]"
check builtin_listed sh -c "grep -rq 'emsy_lcd' '$OUT'/modules-builtin/lib/modules/*/modules.builtin"
check overlay_compatible sh -c "fdtdump '$OUT/overlays/emsy-lcd.dtbo' 2>/dev/null | grep -q 'hcmute,emsy-lcd'"
check overlay_fixup_gpio sh -c "fdtdump '$OUT/overlays/emsy-lcd.dtbo' 2>/dev/null | grep -A3 '__fixups__' | grep -q 'gpio'"
check no_driver_warnings sh -c "ls '$B'/pi-*/emsy_lcd-build.log && ! grep -hE 'warning:|error:' '$B'/pi-*/emsy_lcd-build.log | grep -q emsy_lcd"
exit $fail
