#!/usr/bin/env bash
# Targeted mutation testing in a temporary copy (outside `make fast`).
# Covers all 10 pure C modules, scripts/plot_measurements.py, and the
# buttons_conc_harness.c concurrency protocol model (Approach A scope).
# Exits non-zero if any mutant fails to apply or survives its targeted gate.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

tar -C "$REPO_ROOT" \
	--exclude=.git \
	--exclude=out \
	--exclude=test/unit/build \
	--exclude=test/prop/build \
	--exclude=test/proofs/build \
	--exclude=user/build \
	--exclude=.superpowers \
	--exclude=scripts/__pycache__ \
	-cf - . | tar -C "$TMP" -xf -

CBMC_FLAGS=(
	-I "$TMP/driver/emsy_lcd"
	-I "$TMP/user"
	--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check
	--conversion-check --unwind 40 --unwinding-assertions
)

mutate_file() {
	local rel="$1" old="$2" new="$3"
	python3 - "$TMP/$rel" "$old" "$new" <<'PY'
import sys

path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
with open(path, encoding="utf-8") as f:
    text = f.read()
count = text.count(old)
if count != 1:
    sys.stderr.write(f"ERROR: {path}: expected 1 match for mutant snippet, found {count}\n")
    sys.exit(2)
with open(path, "w", encoding="utf-8") as f:
    f.write(text.replace(old, new, 1))
PY
}

restore_file() {
	local rel="$1"
	cp "$REPO_ROOT/$rel" "$TMP/$rel"
}

total=0
killed=0
survived=0

run_mutant() {
	local name="$1" rel="$2" old="$3" new="$4"
	shift 4
	total=$((total + 1))
	mutate_file "$rel" "$old" "$new"
	local rc=0
	"$@" >/dev/null 2>&1 || rc=$?
	restore_file "$rel"
	if [ "$rc" -ne 0 ]; then
		echo "KILLED $name"
		killed=$((killed + 1))
	else
		echo "SURVIVED $name"
		survived=$((survived + 1))
	fi
}

gate_cbmc() {
	local harness="$1" func="$2"
	shift 2
	local srcs=()
	local s
	for s in "$@"; do
		srcs+=("$TMP/$s")
	done
	(cd "$TMP/test/proofs" && cbmc "$harness" "${srcs[@]}" "${CBMC_FLAGS[@]}" --function "$func")
}

gate_unit() {
	local bin="$1"
	rm -f "$TMP/test/unit/build/$bin"
	make -s -C "$TMP/test/unit" "build/$bin" && "$TMP/test/unit/build/$bin"
}

gate_plot() {
	python3 -m unittest discover -s "$TMP/test/ci" -p '*_test.py'
}

run_mutant "lcd_text_col_gt16" "driver/emsy_lcd/emsy_lcd_text.c" \
	"c->col >= LCD_COLS" "c->col > LCD_COLS" \
	gate_cbmc "lcd_text_harness.c" "i1_text_step" "driver/emsy_lcd/emsy_lcd_text.c"

run_mutant "debounce_drop_stale_guard" "driver/emsy_lcd/emsy_debounce.c" \
	"if (now_ns < d->window_end_ns)" "if (d->window_open && now_ns < d->window_end_ns)" \
	gate_cbmc "debounce_harness.c" "i15_debounce_interval_and_stale" "driver/emsy_lcd/emsy_debounce.c"

run_mutant "debounce_no_timeout_window" "driver/emsy_lcd/emsy_debounce.c" \
	$'	if (level == d->reported) {\n\t\td->window_open = false;\n\t\td->window_end_ns = now_ns;\n\t\treturn false;\n\t}\n\td->reported = level;\n\td->window_open = true;\n\td->window_end_ns = now_ns + EMSY_DEBOUNCE_NS;\n\treturn true;' \
	$'	if (level == d->reported) {\n\t\td->window_open = false;\n\t\td->window_end_ns = now_ns;\n\t\treturn false;\n\t}\n\td->reported = level;\n\td->window_open = false;\n\td->window_end_ns = now_ns;\n\treturn true;' \
	gate_cbmc "debounce_harness.c" "i3_timeout_settles" "driver/emsy_lcd/emsy_debounce.c"

run_mutant "ring_off_by_one" "driver/emsy_lcd/emsy_ring.c" \
	"if (r->count < EMSY_RING_SIZE)" "if (r->count <= EMSY_RING_SIZE)" \
	gate_cbmc "ring_harness.c" "i5_ring_bounds" "driver/emsy_lcd/emsy_ring.c"

run_mutant "sysstat_mul_overflow" "user/sysstat.c" \
	$'	if (part <= ULLONG_MAX / 100)\n\t\tq = part * 100 / whole;\n\telse\n\t\tq = part / (whole / 100);\t/* whole > part > ULLONG_MAX/100, so whole/100 > 0 */' \
	$'	q = part * 100 / whole;' \
	gate_unit "test_sysstat"

run_mutant "sysstat_meminfo_strstr" "user/sysstat.c" \
	"const char *p = find_line(text, name);" "const char *p = strstr(text, name);" \
	gate_unit "test_sysstat"

run_mutant "sysstat_sum_no_overflow" "user/sysstat.c" \
	$'		if (v[i] > ULLONG_MAX - total)\n\t\t\treturn -1;' \
	$'		(void)0;' \
	gate_unit "test_sysstat"

run_mutant "bars_glyph_no_clamp" "user/bars.c" \
	$'	if (level > 5)\n\t\tlevel = 5;' \
	$'	(void)0;' \
	gate_cbmc "bars_harness.c" "i17_bar_glyph" "user/bars.c"

run_mutant "duel_no_both_foul" "user/duel.c" \
	$'		if (d->press_ns[0] == d->press_ns[1])\n\t\t\treturn -2;' \
	$'		(void)0;' \
	gate_unit "test_duel"

run_mutant "duel_no_who_check" "user/duel.c" \
	"if ((who != 0 && who != 1) || d->st == D_IDLE || d->st == D_DONE ||" \
	"if (d->st == D_IDLE || d->st == D_DONE ||" \
	gate_cbmc "duel_harness.c" "i23_duel_who_bounds" "user/duel.c"

run_mutant "duel_add_overflow" "user/duel.c" \
	"return now_ns >= since_ns && now_ns - since_ns >= delta_ns;" \
	"return now_ns >= since_ns + delta_ns;" \
	gate_unit "test_duel"

run_mutant "latency_u64_sum" "user/latency.h" \
	"unsigned __int128 sum_ns;" "uint64_t sum_ns;" \
	gate_unit "test_latency"

run_mutant "latency_no_count_sat" "user/latency.c" \
	$'	if (l->n == UINT_MAX)\n\t\treturn;' \
	$'	(void)0;' \
	gate_unit "test_latency"

run_mutant "screen_merge_gap_3" "user/screen.c" \
	"#define MERGE_GAP 2" "#define MERGE_GAP 3" \
	gate_unit "test_screen"

run_mutant "menu_break_back" "user/menu.c" \
	"if (button == EMSY_BTN_BACK)" "if (button == EMSY_BTN_OK)" \
	gate_cbmc "menu_harness.c" "i21_menu_button" "user/menu.c"

run_mutant "clockfmt_no_neg_clamp" "user/clockfmt.c" \
	"return v < 0 ? 0u : (unsigned int)v % 100u;" \
	"return (unsigned int)v % 100u;" \
	gate_unit "test_clockfmt"

run_mutant "plot_zero_bins" "scripts/plot_measurements.py" \
	"hi = (top if top > 0 else 1.0) * 1.02" "hi = top * 1.02" \
	gate_plot

run_mutant "buttons_conc_unlock_before_emit" "test/proofs/buttons_conc_harness.c" \
	$'	lock_btn(m);\n\temit = debounce_edge(&m->db, ts, level);\n\tmaybe_preempt_settle(m);\n\tif (emit)\n\t\tmodel_emit(m, level, ts);\n\tunlock_btn(m);' \
	$'	lock_btn(m);\n\temit = debounce_edge(&m->db, ts, level);\n\tunlock_btn(m);\n\tmaybe_preempt_settle(m);\n\tif (emit)\n\t\tmodel_emit(m, level, ts);' \
	gate_cbmc "buttons_conc_harness.c" "i24_buttons_conc" "driver/emsy_lcd/emsy_debounce.c" "driver/emsy_lcd/emsy_ring.c"

echo "$killed/$total killed"
[ "$survived" -eq 0 ]
