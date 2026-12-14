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

probe_ok() { dmesg | grep -q "emsy_lcd: probed (4 data, 4 buttons)"; }

# --- tests (later tasks append above this line) ---
t probe_ok probe_ok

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
	# Splats raised inside gpiolib itself on rpi-6.12.122 (also without our driver);
	# see docs/invariants.md "Known kernel splats". Anything else fails the run.
	# (no backslashes: busybox awk mangles escapes in -v values)
	known='gpiolib.c:455 gpiochip_add_data_with_key|gpiolib.c:184 suspicious rcu_dereference_protected'
	command -v awk >/dev/null || { echo "awk missing in the VM"; return 1; }
	dmesg >/tmp/dmesg
	awk -v known="$known" '
		/BUG:|WARNING:|KASAN|possible circular locking|sleeping function called from invalid context|inconsistent lock state/ {
			if (n > 0 && buf !~ known) print buf
			buf = $0; n = 4; next
		}
		n > 0 { buf = buf "\n" $0; n--; if (n == 0 && buf !~ known) print buf; next }
		END { if (n > 0 && buf !~ known) print buf }' /tmp/dmesg >/tmp/splats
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
