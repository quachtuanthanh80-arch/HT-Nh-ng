# QA/QC, Kiểm chứng Hình thức, Property Test, Coverage & Sửa Phản ví dụ — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans (chosen inline execution) to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Cover all 10 pure C modules plus a button-concurrency model with CBMC proofs, enforce 100% line and 100% branch coverage, fix counterexamples `C1–C12` across `driver/`, `user/`, and `scripts/`, add Python/C property tests and verified regressions, and add an automated mutation gate (`make mutate`).

**Architecture:** Two-tier verification integrated into `make fast` (Approach A): CBMC proves 10/10 pure C modules (1-step inductive for stateful/division logic) plus `buttons_conc_harness.c` linked directly to real `emsy_debounce.c` and `emsy_ring.c`. Non-destructive mutation checking (`scripts/ci/mutation-check.sh`) runs targeted gates per mutant in a temporary copy outside `make fast`.

**Tech Stack:** C11 (`gcc`, ASan/UBSan), Linux kernel C (6.12), Python 3 stdlib, Bash, CBMC 5.95, gcovr 7.0, cppcheck 2.13, shellcheck 0.9.

**Spec:** [docs/superpowers/specs/2026-12-31-qa-verification-overhaul-design.md](../specs/2026-12-31-qa-verification-overhaul-design.md)

## Global Constraints

- Keep `driver/emsy_lcd/emsy_lcd.h` UAPI structs and ioctl codes unchanged; keep HD44780 timing and wiring unchanged.
- Maintain strict lock hierarchy `b->lock` -> `p->ring_lock` (per-button mutex; never sleep under `ring_lock` or in `emsy_btn_hardirq`).
- Keep all CBMC flags on: `--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --conversion-check --unwinding-assertions`.
- Achieve `--fail-under-line 100 --fail-under-branch 100` in `make cover` across all 10 pure C modules with zero coverage-exclusion pragmas and zero unreachable defensive branches in `static` helpers.
- `cppcheck --enable=warning,style,performance,portability --error-exitcode=1` clean on `driver/emsy_lcd/emsy_*.c`, `user/*.c`, `test/unit/*.c`, `test/prop/*.c`; `shellcheck -x` clean on all `*.sh` and `.githooks/*`.
- No third-party Python dependencies (`hypothesis`, `matplotlib` optional only) in `make fast`.
- Bug -> test rule: every commit whose subject starts with `fix` MUST touch both `test/` and `docs/invariants.md` (`scripts/ci/check-fix-has-test.sh`).
- Keep `make fast` within its 60 s budget (including CI's `PROP_ITERS=100000`).
- Local VM lacks `$HOME/emsy/linux`, `aarch64-linux-gnu-gcc`, `checkpatch.pl`, and QEMU; edits to `core.c`/`lcd.c`/`buttons.c`/`emsy_lcd_priv.h` must follow `checkpatch.pl --strict` manually and be verified later by CI `vm`/`pi` or WSL.

## Review Focus

1. Simultaneous foul delivered during `D_GO` (after `duel_shown`) still yields `DR_BOTH_FOUL` symmetrically (Task 5).
2. Bounce arriving `< 20 ms` after a `debounce_timeout` emit is suppressed, while a real press held past the new 20 ms window still emits (Task 6).
3. `parse_meminfo` with suffix-colliding keys and no trailing newline still parses exact `MemAvailable:` (Task 1).
4. `plot_measurements.py` with unsorted `bursts` timestamps and all-zero latency/boot datasets produces strictly increasing bins and positive axis limits without `matplotlib` (Task 7).
5. Every `fix*` commit in `main..HEAD` passes `scripts/ci/check-fix-has-test.sh main..HEAD` (all tasks + Task 9).

---

### Task 1: Fix `C8` (`user/sysstat.{h,c}`) & `C7` (`user/bars.c`)

**Files:**
- Modify: `user/sysstat.h`, `user/sysstat.c`, `user/bars.c`
- Modify: `test/unit/test_sysstat.c`, `test/unit/test_bars.c`
- Modify: `test/prop/prop_sysstat.c`, `test/prop/prop_bars.c`
- Modify: `test/proofs/sysstat_harness.c`, `test/proofs/bars_harness.c`, `test/proofs/proofs.list`
- Modify: `docs/invariants.md`

**Interfaces:**
- Produces: `int sysstat_sum_cpu(const unsigned long long v[8], struct cpu_sample *out);` (returns `-1` on 64-bit sum overflow, else `0` with `out->busy <= out->total`).

- [ ] **Step 1: Write failing unit tests for `C8` and `C7`** (overflow in `parse_proc_stat`, `"cpu "` on 2nd line / absent without newline, suffix-collision `XMemTotal:`/`XMemAvailable:` with no trailing newline, `MemAvailable > MemTotal`, malformed/missing meminfo, `cpu_percent` with `busy_delta >= total_delta`, `bar_glyph(0/6/UINT_MAX)`, `bar_render` with `cells == 0`).
- [ ] **Step 2: Run `make -s -C test/unit check`** — Expected: new tests FAIL.
- [ ] **Step 3: Implement `sysstat_sum_cpu`, line-start `find_line` in `parse_proc_stat` and `meminfo_field`, delete dead `q > 100` branch in `pct_of`, clamp `level > 5` in `bar_glyph`, and widen `units` in `bar_render` to `uint64_t`.**
- [ ] **Step 4: Strengthen `prop_sysstat.c` & `prop_bars.c`, extend `sysstat_harness.c` (`i16_sysstat_sum_cpu`) & `bars_harness.c` (`i17_bar_glyph`), update `proofs.list` and `docs/invariants.md`.**
- [ ] **Step 5: Run unit, prop, prove, `gcovr --branches` 100/100 on `sysstat.c`/`bars.c`, and `cppcheck`.**
- [ ] **Step 6: Commit `fix: eliminate sysstat overflow/dead branch and bar_glyph UB`.**

---

### Task 2: Fix `C9` (`user/clockfmt.{h,c}`) + `prop_clockfmt.c` + `clockfmt_harness.c`

**Files:**
- Modify: `user/clockfmt.h`, `user/clockfmt.c`, `test/unit/test_clockfmt.c`, `test/prop/Makefile`, `test/proofs/proofs.list`, `docs/invariants.md`
- Create: `test/prop/prop_clockfmt.c`, `test/proofs/clockfmt_harness.c`

**Interfaces:**
- Produces: `struct clock_parts { unsigned int hour, min, sec, mday, mon, year; };` and `void clock_normalize(const struct tm *t, struct clock_parts *out);`

- [ ] **Step 1: Add failing unit tests for negative `struct tm` fields and `INT_MAX`, plus `test/prop/prop_clockfmt.c`.**
- [ ] **Step 2: Run unit and prop tests** — Expected: FAIL (negative digits / UBSan overflow).
- [ ] **Step 3: Implement `clock_normalize` (negative clamped to 0, non-negative `% 100`, `mon` via `unsigned int + 1u`, `year` via `long long + 1900LL` clamped `< 0` to `0` then `% 10000LL`) and use it in `clock_render`.**
- [ ] **Step 4: Add `clockfmt_harness.c` (`i18_clock_normalize`), register in `proofs.list`, update `docs/invariants.md`.**
- [ ] **Step 5: Verify unit, prop, prove, `gcovr` 100/100, and `cppcheck`.**
- [ ] **Step 6: Commit `fix: guard clockfmt against negative fields and signed overflow`.**

---

### Task 3: Fix `C6` (`user/latency.{h,c}`) + 1-Step Inductive Proof + Full 64-Bit Prop Test

**Files:**
- Modify: `user/latency.h`, `user/latency.c`, `test/unit/test_latency.c`, `test/prop/prop_latency.c`, `test/proofs/proofs.list`, `docs/invariants.md`
- Create: `test/proofs/latency_harness.c`

**Interfaces:**
- Produces: `uint64_t lat_avg_ns(const struct lat *l);` and overflow-proof `struct lat` (prefer `unsigned __int128 sum_ns`; fall back to exact `(avg_ns, rem_ns)` if `cppcheck` or CBMC 5.95 rejects/stalls > 5 s).

- [ ] **Step 1: Add failing tests for `UINT64_MAX` sum overflow, `n == UINT_MAX` saturation, `lat_avg_ns` empty, and remove `>> 10` in `prop_latency.c`.**
- [ ] **Step 2: Run unit/prop** — Expected: FAIL.
- [ ] **Step 3: Implement overflow-free `struct lat`, `lat_add` with `UINT_MAX` saturation, and `lat_avg_ns`.**
- [ ] **Step 4: Add 1-step inductive `latency_harness.c` (`i19_latency_add`), register in `proofs.list`, update `docs/invariants.md`.**
- [ ] **Step 5: Verify unit, prop, prove (fast wall time), `gcovr` 100/100, and `cppcheck`.**
- [ ] **Step 6: Commit `fix: prevent sum and count overflow in latency statistics`.**

---

### Task 4: Optimize `user/screen.c` Pre-Padding + CBMC Proofs for `screen.c` & `menu.c`

**Files:**
- Modify: `user/screen.c`, `test/unit/test_screen.c`, `test/proofs/proofs.list`, `docs/invariants.md`
- Create: `test/proofs/screen_harness.c`, `test/proofs/menu_harness.c`

- [ ] **Step 1: Add `test_screen_diff_to_last_col` closing the untaken `col < COLS` branch in `screen.c`.**
- [ ] **Step 2: Pre-pad each row once in `screen_diff` via `pad_row(line, dst)`.**
- [ ] **Step 3: Create `screen_harness.c` (`i20_screen_diff`) and `menu_harness.c` (`i21_menu_button`), register in `proofs.list`, update `docs/invariants.md`.**
- [ ] **Step 4: Verify unit, prop, prove (fast wall times), `gcovr` 100/100 on `screen.c` & `menu.c`, and `cppcheck`.**
- [ ] **Step 5: Commit `test: add CBMC proofs for screen_diff and menu with 100% branch coverage`.**

---

### Task 5: Fix `C5` (`user/duel.{h,c}`) + 100% Branch + `prop_duel.c` + `duel_harness.c`

**Files:**
- Modify: `user/duel.h`, `user/duel.c`, `test/unit/test_duel.c`, `test/prop/prop_duel.c`, `test/proofs/proofs.list`, `docs/invariants.md`
- Create: `test/proofs/duel_harness.c`

**Interfaces:**
- Produces: `DR_BOTH_FOUL` in `enum duel_result`; `start_now_ns` + `wait_ns` replacing `go_at_ns` in `struct duel`.

- [ ] **Step 1: Add failing unit tests (`DR_BOTH_FOUL` while waiting and at `D_GO`, A-before-B foul, invalid `who`, `duel_tick` while idle, near `UINT64_MAX` timestamps).**
- [ ] **Step 2: Run `make -s -C test/unit check`** — Expected: FAIL.
- [ ] **Step 3: Implement `DR_BOTH_FOUL`, subtraction-based overflow-free timeouts, `who` bounds check, safe `render_loser` check ordering, and `default:` in `switch (d->st)` (no unreachable branch in `reaction_ms`).**
- [ ] **Step 4: Update `prop_duel.c` (read-order + player-swap symmetry + `UINT64_MAX` + bad `who`), add `duel_harness.c` (`i22_duel_fairness`, `i23_duel_who_bounds`), register in `proofs.list`, update `docs/invariants.md`.**
- [ ] **Step 5: Verify unit, prop, prove, `gcovr` 100/100 on `duel.c`, and `cppcheck`.**
- [ ] **Step 6: Commit `fix: handle duel simultaneous foul, uint64 overflow, and who bounds`.**

---

### Task 6: Fix `C1/C2` + `C3` + `C11` (`driver/emsy_lcd/*`) + `buttons_conc_harness.c`

**Files:**
- Modify: `driver/emsy_lcd/emsy_debounce.h`, `driver/emsy_lcd/emsy_debounce.c`, `driver/emsy_lcd/emsy_lcd_priv.h`, `driver/emsy_lcd/buttons.c`, `driver/emsy_lcd/core.c`, `driver/emsy_lcd/lcd.c`
- Modify: `test/unit/test_debounce.c`, `test/prop/prop_debounce.c`, `test/proofs/debounce_harness.c`, `test/proofs/proofs.list`, `docs/invariants.md`
- Create: `test/proofs/buttons_conc_harness.c`

**Interfaces:**
- Produces: `bool debounce_timeout(struct debounce *d, u64 now_ns, bool level);` and per-button `struct mutex lock;` inside `struct emsy_btn`.

- [ ] **Step 1: Update `test_debounce.c` and `prop_debounce.c` with new `debounce_timeout(d, now_ns, level)` signature, stale edge rejection, early/closed timeout no-op, fresh 20 ms window on timeout emit (Review Focus #2), and edge accepted at `now_ns >= window_end_ns` while `window_open`.**
- [ ] **Step 2: Run unit/prop** — Expected: FAIL against old `emsy_debounce.c`.
- [ ] **Step 3: Implement `emsy_debounce.{h,c}`, per-button `b->lock` in `emsy_lcd_priv.h`, `buttons.c` locked read/debounce/emit/re-arm + `emsy_btn_cleanup` unwind, `lcd.c` register-before-debugfs + `mutex_destroy` on error, and `core.c` `debugfs_remove_recursive` before `emsy_lcd_teardown`. Review all driver edits manually for `checkpatch.pl --strict`.**
- [ ] **Step 4: Update `debounce_harness.c` (`i3`, `i4`, `i15_debounce_interval_and_stale`) and create `buttons_conc_harness.c` (`i24_buttons_conc`, linked directly to real `emsy_debounce.c` + `emsy_ring.c`). Register in `proofs.list` and update `docs/invariants.md` (with explicit model-drift note and `C4` contract).**
- [ ] **Step 5: Verify unit, prop, prove, `gcovr` 100/100 on `emsy_debounce.c`, and `cppcheck`.**
- [ ] **Step 6: Commit `fix: serialize button debounce/emit, unwind setup, and fix debugfs teardown`.**

---

### Task 7: Fix `C10` (`scripts/plot_measurements.py`) & `C12` (`user/lcd_lat.c`, `user/lcd_menu.c`) + Python Prop Tests + Wire `make check`

**Files:**
- Modify: `scripts/plot_measurements.py`, `test/ci/plot_test.py`, `user/lcd_lat.c`, `user/lcd_menu.c`, `Makefile`, `docs/invariants.md`
- Create: `test/ci/test_plot_prop.py`

**Interfaces:**
- Produces: `parse_csv_lines(lines, columns=None)`, `hist_bins(top, count=40)`, `axis_max(val, scale)` in `scripts/plot_measurements.py`.

- [ ] **Step 1: Add failing tests in `test/ci/plot_test.py` (`hist_bins(0)`, `axis_max(0, 1.5)`, `percentile([], 50)`, `parse_csv_lines`, optional `draw_charts` zero test) and create `test/ci/test_plot_prop.py` (`PY_PROP_ITERS=1000`, unsorted `bursts`, 20 real temp-file `read_csv` checks).**
- [ ] **Step 2: Run `bash test/ci/test_plot.sh` and `python3 test/ci/test_plot_prop.py`** — Expected: FAIL.
- [ ] **Step 3: Implement `parse_csv_lines`, `hist_bins`, `axis_max`, `percentile` empty guard in `plot_measurements.py`; fix `POLLERR|POLLHUP|POLLNVAL` & fatal `read()` handling in `lcd_lat.c` and `lcd_menu.c` + underflow guard in `measure_press`; wire `test-install-sdcard.sh` and `test_plot_prop.py` into `Makefile` `check`; update `docs/invariants.md`.**
- [ ] **Step 4: Verify `make -s check`, native `gcc -Wall -Wextra -Werror` build check of `user/*.c` (into temp dir), and `cppcheck`.**
- [ ] **Step 5: Commit `fix: harden plot_measurements bounds and userspace poll error handling`.**

---

### Task 8: Enforce 100% Branch Coverage, Regressions Support, and Mutation Gate (`make mutate`)

**Files:**
- Modify: `test/unit/Makefile`, `test/prop/Makefile`, `test/prop/regressions.txt`, `Makefile`, `docs/invariants.md`, `docs/perf.md`
- Create: `scripts/ci/mutation-check.sh`

- [ ] **Step 1: Update `test/unit/Makefile` `cover` target to `--branches --fail-under-line 100 --fail-under-branch 100` and run `make -s cover`.**
- [ ] **Step 2: Update `test/prop/Makefile` to parse `<test> <seed> [iters]` (skip `#`/blank lines, default `iters=1000`) and populate `test/prop/regressions.txt` with verified seeds and `#` mappings.**
- [ ] **Step 3: Create `scripts/ci/mutation-check.sh` (`>= 16` targeted mutants in `mktemp -d`), add `mutate` target to `Makefile`, and run `make -s mutate` (confirm 16/16 KILLED).**
- [ ] **Step 4: Measure wall times for `make fast` components and `PROP_ITERS=100000 make -s prop`, update `docs/perf.md` and `docs/invariants.md`.**
- [ ] **Step 5: Commit `test: enforce 100% branch coverage, regressions, and mutation gate`.**

---

### Task 9: Final Whole-Branch Verification & Independent Code Review

- [ ] **Step 1: Run fresh `shellcheck`, `cppcheck`, `make -s check`, `make -s prop`, `PROP_ITERS=100000 make -s prop`, `make -s prove`, `make -s cover`, `make -s mutate`, `scripts/ci/check-fix-has-test.sh main..HEAD`, and native `gcc` compile check of `user/` tools.**
- [ ] **Step 2: Dispatch fresh `research` subagent to review `git diff main..HEAD` against the spec, Review Focus items, `checkpatch --strict` rules, CBMC soundness, and ledger rulings.**
- [ ] **Step 3: Fix any Critical/Important findings in one TDD pass and re-run verification gates.**
- [ ] **Step 4: Remove `.superpowers/sdd/2026-12-31-qa-verification-overhaul/`, confirm clean `git status` on `qa/verification-overhaul`, and deliver Vietnamese summary with exact evidence and CI/WSL reminder for kernel builds.**
