#!/usr/bin/env bash
# Tests scripts/sd/measure.sh with stub tools: what it writes, and that it always
# puts the Pi back (CPU load, driver, menu service), whatever happens.
# shellcheck disable=SC2317,SC2329  # the test functions are called through t()
# shellcheck disable=SC2016  # the stubs' bodies are expanded when the stub runs
set -u
PROJ="$(cd "$(dirname "$0")/../.." && pwd)"
M="$PROJ/scripts/sd/measure.sh"
fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

t() { # t <name>: runs the function of that name in a fresh fake system
	rm -rf "${tmp:?}"/*
	mkdir -p "$tmp/bin" "$tmp/out" "$tmp/drv/emsy-lcd" "$tmp/units"
	echo active >"$tmp/state"
	echo 0 >"$tmp/uid"
	echo 6.12.123-emsy-builtin+ >"$tmp/release"
	echo boot-1 >"$tmp/boot_id"
	printf '[    0.000000] Booting Linux\n[    1.234567] emsy_lcd: probed (4 data, 4 buttons)\n[   50.000000] emsy_lcd: probed (4 data, 4 buttons)\n' >"$tmp/dmesg"
	stub systemctl 'echo "$*" >>"$T/systemctl.log"
case "$1" in
is-active) cat "$T/state"; [ "$(cat "$T/state")" = active ] ;;
stop) echo inactive >"$T/state" ;;
start) echo active >"$T/state" ;;
esac'
	stub id 'cat "$T/uid"'
	stub uname 'cat "$T/release"'
	stub nproc 'echo 2'
	stub dmesg 'cat "$T/dmesg"'
	stub lcd_lat 'cp "$T/state" "$T/state_during"; ps -o pid= --ppid "$PPID" | wc -l >"$T/children"
echo "seq,button,irq_ns,read_ns,done_ns"; echo "1,0,10,20,30"'
	stub gpio_edges 'cat "$T/drv/unbind" >"$T/unbound_during" 2>&1; echo "$*" >"$T/edges_args"
echo "gpio,level,ts_ns"; echo "17,0,10"'
	if "$1" >"$tmp/log" 2>&1; then echo "PASS $1"; else
		echo "FAIL $1"
		sed 's/^/    /' "$tmp/log"
		fail=1
	fi
}
stub() { printf '#!/bin/bash\nT=%q\n%s\n' "$tmp" "$2" >"$tmp/bin/$1"; chmod +x "$tmp/bin/$1"; }
run() { # run <mode> [answer]
	echo "${2-100}" | PATH="$tmp/bin:$PATH" OUT="$tmp/out" DRV="$tmp/drv" UNIT_DIR="$tmp/units" \
		BOOT_ID="$tmp/boot_id" bash "$M" "$1"
}
csv() { cat "$tmp"/out/"$1"-*.csv; }
service_on() { [ "$(cat "$tmp/state")" = active ]; }

idle_writes_csv() {
	run idle && csv idle | grep -qx '# kernel=6.12.123-emsy-builtin+' && csv idle | grep -q '^# date=20' &&
		csv idle | grep -qx '# pressed=100' && csv idle | tail -n 2 | grep -qx '1,0,10,20,30'
}
service_stopped_while_measuring() { run idle && [ "$(cat "$tmp/state_during")" = inactive ] && service_on; }
service_left_stopped_if_it_was() { echo inactive >"$tmp/state" && run idle && ! service_on; }
load_runs_and_stops_its_loops() {
	run idle && idle=$(cat "$tmp/children") && run load && [ "$(cat "$tmp/children")" -eq $((idle + 2)) ] &&
		[ -n "$(csv load)" ] && ! pgrep -f "$M" >/dev/null
}
asks_again_until_a_number() { run idle $'abc\n\n98' && csv idle | grep -qx '# pressed=98'; }
no_answer_keeps_the_data() {
	PATH="$tmp/bin:$PATH" OUT="$tmp/out2" DRV="$tmp/drv" bash "$M" idle </dev/null
	grep -qx '# pressed=unknown' "$tmp"/out2/idle-*.csv
}
restores_after_tool_failure() {
	stub lcd_lat 'touch "$T/ran"; echo "cannot open /dev/buttons" >&2; exit 2'
	! run load && [ -e "$tmp/ran" ] && service_on && [ -z "$(ls "$tmp/out")" ] && ! pgrep -f "$M" >/dev/null
}
restores_after_ctrl_c() {
	stub gpio_edges 'echo "gpio,level,ts_ns"; touch "$T/started"; sleep 20'
	T="$tmp" M="$M" PATH="$tmp/bin:$PATH" OUT="$tmp/out" DRV="$tmp/drv" python3 - <<'PY' || return 1
import os, signal, subprocess, sys, time
t = os.environ["T"]
p = subprocess.Popen(["bash", os.environ["M"], "bounce"], start_new_session=True, stdin=subprocess.DEVNULL)
for _ in range(100):
    if os.path.exists(t + "/started"):
        break
    time.sleep(0.05)
os.killpg(p.pid, signal.SIGINT)
sys.exit(p.wait(timeout=5) != 130)
PY
	service_on && [ "$(cat "$tmp/drv/bind")" = emsy-lcd ] && [ -z "$(ls "$tmp/out")" ]
}
bounce_unbinds_and_rebinds() {
	run bounce && [ "$(cat "$tmp/unbound_during")" = emsy-lcd ] && [ "$(cat "$tmp/drv/bind")" = emsy-lcd ] &&
		service_on && grep -q -- '-c pinctrl-bcm2711 -l 17,27,22,23' "$tmp/edges_args" && csv bounce | grep -qx '17,0,10'
}
# On a real terminal bash rewrites its own variables (LINES, COLUMNS) after every command.
bounce_on_a_terminal() {
	M="$M" PATH="$tmp/bin:$PATH" OUT="$tmp/out" DRV="$tmp/drv" python3 - <<'PY'
import fcntl, os, pty, struct, sys, termios
pid, fd = pty.fork()
if pid == 0:
    os.execvp("bash", ["bash", "-c", 'sleep 0.3; exec bash "$M" bounce'])
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 40, 100, 0, 0))
os.write(fd, b"100\n")
try:
    while os.read(fd, 1024):
        pass
except OSError:
    pass
sys.exit(os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]))
PY
	cat "$tmp/edges_args"
	grep -q -- '-l 17,27,22,23' "$tmp/edges_args"
}
bounce_without_driver() {
	rmdir "$tmp/drv/emsy-lcd" && run bounce && [ ! -e "$tmp/drv/unbind" ] && [ ! -e "$tmp/drv/bind" ]
}
boot_row() {
	run boot && printf 'kernel,boot_id,probed_s\n6.12.123-emsy-builtin+,boot-1,1.234567\n' | diff - "$tmp/out/boot.csv"
}
boot_same_boot_refused() {
	run boot && ! run boot && [ "$(wc -l <"$tmp/out/boot.csv")" -eq 2 ] &&
		echo boot-2 >"$tmp/boot_id" && run boot && [ "$(wc -l <"$tmp/out/boot.csv")" -eq 3 ]
}
boot_without_probe_line() { echo '[ 1.0] nothing' >"$tmp/dmesg" && ! run boot && grep -q 'no "emsy_lcd: probed"' "$tmp/log" &&
	[ ! -e "$tmp/out/boot.csv" ]; }
boot_module_needs_auto_load() {
	echo 6.12.123-emsy-mod+ >"$tmp/release"
	! run boot && [ ! -e "$tmp/out/boot.csv" ] && run boot-auto-on && run boot && [ -s "$tmp/out/boot.csv" ]
}
boot_auto_on_off() {
	run boot-auto-on && [ -s "$tmp/units/emsy-measure-insmod.service" ] &&
		grep -q 'enable emsy-measure-insmod' "$tmp/systemctl.log" && run boot-auto-off &&
		[ ! -e "$tmp/units/emsy-measure-insmod.service" ] && grep -q 'disable emsy-measure-insmod' "$tmp/systemctl.log"
}
needs_root() { echo 1000 >"$tmp/uid" && ! run idle && grep -q sudo "$tmp/log" && [ ! -e "$tmp/systemctl.log" ]; }
bad_mode_usage() { ! run bogus && grep -q usage "$tmp/log" && [ ! -e "$tmp/systemctl.log" ]; }

for name in idle_writes_csv service_stopped_while_measuring service_left_stopped_if_it_was \
	load_runs_and_stops_its_loops asks_again_until_a_number no_answer_keeps_the_data \
	restores_after_tool_failure restores_after_ctrl_c bounce_unbinds_and_rebinds bounce_on_a_terminal bounce_without_driver \
	boot_row boot_same_boot_refused boot_without_probe_line boot_module_needs_auto_load boot_auto_on_off \
	needs_root bad_mode_usage; do
	t "$name"
done
exit $fail
