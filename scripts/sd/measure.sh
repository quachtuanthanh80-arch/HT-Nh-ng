#!/usr/bin/env bash
# Measures the driver on the real board. Run on the Pi:
#   sudo bash /boot/firmware/emsy/measure.sh idle     press -> LCD latency, CPU idle
#   sudo bash /boot/firmware/emsy/measure.sh load     the same with every CPU busy
#   sudo bash /boot/firmware/emsy/measure.sh bounce   raw level changes of the 4 buttons
#   sudo bash /boot/firmware/emsy/measure.sh boot     when the driver was ready in this boot
#   ... boot-auto-on | boot-auto-off    load the module at boot, needed for "boot" on the module kernel
# The CSV files go to the boot partition, which Windows can read. The menu
# service, the driver and the CPU load are put back however the script ends.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=${OUT:-/boot/firmware/emsy/results}
DRV=${DRV:-/sys/bus/platform/drivers/emsy_lcd}
UNIT_DIR=${UNIT_DIR:-/etc/systemd/system}
BOOT_ID=${BOOT_ID:-/proc/sys/kernel/random/boot_id}
DEVICE=emsy-lcd
CHIP=pinctrl-bcm2711
BTN_LINES=17,27,22,23 # UP, DOWN, OK, BACK
QUIET_MS=15000
UNIT=emsy-measure-insmod.service

mode=${1:-}
case "$mode" in
idle | load | bounce | boot | boot-auto-on | boot-auto-off) ;;
*)
	echo "usage: measure.sh <idle|load|bounce|boot|boot-auto-on|boot-auto-off>" >&2
	exit 2
	;;
esac
[ "$(id -u)" -eq 0 ] || { echo "run it with sudo" >&2; exit 1; }
kernel=$(uname -r)

if [ "$mode" = boot-auto-on ]; then
	cp "$HERE/$UNIT" "$UNIT_DIR/$UNIT"
	systemctl daemon-reload
	systemctl enable "$UNIT"
	echo "the module is now loaded at every boot; undo with: measure.sh boot-auto-off"
	exit 0
fi
if [ "$mode" = boot-auto-off ]; then
	systemctl disable "$UNIT" || true
	rm -f "$UNIT_DIR/$UNIT"
	systemctl daemon-reload
	echo "the module is loaded by hand again"
	exit 0
fi
if [ "$mode" = boot ]; then
	if [[ $kernel == *-emsy-mod* ]] && [ ! -e "$UNIT_DIR/$UNIT" ]; then
		echo "module kernel: run 'measure.sh boot-auto-on' and reboot first (a module loaded by hand says nothing about boot time)" >&2
		exit 1
	fi
	# the first probe of this boot; later ones come from rmmod/insmod or "bounce"
	probed=$(dmesg | awk -F'[][]' '/emsy_lcd: probed/ && !t { gsub(/ /, "", $2); t = $2 } END { print t }')
	[ -n "$probed" ] || { echo "no \"emsy_lcd: probed\" line in the kernel log" >&2; exit 1; }
	boot_id=$(cat "$BOOT_ID")
	mkdir -p "$OUT"
	if grep -qs ",$boot_id," "$OUT/boot.csv"; then
		echo "this boot is already recorded; reboot before the next measurement" >&2
		exit 1
	fi
	[ -s "$OUT/boot.csv" ] || echo "kernel,boot_id,probed_s" >"$OUT/boot.csv"
	echo "$kernel,$boot_id,$probed" >>"$OUT/boot.csv"
	sync
	echo "driver ready after $probed s; boots recorded for this kernel: $(grep -cF "$kernel," "$OUT/boot.csv")"
	exit 0
fi

# --- idle, load, bounce ---
raw=$(mktemp)
load_pids=()
unbound=0
service=$(systemctl is-active lcd-menu || true)
restore() {
	trap '' INT TERM
	if [ "${#load_pids[@]}" -gt 0 ]; then
		kill "${load_pids[@]}" 2>/dev/null || true
		wait "${load_pids[@]}" 2>/dev/null || true
	fi
	if [ "$unbound" -eq 1 ]; then echo "$DEVICE" >"$DRV/bind" || echo "could not attach the driver again; reboot the Pi" >&2; fi
	# "activating": the service is waiting for /dev/lcd to appear
	case "$service" in active | activating) systemctl start lcd-menu || true ;; esac
	rm -f "$raw"
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
systemctl stop lcd-menu

if [ "$mode" = load ]; then
	for ((i = $(nproc); i > 0; i--)); do
		while :; do :; done &
		load_pids+=($!)
	done
fi
if [ "$mode" = bounce ]; then
	if [ -e "$DRV/$DEVICE" ]; then
		unbound=1
		echo "$DEVICE" >"$DRV/unbind"
	fi
	echo "Press and release each button 25 times (100 in all), at least half a second apart."
else
	echo "Press the buttons 100 times, about once a second. Count your own presses."
fi
echo "The measurement ends after $((QUIET_MS / 1000)) seconds without a press."

if [ "$mode" = bounce ]; then
	gpio_edges -c "$CHIP" -l "$BTN_LINES" -q "$QUIET_MS" >"$raw"
else
	lcd_lat -q "$QUIET_MS" >"$raw"
fi

pressed=
until [[ $pressed =~ ^[0-9]+$ ]]; do
	read -r -p "How many times did you press? " pressed || { pressed=unknown; break; }
done
mkdir -p "$OUT"
file="$OUT/$mode-$(date +%Y%m%d-%H%M%S).csv"
{
	echo "# kernel=$kernel"
	echo "# date=$(date -Iseconds)"
	echo "# pressed=$pressed"
	cat "$raw"
} >"$file"
sync
echo "saved $file ($(($(wc -l <"$raw") - 1)) rows)"
