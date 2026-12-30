#!/usr/bin/env bash
# Tests install-sdcard.sh and switch-kernel.sh against a fake boot partition.
set -u
PROJ="$(cd "$(dirname "$0")/../.." && pwd)"
SD="$PROJ/scripts/sd"
fail=0
t() { # t <name> <command...>
	local name="$1"
	shift
	if "$@" >/dev/null 2>&1; then echo "PASS $name"; else echo "FAIL $name"; fail=1; fi
}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
boot="$tmp/boot"
payload="$tmp/payload"
mkdir -p "$boot" "$payload/overlays" "$payload/modules-mod/lib/modules/6.12.0-emsy-mod" \
	"$payload/modules-builtin/lib/modules/6.12.0-emsy-builtin" "$payload/bin"
cp "$PROJ/test/fixtures/config.txt" "$boot/config.txt"
for f in kernel8-mod.img kernel8-builtin.img emsy_lcd.ko overlays/emsy-lcd.dtbo bin/lcd_menu bin/lcd_test bin/btn_dump bin/lcd_lat bin/gpio_edges; do
	echo "$f" >"$payload/$f"
done
touch "$payload/modules-mod/lib/modules/6.12.0-emsy-mod/modules.dep" \
	"$payload/modules-builtin/lib/modules/6.12.0-emsy-builtin/modules.builtin"

# shellcheck disable=SC2317,SC2329  # called through t() (old/new shellcheck codes)
run_install() { PI_OUT="$payload" USER_BIN="$payload/bin" bash "$SD/install-sdcard.sh" "$boot"; }

t install_first run_install
t install_again run_install
t kernels_copied test -s "$boot/kernel8-mod.img" -a -s "$boot/kernel8-builtin.img"
t overlay_copied test -s "$boot/overlays/emsy-lcd.dtbo"
t payload_dir test -s "$boot/emsy/emsy_lcd.ko" -a -s "$boot/emsy/bin/lcd_menu" -a -s "$boot/emsy/install.sh" \
	-a -s "$boot/emsy/switch-kernel.sh" -a -s "$boot/emsy/lcd-menu.service"
t measure_tools test -s "$boot/emsy/bin/lcd_lat" -a -s "$boot/emsy/bin/gpio_edges" -a -s "$boot/emsy/measure.sh" \
	-a -s "$boot/emsy/emsy-measure-insmod.service"
t module_tarballs sh -c "tar -tzf '$boot/emsy/modules-mod.tar.gz' | grep -q 6.12.0-emsy-mod && tar -tzf '$boot/emsy/modules-builtin.tar.gz' | grep -q 6.12.0-emsy-builtin"
t overlay_once sh -c "[ \$(grep -cx 'dtoverlay=emsy-lcd' '$boot/config.txt') -eq 1 ]"
t uart_once sh -c "[ \$(grep -cx 'enable_uart=1' '$boot/config.txt') -eq 1 ]"
t no_kernel_line sh -c "! grep -q '^kernel=' '$boot/config.txt'"
t stock_lines_kept grep -qx 'dtoverlay=vc4-kms-v3d' "$boot/config.txt"

export CONFIG_TXT="$boot/config.txt"
t switch_mod bash "$SD/switch-kernel.sh" mod --no-reboot
t one_kernel_mod sh -c "[ \$(grep -c '^kernel=' '$boot/config.txt') -eq 1 ] && grep -qx 'kernel=kernel8-mod.img' '$boot/config.txt'"
t switch_builtin bash "$SD/switch-kernel.sh" builtin --no-reboot
t one_kernel_builtin sh -c "[ \$(grep -c '^kernel=' '$boot/config.txt') -eq 1 ] && grep -qx 'kernel=kernel8-builtin.img' '$boot/config.txt'"
t switch_stock bash "$SD/switch-kernel.sh" stock --no-reboot
t no_kernel_after_stock sh -c "! grep -q '^kernel=' '$boot/config.txt'"
t switch_rejects_bad sh -c "! bash '$SD/switch-kernel.sh' bogus --no-reboot"
t kernel_line_under_all sh -c "bash '$SD/switch-kernel.sh' mod --no-reboot && awk '/^\[/{s=\$0} /^kernel=/{print s}' '$boot/config.txt' | grep -qx '\[all\]'"
exit $fail
