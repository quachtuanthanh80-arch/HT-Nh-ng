#!/bin/sh
# Runs inside the QEMU VM (busybox sh). Prints PASS/FAIL per test and a final verdict.
# shellcheck disable=SC3043  # busybox sh supports local
FAILED=0

t() { # t <name> <command...>
	local name="$1"
	shift
	if "$@" >/tmp/t.out 2>&1; then
		echo "PASS $name"
	else
		echo "FAIL $name"
		sed 's/^/    /' /tmp/t.out | head -80
		FAILED=1
	fi
}

# Path of the gpio-sim "pull" attribute for line N of bank0.
sim_line() {
	for p in /sys/devices/platform/*gpio-sim*/gpiochip*/sim_gpio"$1"; do echo "$p"; return; done
}

probe_ok() { dmesg -s 16777216 | grep -q "emsy_lcd: probed (4 data, 4 buttons)"; }

# --- LCD (xfer log: "N x" init nibble, "C xx" command, "D xx" data) ---
XFER=/sys/kernel/debug/emsy_lcd/xfer
xfer_clear() { echo 1 >"$XFER"; }
xfer_is() { printf '%s\n' "$@" >/tmp/want && diff /tmp/want "$XFER"; }

init_sequence() {
	head -n 8 "$XFER" >/tmp/got
	printf '%s\n' 'N 3' 'N 3' 'N 3' 'N 2' 'C 28' 'C 0C' 'C 01' 'C 06' | diff - /tmp/got
}
write_text() { xfer_clear && printf 'Hi' >/dev/lcd && xfer_is 'D 48' 'D 69'; }
write_controls() { xfer_clear && printf '\fA\nB' >/dev/lcd && xfer_is 'C 01' 'D 41' 'C C0' 'D 42'; }
write_overflow() {
	xfer_clear && printf '\f%020d' 0 >/dev/lcd || return 1
	[ "$(grep -c '^D ' "$XFER")" -eq 16 ] && [ "$(grep -c . "$XFER")" -eq 17 ]
}
lcd_test_nobuttons() { lcd_test --no-buttons; }
glyph_cgram_addr() { xfer_clear && lcd_test --no-buttons >/dev/null && grep -qx 'C 78' "$XFER"; }
dev_mode() { [ "$(stat -c %a /dev/lcd)" = 666 ]; }

# --- buttons: bank0 lines 8..11 = UP, DOWN, OK, BACK; "d" presses (pull-down), "u" releases ---
# btn_dump prints "button pressed timestamp_ns"; fields() keeps the first two.
fields() { cut -d' ' -f1,2; }
drain_is() { btn_dump --drain | fields >/tmp/got && printf '%s\n' "$@" | diff - /tmp/got; }
drain_empty() { [ -z "$(btn_dump --drain)" ]; }

press_release() {
	btn_dump -n 2 -t 3000 >/tmp/pr &
	bp=$!
	sleep 0.3
	sim_bounce 8 d:100 && sim_bounce 8 u:100
	wait "$bp" || return 1
	fields </tmp/pr >/tmp/pr2 && printf '0 1\n0 0\n' | diff - /tmp/pr2
}
# Five edges as fast as the VM can make them. On real hardware that is one press.
# The debug VM can stretch them past the 20 ms window, so the rule checked is the
# spec's: first event is the press, any later event comes >= 20 ms after it,
# and the button ends up pressed.
bounce_single_press() {
	sim_bounce 9 dudud:0
	sleep 0.1
	btn_dump --drain >/tmp/bo
	cat /tmp/bo
	awk 'NR == 1 { if ($1 != 1 || $2 != 1) bad = 1; t0 = $3 }
	     NR > 1 && $3 - t0 < 20000000 { bad = 1 }
	     { last = $2 }
	     END { if (NR == 0 || last != 1) bad = 1; exit bad }' /tmp/bo
	first=$?
	sim_bounce 9 u:100
	drain_is '1 0' && [ "$first" -eq 0 ]
}
short_tap() { sim_bounce 10 du:5 && sleep 0.1 && drain_is '2 1' '2 0'; }
overflow_keeps_newest() {
	drain_empty || return 1
	sim_bounce 11 dudududududududududududududududududududu:40 || return 1
	sleep 0.1
	btn_dump --drain >/tmp/of
	[ "$(wc -l </tmp/of)" -eq 32 ] && tail -n 1 /tmp/of | fields | grep -qx '3 0'
}
timestamps_monotonic() {
	[ -s /tmp/pr ] && [ -s /tmp/of ] || return 1
	awk 'NR > 1 && $3 < prev { bad = 1 } $3 == 0 { bad = 1 } { prev = $3 } END { exit bad }' /tmp/pr /tmp/of
}
# The shell itself holds /dev/buttons open on fd 3, like a running lcd_menu would.
busy_message() {
	exec 3</dev/buttons || return 1
	lcd_test --no-buttons >/tmp/bm 2>&1
	rc=$?
	exec 3<&-
	echo "lcd_test rc=$rc"
	cat /tmp/bm
	[ "$rc" -eq 3 ] && grep -q '/dev/buttons busy: stop lcd-menu first (sudo systemctl stop lcd-menu)' /tmp/bm
}
# wait (up to 10 s) until file $1 contains $2
wait_for() { i=0; while ! grep -q "$2" "$1" 2>/dev/null; do i=$((i + 1)); [ "$i" -gt 100 ] && return 1; sleep 0.1; done; }
lcd_test_interactive() {
	lcd_test >/tmp/lt 2>&1 &
	lp=$!
	for b in "UP 8" "DOWN 9" "OK 10" "BACK 11"; do
		name=${b% *}
		line=${b#* }
		wait_for /tmp/lt "Bam $name" || { kill "$lp"; cat /tmp/lt; return 1; }
		sim_bounce "$line" du:60
	done
	wait "$lp" || { cat /tmp/lt; return 1; }
	grep -q 'PASS btn_back' /tmp/lt
}
# --- lcd_menu ---
# The debug VM is slow (~50 ms per LCD byte), so wait for what was drawn, not for a fixed time.
tap() { sim_bounce "$1" d:60 && sim_bounce "$1" u:60; }
wait_xfer() { i=0; while ! grep -qx "$1" "$XFER"; do i=$((i + 1)); [ "$i" -gt 150 ] && return 1; sleep 0.1; done; }
start_menu() { xfer_clear; lcd_menu & mp=$!; wait_xfer 'D 3E' || { echo "menu never drew '>'"; return 1; }; }
stop_menu() { kill "$mp" 2>/dev/null; wait "$mp" 2>/dev/null; }

menu_smoke() {
	start_menu || { stop_menu; return 1; }
	tap 9 && tap 10 # DOWN, OK -> resources
	ok=0
	wait_xfer 'D 43' && wait_xfer 'D 50' && wait_xfer 'D 55' && ok=1 # "CPU"
	tap 11 # BACK
	stop_menu
	[ "$ok" -eq 1 ] || { echo "CPU line not drawn"; tail -n 40 "$XFER"; return 1; }
}
menu_idle_quiet() {
	start_menu || { stop_menu; return 1; }
	tap 10 # OK on item 1 -> clock
	wait_xfer 'D 3A' || { stop_menu; echo "clock never drawn"; return 1; } # ':'
	sleep 0.5
	xfer_clear
	sleep 2
	d=$(grep -c '^D ' "$XFER")
	tap 11
	stop_menu
	echo "data bytes in 2 s: $d"
	[ "$d" -ge 1 ] && [ "$d" -le 16 ]
}
# DOWN as often as needed, then OK: opens menu item $1 (counted from 0).
open_item() { n=$1; while [ "$n" -gt 0 ]; do tap 9; n=$((n - 1)); done; tap 10; }
second_line_is_b() { grep -x -A1 'C C0' "$XFER" | grep -qx 'D 42'; }
# A full round: UP (player A) is pressed before DOWN (player B).
menu_duel() {
	start_menu || { stop_menu; return 1; }
	open_item 2
	ok=0
	if wait_xfer 'D 3A'; then # ':' of "OK: bat dau"
		tap 10
		wait_xfer 'D 21' && sleep 0.5 && xfer_clear && # '!' of "BAM!"
			sim_bounce 8 d:0 && sim_bounce 9 d:0 &&
			wait_xfer 'D 6D' && second_line_is_b && ok=1 # "B cham hon ..."
	fi
	sim_bounce 8 u:0
	sim_bounce 9 u:50
	tap 11
	stop_menu
	[ "$ok" -eq 1 ] || { echo "no duel result"; tail -n 60 "$XFER"; return 1; }
}
menu_latency() {
	start_menu || { stop_menu; return 1; }
	open_item 3
	ok=0
	if wait_xfer 'D 2F'; then # '/' of "Bam UP/DOWN/OK"
		sleep 0.5
		xfer_clear
		tap 8
		wait_xfer 'D 58' && [ "$(grep -c '^D ' "$XFER")" -ge 32 ] && ok=1 # 'X' of "MAX", after a full redraw
	fi
	tap 11
	stop_menu
	[ "$ok" -eq 1 ] || { echo "no latency numbers"; tail -n 60 "$XFER"; return 1; }
}

# --- lcd_lat: one CSV row per press; the 2nd and 3rd press wait for the 1st redraw ---
lat_csv() {
	lcd_lat -n 3 >/tmp/lat 2>&1 &
	lp=$!
	wait_for /tmp/lat '^seq,' || { kill "$lp"; cat /tmp/lat; return 1; }
	sim_bounce 8 du:30
	sim_bounce 9 d:0
	sim_bounce 10 d:0
	sim_bounce 9 u:0
	sim_bounce 10 u:30
	wait "$lp" || { cat /tmp/lat; return 1; }
	cat /tmp/lat
	awk -F, 'NR == 1 { if ($0 != "seq,button,irq_ns,read_ns,done_ns") bad = 1; next }
	     { if ($1 != NR - 1 || $2 != NR - 2 || $3 + 0 == 0) bad = 1
	       if ($3 > $4 || $4 > $5 || $4 < done) bad = 1; done = $5 }
	     END { if (NR != 4) bad = 1; exit bad }' /tmp/lat
}
lat_quiet_exit() {
	lcd_lat -q 500 >/tmp/lq || return 1
	[ "$(cat /tmp/lq)" = "seq,button,irq_ns,read_ns,done_ns" ]
}
# --- gpio_edges: every level change of the raw line, with the driver detached ---
CHIP() { for p in /sys/devices/platform/*gpio-sim*/gpiochip*; do echo "/dev/${p##*/}"; return; done; }
edges_busy_line() {
	gpio_edges -c "$(CHIP)" -l 8,9,10,11 -q 100 >/tmp/eb 2>&1
	rc=$?
	echo "rc=$rc"
	cat /tmp/eb
	[ "$rc" -eq 2 ] && grep -q 'in use' /tmp/eb
}
edges_unknown_chip() {
	gpio_edges -c nochip -l 8 -q 100 >/tmp/ec 2>&1
	rc=$?
	cat /tmp/ec
	[ "$rc" -eq 2 ] && grep -q 'gpio-sim' /tmp/ec # lists the chips that exist
}
unbind_edges_rebind() {
	D=/sys/bus/platform/drivers/emsy_lcd
	echo emsy-lcd >"$D/unbind" || return 1
	[ ! -e /dev/lcd ] || return 1
	label=$(gpio_edges -c nochip -l 8 -q 100 2>&1 | grep 'gpio-sim' | cut -d'"' -f2)
	gpio_edges -c "$label" -l 8,9,10,11 -q 1500 >/tmp/ed 2>&1 &
	ep=$!
	ok=1
	wait_for /tmp/ed '^gpio,' && sim_bounce 8 dududu:20 && sim_bounce 11 du:20 || ok=0
	wait "$ep" || ok=0
	cat /tmp/ed
	printf '8,0\n8,1\n8,0\n8,1\n8,0\n8,1\n11,0\n11,1\n' >/tmp/ew
	tail -n +2 /tmp/ed | cut -d, -f1,2 | diff /tmp/ew - || ok=0
	awk -F, 'NR > 1 { if ($3 <= prev) bad = 1; prev = $3 } END { exit bad }' /tmp/ed || ok=0
	echo emsy-lcd >"$D/bind" || return 1
	[ -e /dev/lcd ] && [ -e /dev/buttons ] && [ "$ok" -eq 1 ]
}

rmmod_insmod() {
	rmmod emsy_lcd && [ ! -e /dev/lcd ] && insmod /emsy_lcd.ko && [ -e /dev/buttons ] && [ -e /dev/lcd ]
}

# --- tests (later tasks append above this line) ---
t probe_ok probe_ok
t init_sequence init_sequence
t write_text write_text
t write_controls write_controls
t write_overflow write_overflow
t dev_mode dev_mode
t lcd_test_nobuttons lcd_test_nobuttons
t glyph_cgram_addr glyph_cgram_addr
t press_release press_release
t bounce_single_press bounce_single_press
t short_tap short_tap
t overflow_keeps_newest overflow_keeps_newest
t timestamps_monotonic timestamps_monotonic
t busy_message busy_message
t lcd_test_interactive lcd_test_interactive
t menu_smoke menu_smoke
t menu_idle_quiet menu_idle_quiet
t menu_duel menu_duel
t menu_latency menu_latency
t lat_csv lat_csv
t lat_quiet_exit lat_quiet_exit
t edges_busy_line edges_busy_line
t edges_unknown_chip edges_unknown_chip
t unbind_edges_rebind unbind_edges_rebind
t rmmod_insmod rmmod_insmod

# --- must stay last: no kernel splat may have happened during the run ---
splat_check() {
	if [ -w /sys/kernel/debug/kmemleak ]; then
		echo scan >/sys/kernel/debug/kmemleak
		sleep 1
		echo scan >/sys/kernel/debug/kmemleak
		cat /sys/kernel/debug/kmemleak >/tmp/kmemleak
	else
		: >/tmp/kmemleak
	fi
	# Splats raised inside gpiolib itself on this kernel tree (they fire without
	# our driver too); /tests/known_splats.txt holds their exact locations as
	# fixed strings, see docs/invariants.md "Known kernel splats".
	command -v awk >/dev/null || { echo "awk missing in the VM"; return 1; }
	[ -s /tests/known_splats.txt ] || { echo "known_splats.txt missing"; return 1; }
	dmesg -s 16777216 >/tmp/dmesg
	# the log must still start at boot, or earlier splats may have been overwritten
	grep -q "Booting Linux" /tmp/dmesg || { echo "kernel log rolled over; raise CONFIG_LOG_BUF_SHIFT"; return 1; }
	awk '
		function isknown(b,   i) { for (i = 1; i <= k; i++) if (index(b, known[i])) return 1; return 0 }
		NR == FNR { if ($0 != "") known[++k] = $0; next }
		/BUG:|WARNING:|KASAN|possible circular locking|sleeping function called from invalid context|inconsistent lock state/ {
			if (n > 0 && !isknown(buf)) print buf
			buf = $0; n = 4; next
		}
		n > 0 { buf = buf "\n" $0; n--; if (n == 0 && !isknown(buf)) print buf; next }
		END { if (n > 0 && !isknown(buf)) print buf }' /tests/known_splats.txt /tmp/dmesg >/tmp/splats
	if [ -s /tmp/splats ]; then
		cat /tmp/splats
		return 1
	fi
	if grep -q "unreferenced object" /tmp/kmemleak; then
		cat /tmp/kmemleak
		return 1
	fi
}
t splat_check splat_check
if [ "$FAILED" -eq 0 ]; then
	echo "NO KERNEL SPLATS"
	echo "ALL VM TESTS PASSED"
else
	echo "SOME VM TESTS FAILED"
fi
