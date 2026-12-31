# Invariant registry

Every invariant the system relies on. `verified by`: proof (CBMC), property (seeded random test),
runtime (lockdep/KASAN/kmemleak/atomic-sleep in the QEMU debug kernel), example (unit test).
A `fix` commit must add or update a row here (enforced by `scripts/ci/check-fix-has-test.sh`).

| ID | Invariant | Code | Verified by | Status |
|----|-----------|------|-------------|--------|
| I1 | From any valid cursor (row<=1, col<=16) one `lcd_text_step` keeps it valid; CHAR only when col<16; GOTO only to visible DDRAM; CLEAR homes. Inductive, so it holds for every byte sequence. | `emsy_lcd_text.c` | proof (`i1_text_step`) | proved |
| I2 | `lcd_ddram_addr(row<=1, col<=15)` is in 0x00-0x0F or 0x40-0x4F | `emsy_lcd_text.c` | proof (`i2_ddram_addr`) | proved |
| I3 | On-time `debounce_timeout(d, now, L)`: `reported == L`; closes window if unchanged, emits and opens a new 20 ms window if changed; early/closed timeout is a no-op (C1/C2) | `emsy_debounce.c` | proof (`i3_timeout_settles`) | proved under A1 |
| I4 | Every emit flips `reported`; no emit leaves it unchanged (emits alternate press/release) | `emsy_debounce.c` | proof (`i4_emits_alternate`) | proved under A1 |
| I15 | Stale edges (`now_ns < window_end_ns`) are rejected even after the window closes; every emit (edge or timeout) opens a fresh 20 ms window (C1/C2) | `emsy_debounce.c` | proof (`i15_debounce_interval_and_stale`), `test_debounce_stale_and_edge_at_expiry`, property P2 | proved under A1 |
| A1 | Assumption: `now_ns < 2^63` (ktime from boot), so `now_ns + 20 ms` cannot overflow | `emsy_debounce.c` | assumption used by I3, I4, I15, I24 | assumed |
| I5 | Ring: `head < 32 && count <= 32` preserved by push/pop; empty pop is a no-op | `emsy_ring.c` | proof (`i5_ring_bounds`) | proved |
| P1 | Random bytes -> ops -> HD44780 model shows the same screen as the spec rules; no write outside visible columns | `emsy_lcd_text.c` | property (`prop_lcd_text`) | tested |
| P2 | Random edges (incl. stale timestamps) + early/on-time/closed timeouts: settled level matches; emits alternate; ALL consecutive emits (edge and timeout) >= 20 ms apart | `emsy_debounce.c` | property (`prop_debounce`) | tested |
| P3 | Ring == unbounded queue keeping the newest 32 | `emsy_ring.c` | property (`prop_ring`) | tested |

Mutation check (2026-12-14): `col >= 16` -> `col > 16` in `lcd_text_step` was caught by I1 (CBMC), P1 and `test_text_overflow_dropped`.
It also exposed that test binaries were not rebuilt when the code under test changed (fixed in the test Makefiles).

## Runtime checks in the QEMU debug kernel

The VM kernel runs with lockdep (PROVE_LOCKING), DEBUG_ATOMIC_SLEEP, KASAN, kmemleak and DEBUG_OBJECTS.
`splat_check` (last VM test) fails the run on any BUG/WARNING/KASAN/lockdep report or kmemleak leak.
Mutation check (2026-12-14): a `WARN_ON(1)` added to `emsy_lcd_probe` failed `splat_check`.
That check first passed vacuously because the VM had no `awk`; fixed by installing every busybox applet
and failing when `awk` is missing.

| I6 | Every LCD bus transfer (`emsy_lcd_byte`) and the init sequence run with `lcd_lock` held | `lcd.c` | runtime (`lockdep_assert_held`, lockdep in VM) | tested; mutation (ioctl without the lock) caught by `splat_check` |

### Known kernel splats (not from this driver)

gpiolib in `rpi-6.12.122` reports its own `lockdep_assert_held(&gc->gpiodev->srcu)` as failing on every
GPIO access under PROVE_LOCKING (about 900 traces per VM run, from insmod, sh and lcd_test alike), although
every caller holds that SRCU through `gpio_chip_guard`. The traces cost ~7 ms each under KASAN, made the VM
run take 115 s and rolled the 8 MB log over. `scripts/build-kernel.sh vm` therefore comments out those three
asserts in the VM build only (Pi builds restore the pristine file; without LOCKDEP they are empty anyway).

`scripts/vm/build-initramfs.sh` still generates `/tests/known_splats.txt` from the kernel source: the location
of every remaining `lockdep_assert_held` in `drivers/gpio/gpiolib.c` (the `gpio_devices_lock` one at boot)
plus the `desc_set_label` RCU check (`gpiolib.c:184 suspicious rcu_dereference_protected`). Splats at exactly
those locations are ignored; any other splat fails the run. Cost: a real gpiolib-internal lock problem at
those lines would be hidden.

Mutation (2026-12-14): an unfreed `kmalloc` in `emsy_lcd_probe` was reported by kmemleak and failed `splat_check`.

### Lessons from making the checks bite

- busybox `dmesg` reads only the last 16 KB by default; with KASAN/lockdep traces the driver's own warning had
  scrolled out and `splat_check` passed a known-bad mutant. Fixed: `dmesg -s 16777216`.
- The 128 KB kernel log rolled over under the gpiolib noise. Fixed: `CONFIG_LOG_BUF_SHIFT=23` (8 MB), and
  `splat_check` fails if the log no longer starts at "Booting Linux".

## Buttons (Task 6)

| ID | Invariant | Code | Verified by | Status |
|----|-----------|------|-------------|--------|
| I7 | Nothing that can sleep runs in the hard IRQ handler (it only stores `ktime_get_ns()`) | `buttons.c` | runtime (lockdep wait-context, DEBUG_ATOMIC_SLEEP) | tested; mutant (`gpiod_get_value_cansleep` in the hard handler) caught: lockdep "invalid wait context" + VM hang fails the run |
| I9 | `rmmod` then `insmod` leaves no leak or use-after-free; partial `emsy_btn_setup` failure unwinds via `emsy_btn_cleanup` (C3); `debugfs_remove_recursive` runs before `emsy_lcd_teardown` and `misc_register` precedes `debugfs_create_file` with `mutex_destroy` on error (C11) | `core.c`, `lcd.c`, `buttons.c` | runtime (KASAN, kmemleak) + VM `rmmod_insmod` + code review | pending CI `vm`/`pi` rebuild after C3/C11 edits |
| I11 | A tap shorter than the 20 ms window still produces its release (settle work re-reads the level while holding per-button `b->lock`, capturing `now` before GPIO read) | `buttons.c` + `emsy_debounce.c` | VM `short_tap`, property P2, proof I3 | tested; mutant (no settle work) caught by `short_tap`, `bounce_single_press`, `lcd_test_interactive` |
| I12 | Edges inside the 20 ms window after any accepted edge OR timeout emit produce no event; a later event on the same button is >= 20 ms after it | `buttons.c`, `emsy_debounce.c` | VM `bounce_single_press`, property P2, proofs I15, I24 | proved under A1 |
| I13 | Queue keeps the newest 32 events; per-button timestamps are non-decreasing and non-zero (events across different buttons may interleave because each button has its own IRQ thread and mutex `b->lock`, as handled by `user/duel.h`) | `buttons.c`, `emsy_ring.c` | VM `overflow_keeps_newest`, `timestamps_monotonic`, proofs I5, I24, property P3 | proved (per-button model) |
| I14 | Single opener: a second `open("/dev/buttons")` gets EBUSY; empty non-blocking read gets EAGAIN; a read smaller than one event gets EINVAL | `buttons.c` | `lcd_test` (`buttons_busy`, `buttons_nonblock`, `buttons_short_read`), VM `busy_message` | tested |
| I24 | Per-button concurrency protocol (`b->lock -> ring_lock`, GPIO read + debounce + emit under `b->lock`, `now` captured under `b->lock` before GPIO read in `settle`, non-recursive `maybe_preempt_settle` preemption point, up to 8 ring events checked): zero lock inversion, alternating press/release, monotonic timestamps >= 20 ms apart | `buttons_conc_harness.c` linked to real `emsy_debounce.c` + `emsy_ring.c` | proof (`i24_buttons_conc`) | proved on one-sided preemption model (symmetric IRQ-preempts-settle and `mod_delayed_work` re-arming not modeled); does **not** replace kernel runtime checks (lockdep/KASAN/kmemleak/C3/C11) on CI `vm` |
| C4 | Documented implicit contracts: (1) `emsy_btn_read` drops a popped batch if `copy_to_user` returns `-EFAULT` (matches Linux `evdev`); (2) `emsy_lcd_write` holds `lcd_lock` per `<= 64`-byte chunk (atomic for a full 32-cell screen); (3) `LCD_IOC_SET_CUSTOM_CHAR` restores DDRAM to `min(cur.col, 15)` while `cur.col == 16` still drops overflow writes | `buttons.c`, `lcd.c` | code review | documented |

Test-side bugs found while making these checks honest: `timestamps_monotonic` passed on empty input
(now requires data); `busy_message` raced its own helper process (the shell now holds the device on fd 3).

## Userspace logic (Task 7)

| ID | Invariant | Code | Verified by | Status |
|----|-----------|------|-------------|--------|
| I8 | `cpu_percent` returns 0..100 for every pair of 64-bit samples, with no overflow and no division by zero (dead `q > 100` clamp removed, proved directly) | `user/sysstat.c` | proof (`i8_cpu_percent`), property P6 | proved; mutant (plain `part * 100 / whole`) caught by CBMC: unsigned overflow |
| I10 | `bar_render(cells <= 16, any int percent)` writes exactly `cells` bytes, each ' ' or glyph 1..5; `units` widened to `uint64_t` (C7) | `user/bars.c` | proof (`i10_bar_render`) | proved |
| I16 | `sysstat_sum_cpu` returns `-1` on 64-bit sum overflow, else `0` with `busy <= total`; `find_line` matches keys only at line start (C8) | `user/sysstat.c` | proof (`i16_sysstat_sum_cpu`), property P6, `test_parse_proc_stat`, `test_parse_meminfo` | proved |
| I17 | `bar_glyph(level)` clamps `level > 5` so shift is never UB; all 8 rows equal and `<= 0x1F` (C7) | `user/bars.c` | proof (`i17_bar_glyph`), property P4, `test_bar_glyph` | proved |
| I18 | `clock_normalize` guards negative `struct tm` fields and `INT_MAX` overflow; digits stay in `0..99` / `0..9999` (C9) | `user/clockfmt.c` | proof (`i18_clock_normalize`), property P12, `test_clock_render_negative_and_max` | proved |
| I19 | `lat_add` uses `unsigned __int128 sum_ns` and saturates at `n == UINT_MAX`; zero overflow (`sum_ns <= n * UINT64_MAX`, shift-bound inductive proof), algebraic corollary `sum <= n * max => floor(sum / n) <= max`, and direct `lat_avg_ns` proof for `n=0,1,2` (C6) | `user/latency.c` | proofs (`i19_latency_add`, `i19_latency_avg`), property P9, `test_lat_u64_max_no_overflow`, `test_lat_count_saturates` | proved |
| I20 | `screen_diff_row` (single-pass) emits `0..4` valid writes in 16 cols (so 2-row `screen_diff` emits `0..8`), never merges > 2 unchanged cells, covers every changed cell, and writes target text | `user/screen.c` | proof (`i20_screen_diff`, all `2^16` patterns), property P8, `test_screen_diff_max_writes_and_full_row` | proved |
| I21 | `menu_button` keeps `sel` in `0..3`, valid `scr`, `BACK` from sub-screens returns to `SCR_MENU`, render window fits `0..3` | `user/menu.c` | proof (`i21_menu_button`), property P7 | proved |
| I22 | Duel is symmetric under read order and A/B swap (incl. `DR_BOTH_FOUL`), overflow-free near `UINT64_MAX`, foul never wins, and guarantees `reaction_ms` precondition `pressed[w] && press_ns[w] >= shown_ns` (C5) | `user/duel.c` | proof (`i22_duel_fairness`), property P5, `test_duel_*` | proved |
| I23 | `duel_press` ignores any `who` outside `{0, 1}` with zero out-of-bounds access (C5) | `user/duel.c` | proof (`i23_duel_who_bounds`), `test_duel_invalid_who_ignored` | proved |
| P4 | Lit fifths of a bar never decrease as the percentage grows; `bar_glyph` stays in 0..0x1F; `res_render` fills 16 cells | `user/bars.c` | property (`prop_bars`) | tested |
| P5 | Duel: read-order and A/B-swap symmetry (incl. `DR_BOTH_FOUL` and timestamps near `UINT64_MAX`); foul never wins; faster fair press wins; invalid `who` ignored; lines fit 16 cells | `user/duel.c` | property (`prop_duel`), `test_duel_*`, VM `menu_duel` | tested; replaces the one-player rule of `reaction.c` (removed 2026-12-30) |
| P6 | Any samples, including counters going backwards, give 0..100; backwards or stalled counters give 0; CPU sums never overflow; meminfo ignores suffix-colliding keys | `user/sysstat.c` | property (`prop_sysstat`) | tested |
| P7 | Menu selection stays in 0..3; BACK from any screen returns to the menu | `user/menu.c` | property (`prop_menu`) | tested |
| P8 | Applying `screen_diff(old, new)` to old gives new; writes stay in 16 columns, <= 8 writes, no write carries more than 2 unchanged cells | `user/screen.c` | property (`prop_screen`) | tested |
| P9 | Latency statistics: exact `lat_avg_ns` matches `__uint128_t` reference across full 64-bit samples (incl. `UINT64_MAX`), average <= maximum, both lines fit 16 cells | `user/latency.c` | property (`prop_latency`) | tested |
| P10 | `lcd_lat` prints one row per press with `irq <= read <= done`, also for presses queued during a redraw | `user/lcd_lat.c` | VM `lat_csv` | tested |
| P11 | Detaching the driver by `unbind`, recording the raw lines and binding again leaves both devices working and no kernel splat | `core.c`, `user/gpio_edges.c` | VM `unbind_edges_rebind` + `splat_check` | tested |
| P12 | Any `struct tm` (including negative, `INT_MIN`, `INT_MAX`) renders cleanly with no `'-'` and exact 12/13-char lines | `user/clockfmt.c` | property (`prop_clockfmt`) | tested |
| P13 | `plot_measurements.py`: `percentile` rejects empty lists and respects nearest-rank order; `latency_stats` splits sum to mean; `bursts` conserves edges across unsorted input; `hist_bins`/`axis_max` stay strictly increasing/positive even at 0; `parse_csv_lines` round-trips valid CSV and rejects out-of-order timestamps (C10) | `scripts/plot_measurements.py` | property (`test/ci/test_plot_prop.py`), `test/ci/plot_test.py` | tested |
| C12 | `lcd_lat` and `lcd_menu` exit cleanly on EOF (`n == 0`), fatal `read()` errors (other than `EAGAIN`/`EINTR`), or `POLLERR`/`POLLHUP`/`POLLNVAL` (note: `emsy_btn_poll` currently returns only `EPOLLIN\|EPOLLRDNORM` or `0`, so the `poll()` flags guard generic fd errors/revocation); `measure_press` guards `mono_ns() - event_ns` underflow | `user/lcd_lat.c`, `user/lcd_menu.c` | code review + compile/cppcheck | documented |

## QA/QC summary (2026-12-31)

- **Coverage gate (`make cover`):** `gcovr --txt-metric branch --fail-under-line 100 --fail-under-branch 100` enforces 100% line and 100% branch coverage across all 10 pure C modules (`245/245` branches, zero exclusion pragmas, zero unreachable defensive branches).
- **Formal proofs (`make prove`):** 18/18 CBMC proofs pass across 11 harnesses with `--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --conversion-check --unwind 40 --unwinding-assertions` (`i1`–`i5`, `i8`, `i10`, `i15`–`i18`, `i19_latency_add`, `i19_latency_avg`, `i20`–`i24`).
- **Property tests & regressions (`make prop`, `make check`):** 10 C property tests (including `prop_clockfmt.c`) plus stdlib Python `test/ci/test_plot_prop.py` (`PY_PROP_ITERS=1000`, independent of CI's `PROP_ITERS=100000`). `test/prop/regressions.txt` supports `<test> <seed> [iters]` (skipping blank/`#` lines, default `iters=1000`) with 7 mutant-verified seeds and `#` mappings to non-PRNG regressions.
- **Mutation check (`make mutate`, outside `make fast`):** `scripts/ci/mutation-check.sh` runs targeted checks in a `mktemp -d` copy across the 10 pure C modules, `scripts/plot_measurements.py`, and `buttons_conc_harness.c` (`18/18` mutants killed).
- **Kernel build gap:** this remote VM lacks `$HOME/emsy/linux`, `aarch64-linux-gnu-gcc`, `checkpatch.pl`, and QEMU. Changes to `driver/emsy_lcd/{core,lcd,buttons,emsy_debounce,emsy_lcd_priv}.[ch]` must be verified on GitHub Actions CI (`fast`, `vm`, `pi`) or in WSL.

