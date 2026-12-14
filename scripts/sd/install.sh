#!/usr/bin/env bash
# One-time setup on the Pi (stock kernel, first boot in the lab):
#   sudo bash /boot/firmware/emsy/install.sh
# Installs both kernels' modules, the demo programs and the lcd-menu service,
# then reboots into the kernel with the driver built in. Safe to run again.
set -euo pipefail
[ "$(id -u)" -eq 0 ] || { echo "run it with sudo" >&2; exit 1; }
HERE="$(cd "$(dirname "$0")" && pwd)"

for t in mod builtin; do
	# /lib is a symlink to /usr/lib on Raspberry Pi OS: never replace it
	tar -xzf "$HERE/modules-$t.tar.gz" -C /lib/modules --keep-directory-symlink --no-same-owner
done
for v in /lib/modules/*-emsy-*; do
	depmod "$(basename "$v")"
done

install -D -m 0644 "$HERE/emsy_lcd.ko" /opt/emsy/emsy_lcd.ko
install -m 0755 "$HERE"/bin/* /usr/local/bin/
install -m 0644 "$HERE/lcd-menu.service" /etc/systemd/system/lcd-menu.service
systemctl daemon-reload
systemctl enable lcd-menu.service
timedatectl set-timezone Asia/Ho_Chi_Minh || true

echo "installed; rebooting into the built-in kernel"
bash "$HERE/switch-kernel.sh" builtin
