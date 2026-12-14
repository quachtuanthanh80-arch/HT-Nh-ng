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

# --- tests (later tasks append above this line) ---
t probe_ok probe_ok
t init_sequence init_sequence
t write_text write_text
t write_controls write_controls
t write_overflow write_overflow
t dev_mode dev_mode
t lcd_test_nobuttons lcd_test_nobuttons
t glyph_cgram_addr glyph_cgram_addr

# --- must stay last: no kernel splat may have happened during the run ---
splat_check() {
	if [ -w /sys/kernel/debug/kmemleak ]; then
		echo scan >/sys/kernel/debug/kmemleak
		sleep 6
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
