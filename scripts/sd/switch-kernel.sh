#!/usr/bin/env bash
# Chooses which kernel the Pi boots next and reboots.
#   switch-kernel.sh builtin   driver compiled into the kernel  ("Tot")
#   switch-kernel.sh mod       driver as a module, loaded by hand ("Dap ung")
#   switch-kernel.sh stock     Raspberry Pi OS's own kernel
# --no-reboot only edits config.txt. CONFIG_TXT overrides the file (tests).
set -euo pipefail
CONFIG_TXT=${CONFIG_TXT:-/boot/firmware/config.txt}
case "${1:-}" in
builtin) line='kernel=kernel8-builtin.img' ;;
mod) line='kernel=kernel8-mod.img' ;;
stock) line='' ;;
*)
	echo "usage: switch-kernel.sh <builtin|mod|stock> [--no-reboot]" >&2
	exit 2
	;;
esac

sed -i '/^kernel=/d' "$CONFIG_TXT"
if [ -n "$line" ]; then
	if [ "$(grep -E '^\[' "$CONFIG_TXT" | tail -n 1)" != "[all]" ]; then
		printf '\n[all]\n' >>"$CONFIG_TXT"
	fi
	[ -z "$(tail -c 1 "$CONFIG_TXT")" ] || printf '\n' >>"$CONFIG_TXT"
	printf '%s\n' "$line" >>"$CONFIG_TXT"
fi
echo "next boot: ${line:-stock kernel (kernel8.img)}"
if [ "${2:-}" != "--no-reboot" ]; then
	systemctl reboot
fi
