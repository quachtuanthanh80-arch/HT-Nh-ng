# Invariant registry

Every invariant the system relies on. `verified by`: proof (CBMC), property (seeded random test),
runtime (lockdep/KASAN/kmemleak/atomic-sleep in the QEMU debug kernel), example (unit test).
A `fix` commit must add or update a row here (enforced by `scripts/ci/check-fix-has-test.sh`).

| ID | Invariant | Code | Verified by | Status |
|----|-----------|------|-------------|--------|
| I1 | From any valid cursor (row<=1, col<=16) one `lcd_text_step` keeps it valid; CHAR only when col<16; GOTO only to visible DDRAM; CLEAR homes. Inductive, so it holds for every byte sequence. | `emsy_lcd_text.c` | proof (`i1_text_step`) | proved |
| I2 | `lcd_ddram_addr(row<=1, col<=15)` is in 0x00-0x0F or 0x40-0x4F | `emsy_lcd_text.c` | proof (`i2_ddram_addr`) | proved |
| I3 | After `debounce_timeout(d, L)`: `reported == L`, window closed | `emsy_debounce.c` | proof (`i3_timeout_settles`) | proved |
| I4 | Every emit flips `reported`; no emit leaves it unchanged (emits alternate press/release) | `emsy_debounce.c` | proof (`i4_emits_alternate`) | proved under A1 |
| A1 | Assumption: `now_ns < 2^63` (ktime from boot), so `now_ns + 20 ms` cannot overflow | `emsy_debounce.c` | assumption used by I4 | assumed |
| I5 | Ring: `head < 32 && count <= 32` preserved by push/pop; empty pop is a no-op | `emsy_ring.c` | proof (`i5_ring_bounds`) | proved |
| P1 | Random bytes -> ops -> HD44780 model shows the same screen as the spec rules; no write outside visible columns | `emsy_lcd_text.c` | property (`prop_lcd_text`) | tested |
| P2 | Random edges + final timeout: reported == final level (no stuck button); emits alternate; edge emits >= 20 ms apart | `emsy_debounce.c` | property (`prop_debounce`) | tested |
| P3 | Ring == unbounded queue keeping the newest 32 | `emsy_ring.c` | property (`prop_ring`) | tested |

Mutation check (2026-12-14): `col >= 16` -> `col > 16` in `lcd_text_step` was caught by I1 (CBMC), P1 and `test_text_overflow_dropped`.
It also exposed that test binaries were not rebuilt when the code under test changed (fixed in the test Makefiles).

## Runtime checks in the QEMU debug kernel

The VM kernel runs with lockdep (PROVE_LOCKING), DEBUG_ATOMIC_SLEEP, KASAN, kmemleak and DEBUG_OBJECTS.
`splat_check` (last VM test) fails the run on any BUG/WARNING/KASAN/lockdep report or kmemleak leak.
Mutation check (2026-12-14): a `WARN_ON(1)` added to `emsy_lcd_probe` failed `splat_check`.
That check first passed vacuously because the VM had no `awk`; fixed by installing every busybox applet
and failing when `awk` is missing.

### Known kernel splats (not from this driver)

Both come from gpiolib in `rpi-6.12.122` and are allow-listed by exact signature in `test/vm/vm_tests.sh`:

| Signature | When | Why it is not ours |
|-----------|------|--------------------|
| `WARNING ... gpiolib.c:455 gpiochip_add_data_with_key` | gpio-sim registering at boot, before our module loads | `lockdep_assert_held(&gpio_devices_lock)` inside gpiolib's own add path |
| `suspicious RCU usage ... gpiolib.c:184` | first `devm_gpiod_get` | `desc_set_label` checks `lockdep_is_held(desc_lock)` while inside `scoped_guard(spinlock, &desc_lock)` |
