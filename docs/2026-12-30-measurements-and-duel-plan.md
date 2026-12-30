# Measurements and Two-Player Duel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tools that measure the finished driver on the real board, a script that turns the raw numbers into report charts, and a two-player reaction duel in the demo menu.

**Architecture:** Rules and statistics live in hardware-free C files (`user/duel.c`, `user/latency.c`), example- and property-tested on the host. Thin programs (`lcd_lat`, `gpio_edges`, `lcd_menu`) connect them to the devices and are exercised in the QEMU VM with gpio-sim. `measure.sh` runs the tools on the Pi and restores the system; `plot_measurements.py` reads its CSV files.

**Tech Stack:** C (gnu11, static aarch64), bash, Python 3 standard library plus matplotlib for the PNGs, existing Makefiles and VM harness.

**Spec:** `docs/2026-12-30-measurements-and-duel-design.md`

## Global Constraints

- No file under `driver/` or `dts/` changes.
- Every LCD line is at most 16 characters, ASCII, Vietnamese without accents.
- All times are CLOCK_MONOTONIC nanoseconds.
- `docs/measurements/` holds only numbers from the real board. Sample CSVs live in `test/fixtures/measurements/`.
- `make fast` stays green with 100 % line coverage of hardware-free code; `make vm-test` stays green with no kernel splats.
- `// SPDX-License-Identifier: GPL-2.0` on every C file. No commit title starts with `fix` unless it repairs a bug.

## Review Focus

1. A player presses twice or bounces in one round: only the first press counts (Task 1).
2. Presses that arrive while nothing is running (idle or result screen) do not leak into the next round (Task 1).
3. Ctrl+C or a tool failure during a measurement: load stopped, driver attached again, menu service running again (Task 4).
4. Two measured presses closer together than one redraw: both get a row, `irq <= read <= done` for each (Task 2).
5. A CSV that is empty, cut short or saved with Windows line endings: the plot script names the file and does not crash (Task 5).

---

### Task 1: Two-player duel replaces the one-player test

**Files:** Create `user/duel.c`, `user/duel.h`, `test/unit/test_duel.c`, `test/prop/prop_duel.c`. Delete `user/reaction.{c,h}`, `test/unit/test_reaction.c`, `test/prop/prop_reaction.c`. Modify `user/lcd_menu.c`, `user/menu.{c,h}`, `user/Makefile`, both test Makefiles, `test/unit/test_menu.c`, `test/vm/vm_tests.sh`, `docs/invariants.md` (P5).

**Interfaces (produces):**
```c
enum duel_state { D_IDLE, D_WAITING, D_GO_DUE, D_GO, D_DONE };
enum duel_result { DR_NONE, DR_WIN, DR_FOUL, DR_TIE, DR_NOBODY };
#define DUEL_FOUL_GRACE_NS 50000000ULL   /* lets the other player's earlier press arrive */
#define DUEL_SECOND_NS 1000000000ULL     /* wait for the loser */
#define DUEL_NOBODY_NS 5000000000ULL
void duel_init(struct duel *d);
void duel_start(struct duel *d, uint64_t event_ns, uint64_t now_ns, unsigned int rand_ms); /* IDLE/DONE only */
void duel_press(struct duel *d, int who, uint64_t event_ns);  /* who: 0 = A, 1 = B; only records */
void duel_tick(struct duel *d, uint64_t now_ns);              /* call after every queued press was recorded */
void duel_shown(struct duel *d, uint64_t shown_ns);           /* GO_DUE -> GO */
void duel_render(const struct duel *d, char lines[2][17]);
```
Fields later code reads: `st`, `res`, `winner` (0/1), `shown_ns`, `press_ns[2]`, `pressed[2]`.
Menu enum: `SCR_REACT` becomes `SCR_DUEL`; item text `3.Dau phan xa`.

**Decisions:** a press is recorded, never judged, in `duel_press`; `duel_tick` judges by time stamps so read order cannot matter. Foul = stamped before `shown_ns`, or recorded before GO. After a foul nothing advances until the grace time passes; the earliest foul loses. A second press stamped more than 1 s after the first, or any press more than 5 s after BAM, counts as not pressed. Presses stamped before the start are dropped.

- [ ] Write `test_duel.c`: `test_duel_a_wins` (A 214 ms, B 226 ms → `A thang!  214 ms` / `B cham hon 12 ms`), `test_duel_read_order_irrelevant` (B recorded first, same result), `test_duel_foul` (B while waiting → `B som qua!` / `A thang!`), `test_duel_foul_stamped_before_shown`, `test_duel_both_foul_earliest_loses`, `test_duel_no_go_after_foul`, `test_duel_solo` (`B khong bam` after 1 s), `test_duel_late_second`, `test_duel_nobody` (`Khong ai bam`), `test_duel_tie` (`Hoa!`), `test_duel_first_press_counts`, `test_duel_stale_presses_dropped`, `test_duel_gap_format` (3.4 ms → `3.4ms`, 400 ms → `0.4 s`, 1 s → `1.0 s`), `test_duel_restart`, `test_duel_ignores_ok_while_running`.
- [ ] Write `prop_duel.c` (P5): random rounds; swapping the order of two recorded presses gives the same `res`/`winner`; a foul never wins; the winner's stamp is the smaller valid one; every rendered line has length <= 16.
- [ ] Run `make check`; expected: build fails, `duel.h` missing. Implement `duel.c`; expected: PASS for every name above, coverage 100 %.
- [ ] Update `test_menu.c` to `3.Dau phan xa` / `SCR_DUEL`, watch it fail, change `menu.c`, wire `lcd_menu.c` (UP = A, DOWN = B, OK = start, BACK = menu), delete the reaction files.
- [ ] VM test `menu_duel`: open item 3, OK, wait for `!` (`D 21`), clear the log, press line 8 then 9, expect `D 41` (`A`) and `C`-row text `cham`. Run `make vm-test`; expected `PASS menu_duel`.
- [ ] Commit.

### Task 2: Latency measurement

**Files:** Create `user/latency.{c,h}`, `user/lcd_lat.c`, `test/unit/test_latency.c`, `test/prop/prop_latency.c`. Modify `user/lcd_menu.c`, `user/menu.{c,h}`, `test/unit/test_menu.c`, Makefiles, `test/vm/vm_tests.sh`, `docs/invariants.md` (P7 range 0..3, new P9).

**Interfaces (produces):**
```c
struct lat { unsigned int n; uint64_t sum_ns, max_ns; };
void lat_init(struct lat *l);
void lat_add(struct lat *l, uint64_t ns);
void lat_render(const struct lat *l, char lines[2][17]);
```
`lcd_lat [-n N] [-q MS]` → stdout `seq,button,irq_ns,read_ns,done_ns`, one row per press. Exit 0 after N presses or after MS without a press; 2 cannot open; 3 busy; 4 LCD write failed. It drops events queued before it starts and never shows the count (the operator counts independently).
Menu: `MENU_ITEMS` 4, `SCR_LAT`, text `4.Do tre`.

- [ ] `test_latency.c`: empty → `Bam UP/DOWN/OK`; n=37, average 2.9, max 4.1 → `NUT->LCD    n=37` / `TB 2.9 MAX 4.1ms`; 24.1/31.0 → `TB 24.1 MAX 31.0` (unit dropped to fit); 123/456 → `TB 123 MAX 456ms`; 20 s → capped `9999`. `prop_latency.c` (P9): average <= max and both lines <= 16 characters for any values. Fail, implement, pass.
- [ ] `test_menu.c` for four items; fail, implement, pass. In `SCR_LAT` each press redraws all 32 cells through `lcd_put_lines`, is timed from its own stamp, then the statistics are refreshed.
- [ ] VM tests: `lat_csv` (`lcd_lat -n 3` with 3 taps, two of them queued back to back: 3 rows, `irq <= read <= done`, `done` increasing), `lat_quiet_exit` (`-q 500` exits 0 with the header only), `menu_latency` (item 4, one tap, `n=1` drawn). Run, fail, implement `lcd_lat.c`, pass. Commit.

### Task 3: Raw edge recorder

**Files:** Create `user/gpio_edges.c`. Modify `user/Makefile`, `test/vm/vm_tests.sh`, `docs/invariants.md`.

**Interfaces (produces):** `gpio_edges -c <chip label or /dev path> -l 17,27,22,23 [-q MS]` → stdout `gpio,level,ts_ns` (level 0 = pressed). Lines are inputs with pull-up, both edges, `event_buffer_size` 1024. Exit 0 after MS without an edge; 2 chip or lines unavailable; 4 kernel dropped edges (gap in `seqno`).

- [ ] VM test `unbind_edges_rebind`: unbind `emsy-lcd` from `/sys/bus/platform/drivers/emsy_lcd`, record `sim_bounce 8 dududu:20`, expect 6 rows alternating 0/1, bind again, `/dev/lcd` and `/dev/buttons` exist. VM test `edges_busy_line`: with the driver attached the tool exits 2 and says the lines are in use. Run, fail, implement, pass. Commit.

### Task 4: measure.sh on the Pi

**Files:** Create `scripts/sd/measure.sh`, `scripts/sd/emsy-measure-insmod.service`, `test/ci/test_measure.sh`. Modify `scripts/sd/install-sdcard.sh`, `scripts/sd/test-install-sdcard.sh`.

**Interfaces (produces):** `measure.sh idle|load|bounce|boot|boot-auto-on|boot-auto-off`. Files in `$OUT` (default `/boot/firmware/emsy/results`): `idle-<stamp>.csv`, `load-<stamp>.csv`, `bounce-<stamp>.csv`, starting with `# kernel=<uname -r>`, `# date=<ISO>`, `# pressed=<number typed by the operator>`, then the tool's CSV; `boot.csv` with `kernel,boot_id,probed_s`, one row per boot. Overridable for tests: `OUT`, `DRV`, `DMESG`, `BOOT_ID`, `UNIT_DIR`.

**Decisions:** one EXIT trap restores load, driver and service. Load = one busy loop per CPU, stopped by the ids the script started. `boot` refuses a second row for the same boot. `boot-auto-on` installs the service that inserts the module early, only on `-emsy-mod` kernels; `boot-auto-off` removes it.

- [ ] `test_measure.sh` with stub `systemctl`, `lcd_lat`, `gpio_edges`, `id` on PATH: `idle_writes_csv`, `load_stops_its_loops`, `service_restarted`, `service_left_stopped_if_it_was`, `restores_after_tool_failure`, `restores_after_ctrl_c`, `bounce_unbinds_and_rebinds`, `bounce_without_driver`, `boot_row`, `boot_same_boot_refused`, `boot_auto_on_off`, `needs_root`, `bad_mode_usage`. Fail, implement, pass; extend the SD-card test for the new files. Commit.

### Task 5: Charts from the CSV files

**Files:** Create `scripts/plot_measurements.py`, `test/ci/test_plot.sh`, `test/ci/plot_test.py`, `test/fixtures/measurements/*.csv`.

**Interfaces (produces):** `python3 scripts/plot_measurements.py <dir> [--out DIR]` → `summary.md`, `latency.png`, `latency_parts.png`, `bounce.png`, `boot.png` (only those with data). Functions: `read_csv(path)`, `latency_stats(rows)`, `bursts(edges, gap_ns=50_000_000)`, `percentile(values, p)` (nearest rank).

- [ ] Tests: `percentile` of 1..100 gives p50 = 50, p99 = 99; latency split sums to the total; lost = pressed − rows (negative reported as extra); `bursts` groups edges, duration = last − first, equal neighbouring levels counted as merged; CRLF accepted; empty, header-only and cut-short files are reported by name and skipped; no usable file → exit 1. Matplotlib is imported only when drawing; without it `summary.md` is still written and the script says how to install it.
- [ ] Fail, implement, pass; draw the fixtures and look at the PNGs. Commit.

### Task 6: Documents

**Files:** Modify `docs/lab-runbook.md` (measurement steps, duel script), `README.md`, `scripts/sd/lcd-menu.service` description; create `docs/measurements/README.md` (what goes here, how to redraw, limits from spec 4.4).

- [ ] Every command in the runbook matches the scripts' real options. Run `make fast`, the SD-card test and `make vm-test` together one last time; all pass. Commit, push.
