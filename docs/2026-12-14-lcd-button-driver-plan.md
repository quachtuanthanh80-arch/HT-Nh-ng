# EMSY LCD 16x2 + Button Driver Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A self-written Linux platform driver (`emsy_lcd`) for an HD44780 16x2 LCD (4-bit GPIO) plus 4 buttons on Raspberry Pi, buildable as module and built-in, with a test program, a 3-item menu demo, an SD-card payload that runs in the lab with no code changes — and a verification layer that is enforced by machines, not by discipline.

**Architecture:** One platform driver bound by device tree (`compatible = "hcmute,emsy-lcd"`) exposes `/dev/lcd` (write + ioctl) and `/dev/buttons` (blocking read/poll of timestamped events). All decision logic (text cursor, debounce, ring; menu/reaction/stats/bars/screen-diff in userspace) lives in kernel-free C files that are example-tested, property-tested and CBMC-proved on the host. The kernel glue is exercised in QEMU `virt` with `gpio-sim`, a debugfs transfer log, and a debug kernel (lockdep, KASAN, kmemleak, atomic-sleep checks) whose splats fail the run.

**Tech Stack:** C (kernel + userspace), Kbuild/Kconfig, DT overlays, `raspberrypi/linux` `rpi-6.12.y`, `aarch64-linux-gnu-` in WSL2 Ubuntu, QEMU, busybox initramfs, systemd; verification: checkpatch, sparse, cppcheck, shellcheck, gcov, CBMC, GitHub Actions, ccache.

**Spec:** `docs/2026-12-14-lcd-button-driver-design.md` (Vietnamese). Executors read both.

## Global Constraints

- Project root (Windows) `D:\baitapnangcao\04_EMSY_Embedded_Systems\Project2_LCD_Driver`; in WSL `$PROJ=/mnt/d/baitapnangcao/04_EMSY_Embedded_Systems/Project2_LCD_Driver`.
- Kernel source and build dirs on WSL ext4 only: `~/emsy/linux` (`rpi-6.12.y`), `~/emsy/build/{vm,pi-m,pi-y}` via `O=`; `CC="ccache aarch64-linux-gnu-gcc"`.
- `ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-` for every kernel and userspace build.
- Pi kernels: `bcm2711_defconfig`; `kernel8-mod.img` (`CONFIG_EMSY_LCD=m`, `LOCALVERSION="-emsy-mod"`), `kernel8-builtin.img` (`=y`, `"-emsy-builtin"`).
- Driver: module `emsy_lcd`, compatible `"hcmute,emsy-lcd"`, Kconfig `EMSY_LCD` (tristate, `depends on GPIOLIB && OF`), path `drivers/misc/emsy_lcd/`, `// SPDX-License-Identifier: GPL-2.0` on every file, `MODULE_LICENSE("GPL")`.
- DT properties: `rs-gpios`, `enable-gpios`, `data-gpios` (exactly 4: D4..D7), `button-gpios` (exactly 4: UP, DOWN, OK, BACK; flags `GPIO_ACTIVE_LOW | GPIO_PULL_UP`).
- GPIO only via descriptor API and `_cansleep` accessors; no integer GPIO numbers.
- `/dev/lcd`, `/dev/buttons` via `misc_register`, mode `0666`.
- Pi pins (BCM): RS=5, E=6, D4=13, D5=19, D6=26, D7=21; UP=17, DOWN=27, OK=22, BACK=23.
- Debounce 20 ms; ring 32 entries, overwrite oldest; `/dev/buttons` single opener (`-EBUSY`).
- Userspace binaries `-static`.
- English code/comments/commits; LCD strings Vietnamese without diacritics.
- **Gates (all must be green to commit — pre-commit hook — and to merge — CI):**
  - `make lint`: `checkpatch.pl --strict --no-tree -f` on `driver/emsy_lcd/*` → 0 errors, 0 warnings, 0 checks; kernel build of our dir with `W=1 C=2` (sparse) → 0 warnings; userspace `-Wall -Wextra -Werror`; `cppcheck --enable=warning,style,performance,portability --error-exitcode=1 --inline-suppr` on `driver/emsy_lcd/*.c user/*.c` (pure files only for driver); `shellcheck` on every `*.sh`.
  - `make check` (example tests), `make prop` (property tests), `make prove` (CBMC), `make cover` (gcov: **100 % line coverage** of every host-compiled `.c` file).
  - `make vm-test` (QEMU) → `ALL VM TESTS PASSED` and **no kernel splat** (see Task 4).
- **Speed budgets** (measured by `scripts/bench.sh`, recorded in `docs/perf.md`): `make lint check prop prove cover` ≤ 60 s; `make vm-test` after a driver-only change ≤ 60 s (module rebuild + boot + all VM tests); cold VM kernel build ≤ 15 min, warm (ccache) ≤ 3 min. Baseline to beat: full `defconfig` arm64 build (~60 min) per change.
- **Bug → property test rule:** any commit whose subject starts with `fix` must change a file under `test/` and add a row (or counterexample seed) to `docs/invariants.md`; enforced by `scripts/ci/check-fix-has-test.sh` in CI and in the `commit-msg` hook.
- **Invariant registry:** `docs/invariants.md` table `ID | invariant | code | verified by (proof / property / runtime / example) | status (proved / tested / counterexample → fixed)`. Every invariant named in this plan has a row.

## Review Focus

1. A tap shorter than the debounce window must still produce a release (no stuck button) — property `P2` (Task 3) + VM `short_tap` (Task 6).
2. A press timestamped before "BAM!" was shown counts as "Som qua!", never a negative/wrapped time — property `P5` (Task 7) + `test_react_press_before_shown_is_early`.
3. Text longer than 16 columns / repeated `echo` never writes past column 15 or into invisible DDRAM — proof `I1` (Task 3) + VM `write_overflow` (Task 5).
4. `lcd_menu` holding `/dev/buttons` makes `lcd_test` fail — must print "stop lcd-menu first" — VM `busy_message` (Task 6).
5. `/proc/stat` counters equal or going backwards (first sample, reboot) give 0 %, not a division by zero or > 100 % — proof `I8` + property `P6` (Task 7).

---

## File Structure

```
Project2_LCD_Driver/
  Makefile                        top-level gates: lint check prop prove cover vm-test pi bench ci
  .gitignore  .githooks/{pre-commit,commit-msg}
  .github/workflows/ci.yml
  docs/                           design, plan, invariants.md, perf.md, wiring.md, lab-runbook.md
  driver/emsy_lcd/
    Kconfig Makefile emsy_lcd.h emsy_types.h
    emsy_lcd_text.{c,h} emsy_debounce.{c,h} emsy_ring.{c,h}     pure, host-verified
    emsy_lcd_priv.h core.c lcd.c buttons.c                     kernel glue, VM-verified
  dts/emsy-lcd-overlay.dts
  user/
    Makefile lcdio.{c,h} sysstat.{c,h} bars.{c,h} menu.{c,h} reaction.{c,h}
    clockfmt.{c,h} screen.{c,h}
    lcd_test.c lcd_menu.c btn_dump.c sim_bounce.c
  test/
    unit/   check.h test_*.c                example tests
    prop/   prop.h prop_*.c                 seeded random property tests
    proofs/ Makefile *_harness.c            CBMC harnesses
    vm/     vm_tests.sh
    fixtures/config.txt
  scripts/
    setup-wsl.sh link-into-kernel.sh build-kernel.sh bench.sh export-patch.sh verify-pi-build.sh
    vm/{vm.config,make-dtb.sh,build-initramfs.sh,run-tests.sh}
    sd/{install-sdcard.sh,install.sh,switch-kernel.sh,lcd-menu.service,test-install-sdcard.sh}
    ci/check-fix-has-test.sh
  patches/
```

---

### Task 1: Repository, toolchain, gate skeleton

**Files:** Create `.gitignore`, `Makefile`, `.githooks/pre-commit`, `.githooks/commit-msg`, `scripts/setup-wsl.sh`, `scripts/ci/check-fix-has-test.sh`, `docs/invariants.md` (header only), `docs/perf.md` (header only).

**Interfaces:**
- Produces: tools on WSL PATH: `aarch64-linux-gnu-gcc`, `qemu-system-aarch64`, `dtc`, `busybox` (static), `ccache`, `sparse`, `cppcheck`, `shellcheck`, `cbmc`, `gcovr`; `~/emsy/linux` on `rpi-6.12.y`.
- Produces top-level `make` targets (each delegates; targets whose sources don't exist yet succeed as no-ops): `lint check prop prove cover vm-test pi bench ci` (`ci` = `lint check prop prove cover vm-test`).
- `check-fix-has-test.sh <rev-range>`: for each commit in range whose subject matches `^fix`, fail unless it touches `test/` **and** `docs/invariants.md`. Prints offending SHAs.
- Hooks: `pre-commit` runs `make lint check prop prove cover` (fast gates only); `commit-msg` applies the fix rule to the pending commit. Enabled with `git config core.hooksPath .githooks`.

- [ ] **Step 1: Test for the fix rule.** `test/ci/test_check_fix.sh`: in a temp git repo, commit `"fix: x"` touching only `src.c` → script exits 1; commit `"fix: y"` touching `test/a.c` and `docs/invariants.md` → exits 0; commit `"feat: z"` touching only `src.c` → exits 0.
- [ ] **Step 2:** Run it → FAIL (script missing).
- [ ] **Step 3:** Write `setup-wsl.sh` (idempotent `apt-get install -y build-essential gcc-aarch64-linux-gnu bc bison flex libssl-dev libncurses-dev git device-tree-compiler qemu-system-arm busybox-static cpio rsync kmod ccache sparse cppcheck shellcheck cbmc gcovr`; shallow clone of the kernel if absent), the fix-rule script, hooks, Makefile skeleton, `.gitignore` (`out/ *.o *.ko *.cmd build/ *.gcda *.gcno`).
- [ ] **Step 4:** Run setup in WSL; `test/ci/test_check_fix.sh` → PASS; `make ci` → exit 0 (all no-ops); `aarch64-linux-gnu-gcc --version`, `cbmc --version`, `make -s -C ~/emsy/linux kernelversion` → `6.12.<n>`.
- [ ] **Step 5:** `git init`, `git config core.hooksPath .githooks`; commit design, plan and the above: `git add -A && git commit -m "Add design, plan, toolchain setup and verification gates"`.

---

### Task 2: UAPI header and pure driver logic (example-tested)

**Files:** Create `driver/emsy_lcd/{emsy_lcd.h,emsy_types.h,emsy_lcd_text.c,emsy_lcd_text.h,emsy_debounce.c,emsy_debounce.h,emsy_ring.c,emsy_ring.h}`; Test `test/unit/{check.h,test_lcd_text.c,test_debounce.c,test_ring.c,Makefile}`.

**Interfaces:**
- `emsy_lcd.h` (includes `<linux/types.h>`, `<linux/ioctl.h>`):
  ```c
  #define EMSY_LCD_ROWS 2
  #define EMSY_LCD_COLS 16
  enum { EMSY_BTN_UP = 0, EMSY_BTN_DOWN = 1, EMSY_BTN_OK = 2, EMSY_BTN_BACK = 3, EMSY_BTN_COUNT = 4 };
  enum { EMSY_CURSOR_HIDDEN = 0, EMSY_CURSOR_UNDERLINE = 1, EMSY_CURSOR_BLINK = 2 };
  struct emsy_btn_event { __u64 timestamp_ns; __u8 button; __u8 pressed; __u8 pad[6]; };
  struct emsy_lcd_pos   { __u8 row; __u8 col; };
  struct emsy_lcd_glyph { __u8 index; __u8 rows[8]; };
  #define EMSY_LCD_IOC_MAGIC 'L'
  #define LCD_IOC_CLEAR           _IO(EMSY_LCD_IOC_MAGIC, 0)
  #define LCD_IOC_SET_CURSOR      _IOW(EMSY_LCD_IOC_MAGIC, 1, struct emsy_lcd_pos)
  #define LCD_IOC_CURSOR_MODE     _IOW(EMSY_LCD_IOC_MAGIC, 2, __u32)
  #define LCD_IOC_SET_CUSTOM_CHAR _IOW(EMSY_LCD_IOC_MAGIC, 3, struct emsy_lcd_glyph)
  ```
- `emsy_types.h`: `__KERNEL__` → `<linux/types.h>`; else `<stdint.h>`, `<stdbool.h>`, typedefs `u8 u32 u64`.
- `emsy_lcd_text.h`:
  ```c
  struct lcd_cursor { u8 row, col; };
  enum lcd_op_kind { LCD_OP_NONE, LCD_OP_CHAR, LCD_OP_CLEAR, LCD_OP_GOTO };
  struct lcd_op { enum lcd_op_kind kind; u8 value; };  /* CHAR: byte; GOTO: DDRAM addr */
  u8 lcd_ddram_addr(u8 row, u8 col);                   /* row0 0x00+col, row1 0x40+col */
  struct lcd_op lcd_text_step(struct lcd_cursor *c, u8 byte);
  ```
  `\f` → CLEAR, (0,0). `\n` → GOTO (row^1, 0). `\r` → GOTO (row, 0). 0x00–0x07 and 0x20–0xFF → CHAR if `col < 16` (col++), else NONE. Other control bytes → NONE.
- `emsy_debounce.h`:
  ```c
  struct debounce { bool reported; bool window_open; u64 window_end_ns; };
  #define EMSY_DEBOUNCE_NS (20ULL * 1000 * 1000)
  bool debounce_edge(struct debounce *d, u64 now_ns, bool level);   /* true => emit(level), opens window */
  bool debounce_timeout(struct debounce *d, bool level);            /* closes window; true => emit(level) */
  ```
  edge: window open && `now < window_end` → false; `level == reported` → false; else set reported, window to `now + EMSY_DEBOUNCE_NS`, true. timeout: close window; `level != reported` → set, true.
- `emsy_ring.h`: `struct emsy_ring { struct emsy_btn_event buf[32]; u32 head; u32 count; };` `void emsy_ring_push(struct emsy_ring *r, const struct emsy_btn_event *e);` `bool emsy_ring_pop(struct emsy_ring *r, struct emsy_btn_event *out);`

- [ ] **Step 1: Failing example tests** (`check.h`: `CHECK(cond)`, `CHECK_EQ(a,b)`, exit code = failures):
  `test_ddram_addr` ((0,0)→0x00, (0,15)→0x0F, (1,0)→0x40, (1,15)→0x4F); `test_text_chars`; `test_text_overflow_dropped` (20×'x' → 16 CHAR + 4 NONE); `test_text_newline_toggles` ((0,5) `\n` → GOTO 0x40, again → 0x00); `test_text_cr` ((1,7) → GOTO 0x40); `test_text_formfeed`; `test_text_custom_and_ignored` (0x03 → CHAR 3, 0x1B → NONE); `test_debounce_press_release` (edge(0,1)→T, edge(5ms,0)→F, edge(8ms,1)→F, timeout(1)→F, edge(100ms,0)→T); `test_debounce_short_tap` (edge(0,1)→T, edge(5ms,0)→F, timeout(0)→T); `test_debounce_same_level_ignored`; `test_ring_fifo`; `test_ring_overwrite` (push 40 with ts=i → pops 8..39).
  `test/unit/Makefile`: host `gcc -Wall -Wextra -Werror --coverage -I../../driver/emsy_lcd -I../../user`, output `build/`.
- [ ] **Step 2:** `make check` → FAIL.
- [ ] **Step 3:** Implement per Interfaces.
- [ ] **Step 4:** `make lint check cover` → PASS, 100 % line coverage of the three `.c` files.
- [ ] **Step 5:** Commit `"Add UAPI header and pure LCD/debounce/ring logic"`.

---

### Task 3: Invariants, property tests and CBMC proofs for driver logic

**Files:** Create `test/prop/{prop.h,prop_lcd_text.c,prop_debounce.c,prop_ring.c,Makefile}`, `test/proofs/{Makefile,lcd_text_harness.c,debounce_harness.c,ring_harness.c}`; Modify `docs/invariants.md`.

**Interfaces:**
- `prop.h`: `uint64_t prop_rand(void)` (xorshift64*), seed from env `PROP_SEED` (default: time-based, **always printed** as `seed=<n>`), iterations from `PROP_ITERS` (default 20000); `PROP_ASSERT(cond)` prints `seed=… iter=…` and the failing expression, exits 1. A failing seed is replayed by `PROP_SEED=<n> make prop`; any counterexample found becomes a fixed-seed regression case appended to `test/prop/regressions.txt` (one `file seed` per line), which `make prop` always runs first.
- `test/proofs/Makefile`: for each harness `cbmc <harness> <sources> -I… --bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --conversion-check --unwind 40 --unwinding-assertions`; target fails on any `VERIFICATION FAILED`.

Invariants (rows to add to `docs/invariants.md`):
- **I1** (text, inductive): if `row ≤ 1 && col ≤ 16` before `lcd_text_step`, then after it `row ≤ 1 && col ≤ 16`; a CHAR is emitted only if the pre-state `col < 16`; every GOTO value ∈ `[0x00,0x0F] ∪ [0x40,0x4F]`; CLEAR ⇒ post-state (0,0). Proof: harness with nondeterministic valid cursor and byte → proves it for **all** byte sequences by induction.
- **I2** (`lcd_ddram_addr`): for `row ≤ 1, col ≤ 15` result ∈ the visible DDRAM ranges. Proof.
- **I3** (debounce, inductive): after `debounce_timeout(d, L)`, `d.reported == L` and window closed. Proof over arbitrary `struct debounce` state.
- **I4** (debounce): emitted levels strictly alternate (never two emits with the same level). Proof: harness calls edge/timeout on nondet inputs twice, tracks last emitted level.
- **I5** (ring): `count ≤ 32 && head < 32` is preserved by push and pop; pop on empty returns false and leaves state unchanged. Proof.
- **P1** (text property): random byte strings (len ≤ 200, biased toward `\n \r \f` and printable) → model screen (2×16 array) built by applying ops equals reference model built directly from the spec rules.
- **P2** (debounce property): random edge sequences (nondecreasing times, gaps 0–50 ms, random levels) ending with `timeout(final_level)` → `reported == final_level`; emits alternate; no two emitted edges closer than 20 ms except the timeout emit.
- **P3** (ring model): random push/pop sequences vs. a reference "unbounded list, keep last 32" model → identical pops.

- [ ] **Step 1:** Write the three property files and three harnesses per the invariants above.
- [ ] **Step 2:** Mutation check (proves the checks bite): temporarily change `col < 16` to `col <= 16` in `lcd_text_step` → `make prove` must report `VERIFICATION FAILED` for I1 and `make prop` must fail P1; revert. Record "mutation detected" in `docs/invariants.md`.
- [ ] **Step 3:** `make prop prove` → all PASS on the real code; fill status `proved` (I1–I5) / `tested` (P1–P3).
- [ ] **Step 4:** `make lint check prop prove cover` ≤ 60 s (record time in `docs/perf.md`).
- [ ] **Step 5:** Commit `"Add property tests, CBMC proofs and invariant registry for driver logic"`.

---

### Task 4: Driver skeleton, kernel integration, fast debug VM harness

**Files:** Create `driver/emsy_lcd/{Kconfig,Makefile,core.c,emsy_lcd_priv.h,lcd.c,buttons.c}` (lcd.c/buttons.c: stubs returning 0), `scripts/{link-into-kernel.sh,build-kernel.sh,bench.sh}`, `scripts/vm/{vm.config,make-dtb.sh,build-initramfs.sh,run-tests.sh}`, `test/vm/vm_tests.sh`.

**Interfaces:**
- `emsy_lcd_priv.h`:
  ```c
  struct emsy_lcd {
      struct device *dev;
      struct gpio_desc *rs, *en;
      struct gpio_descs *data, *btns;
      struct dentry *dbg_dir;
      /* Tasks 5–6 add their fields */
  };
  int  emsy_lcd_setup(struct emsy_lcd *p);   void emsy_lcd_teardown(struct emsy_lcd *p);
  int  emsy_btn_setup(struct emsy_lcd *p);   void emsy_btn_teardown(struct emsy_lcd *p);
  ```
- `link-into-kernel.sh <kdir>`: rsync driver dir into `<kdir>/drivers/misc/emsy_lcd/`; idempotently hook `drivers/misc/Kconfig` (`source` line before final `endmenu`) and `drivers/misc/Makefile` (`obj-$(CONFIG_EMSY_LCD) += emsy_lcd/`).
- `build-kernel.sh vm [--module-only]`: config = `tinyconfig` + `scripts/vm/vm.config` merged with `scripts/kconfig/merge_config.sh`, then `olddefconfig`; build `Image modules`; copy `Image`, `emsy_lcd.ko` to `$PROJ/out/vm/`. `--module-only`: `make M=drivers/misc/emsy_lcd W=1 C=2 modules` only.
- `vm.config` must enable at least: `64BIT PRINTK TTY SERIAL_AMBA_PL011 SERIAL_AMBA_PL011_CONSOLE BLK_DEV_INITRD RD_GZIP BINFMT_ELF BINFMT_SCRIPT PROC_FS SYSFS DEVTMPFS DEVTMPFS_MOUNT MODULES MODULE_UNLOAD FUTEX EPOLL OF GPIOLIB GPIO_SIM CONFIGFS_FS DEBUG_FS` and the debug set `PROVE_LOCKING DEBUG_ATOMIC_SLEEP KASAN KASAN_GENERIC DEBUG_KMEMLEAK DEBUG_OBJECTS DEBUG_OBJECTS_WORK DEBUG_OBJECTS_TIMERS`, `EMSY_LCD=m`. Builder adds whatever else is needed to boot QEMU `virt` (GIC, arch timer, PSCI are default on arm64).
- `make-dtb.sh`: `qemu-system-aarch64 -M virt,dumpdtb=… -cpu cortex-a57 -m 512 -smp 2`; decompile; append root block with `gpio-sim` (`compatible = "gpio-simulator"`, child `bank0: bank0 { gpio-controller; #gpio-cells = <2>; ngpios = <16>; }`) and `emsy-lcd` node: RS=bank0 0, E=1, D4..D7=2..5, buttons 8..11 flags `17`; compile to `out/vm/virt-emsy.dtb`. Run QEMU with the same `-cpu -m -smp`.
- `build-initramfs.sh`: busybox static, `/init` mounts proc/sys/devtmpfs/debugfs, `insmod /emsy_lcd.ko`, runs `/tests/vm_tests.sh`, then `rmmod`, `echo scan > /sys/kernel/debug/kmemleak`, prints the `splat_check` result, `poweroff -f`. Includes `out/vm/emsy_lcd.ko`, `vm_tests.sh`, `user/build/aarch64/*`.
- `run-tests.sh`: boot under `timeout 120`; exit 0 iff output has `ALL VM TESTS PASSED` **and** `NO KERNEL SPLATS`.
- `vm_tests.sh`: helper `t <name> <cmd…>` → `PASS name`/`FAIL name`; `sim_line N` → path of `/sys/devices/platform/*gpio-sim*/gpiochip*/sim_gpio$N`; last test `splat_check`: `dmesg` and `/sys/kernel/debug/kmemleak` contain none of `BUG:`, `WARNING:`, `KASAN`, `possible circular locking`, `sleeping function called from invalid context`, `unreferenced object` → prints `NO KERNEL SPLATS`.
- `bench.sh`: times `make lint check prop prove cover`, `build-kernel.sh vm --module-only && run-tests.sh`, and (with `--cold`) a full VM kernel build; appends a dated row to `docs/perf.md`; exits 1 if any budget in Global Constraints is exceeded.

- [ ] **Step 1: Failing VM tests:** `probe_ok` (`dmesg | grep -q "emsy_lcd: probed (4 data, 4 buttons)"`), and `splat_check`.
- [ ] **Step 2:** `make vm-test` → FAIL (empty probe).
- [ ] **Step 3:** Implement `core.c`: platform driver, `of_match_table` `"hcmute,emsy-lcd"`; probe: `devm_gpiod_get(dev,"rs",GPIOD_OUT_LOW)`, `"enable"`, `devm_gpiod_get_array(dev,"data",GPIOD_OUT_LOW)`, `"button"` `GPIOD_IN`; `-EINVAL` + `dev_err` if an array's `ndescs != 4`; debugfs dir `emsy_lcd`; `emsy_lcd_setup` then `emsy_btn_setup` with unwind; `pr_info("emsy_lcd: probed (%u data, %u buttons)\n", …)`. remove: teardowns in reverse, `debugfs_remove_recursive`. Kconfig/Makefile per Global Constraints; `emsy_lcd-y := core.o lcd.o buttons.o emsy_lcd_text.o emsy_debounce.o emsy_ring.o`. Add the `make lint` kernel part: `build-kernel.sh vm --module-only` must produce no warnings (fail the target on any `warning:` line).
- [ ] **Step 4:** `make lint vm-test` → PASS; `scripts/bench.sh --cold` → within budgets; record cold/warm/incremental times and the defconfig baseline estimate in `docs/perf.md`.
- [ ] **Step 5:** Commit `"Add driver skeleton, kernel integration and fast debug QEMU harness"`.

---

### Task 5: LCD protocol, `/dev/lcd`, xfer log, `lcd_test` (LCD part)

**Files:** Modify `driver/emsy_lcd/{lcd.c,emsy_lcd_priv.h}`, `test/vm/vm_tests.sh`, `docs/invariants.md`; Create `user/{Makefile,lcdio.c,lcdio.h,lcd_test.c}`.

**Interfaces:**
- Consumes: `lcd_text_step`, `lcd_ddram_addr` (Task 2).
- Produces (lcd.c): `void emsy_lcd_cmd(struct emsy_lcd *p, u8 cmd)`, `void emsy_lcd_data(struct emsy_lcd *p, u8 val)`; fields `struct mutex lcd_lock; struct lcd_cursor cur; struct miscdevice lcd_misc;` + xfer log.
- debugfs `emsy_lcd/xfer`: read → one line per transfer, oldest first, last 256: `N %X` (init nibble), `C %02X`, `D %02X`; any write clears.
- `user/lcdio.h`: `int lcd_open(void);` `int lcd_put_lines(int fd, const char *l0, const char *l1);` (SET_CURSOR + 16 bytes space-padded per row) `int lcd_load_glyph(int fd, unsigned index, const unsigned char rows[8]);`
- `lcd_test [--no-buttons]`: prints `PASS/FAIL <name>`, exit 0 iff all pass; `open` failure → `cannot open /dev/lcd: <strerror>`, exit 2.
- `user/Makefile`: cross static build of existing tools into `user/build/aarch64/` (`-O2 -Wall -Wextra -Werror -I../driver/emsy_lcd`).
- Runtime invariant **I6**: every LCD transfer happens with `lcd_lock` held — `lockdep_assert_held(&p->lcd_lock)` at the top of `emsy_lcd_cmd`/`emsy_lcd_data` (after init). Registry row, verified by `runtime` (lockdep in VM).

- [ ] **Step 1: Failing VM tests:** `init_sequence` (first 8 xfer lines = `N 3`,`N 3`,`N 3`,`N 2`,`C 28`,`C 0C`,`C 01`,`C 06`); `write_text` (`printf 'Hi'` → `D 48`,`D 69`); `write_controls` (`printf '\fA\nB'` → `C 01`,`D 41`,`C C0`,`D 42`); `write_overflow` (`printf '\f%020d' 0` → exactly 16 `D` lines); `lcd_test_nobuttons` (exit 0); `glyph_cgram_addr` (after `lcd_test --no-buttons`, log contains `C 78`). `lcd_test` LCD checks: `clear_ok`, `cursor_ok` (1,15), `cursor_bad_row` (2,0 → EINVAL), `cursor_bad_col` (0,16 → EINVAL), `mode_ok` (0,1,2), `mode_bad` (3 → EINVAL), `glyph_ok` (index 7), `glyph_bad` (8 → EINVAL), `unknown_ioctl` (`_IO('L',99)` → ENOTTY).
- [ ] **Step 2:** `make vm-test` → new tests FAIL.
- [ ] **Step 3:** Implement `lcd.c`: nibble = set D4..D7 (`gpiod_set_array_value_cansleep`), E high `udelay(1)`, E low `udelay(1)`. Init: `msleep(50)`; 0x3 + `msleep(5)`; 0x3 + `usleep_range(150,200)`; 0x3; 0x2; cmds 0x28, 0x0C, 0x01, 0x06. cmd/data: RS low/high, high then low nibble, `usleep_range(50,100)`; 0x01/0x02 `usleep_range(2000,2500)`. `write()`: 64-byte chunks, under `lcd_lock`, `lcd_text_step` per byte (CHAR→data, CLEAR→0x01, GOTO→`0x80|addr`), return `count`. ioctl under lock: CLEAR; SET_CURSOR (EINVAL unless row<2 && col<16); CURSOR_MODE 0:0x0C 1:0x0E 2:0x0D else EINVAL; SET_CUSTOM_CHAR (EINVAL if >7; `0x40|idx<<3`, 8 bytes `&0x1F`, restore `0x80|addr(cur)`); unknown ENOTTY; copy failure EFAULT. `misc_register("lcd", 0666)`; debugfs `xfer`. Implement `lcdio.c`, `lcd_test.c` (LCD part).
- [ ] **Step 4:** `make ci` → PASS (incl. `NO KERNEL SPLATS`).
- [ ] **Step 5:** Commit `"Implement HD44780 LCD, /dev/lcd ioctls, xfer log and lcd_test"`.

---

### Task 6: Buttons, `/dev/buttons`, `btn_dump`, `sim_bounce`, `lcd_test` (buttons)

**Files:** Modify `driver/emsy_lcd/{buttons.c,emsy_lcd_priv.h}`, `user/lcd_test.c`, `test/vm/vm_tests.sh`, `docs/invariants.md`; Create `user/{btn_dump.c,sim_bounce.c}`.

**Interfaces:**
- Consumes: `debounce_*`, `emsy_ring_*`.
- Fields: `struct emsy_btn { int irq; u64 edge_ns; struct debounce db; struct delayed_work settle; u8 id; struct emsy_lcd *p; } btn[EMSY_BTN_COUNT]; struct mutex btn_lock; spinlock_t ring_lock; struct emsy_ring ring; wait_queue_head_t wq; atomic_t btn_open; struct miscdevice btn_misc;`
- `btn_dump [-n N] [-t MS] [--drain]`: prints `"%u %u %llu\n"` (button, pressed, ts); `-n` exit 0 after N; `-t` exit 1 on timeout; `--drain` nonblocking, exit 0 at first EAGAIN.
- `sim_bounce <line> <pattern>[:ms]`: each `d`/`u` writes `pull-down`/`pull-up` to `sim_line`'s `pull`, then sleeps `ms` (default 2).
- Runtime invariants: **I7** no sleeping call in hard-IRQ context (DEBUG_ATOMIC_SLEEP); **I9** no leak/use-after-free across `rmmod`/`insmod` (KASAN + kmemleak). Registry rows, verified `runtime`.

- [ ] **Step 1: Failing VM tests:** `press_release` (`btn_dump -n 2 -t 3000 > /tmp/o &`; `sim_bounce 8 d:100`; `sim_bounce 8 u:100` → `0 1`, `0 0`); `bounce_single_press` (`sim_bounce 9 dudud:2`, sleep 0.1, drain → exactly `1 1`; `sim_bounce 9 u:100`, drain → exactly `1 0`); `short_tap` (`sim_bounce 10 du:5`, sleep 0.1, drain → `2 1`, `2 0`); `overflow_keeps_newest` (line 11, `du`×20 at `:40`, drain → 32 lines, last starts `3 0`); `timestamps_monotonic`; `buttons_busy`, `buttons_nonblock` (in `lcd_test`, which opens `/dev/buttons` once `O_RDONLY|O_NONBLOCK` before button checks); `busy_message` (with `btn_dump -t 2000 &` holding it, `lcd_test --no-buttons` prints `/dev/buttons busy: stop lcd-menu first (sudo systemctl stop lcd-menu)` and exits 3); `rmmod_insmod` (last before `splat_check`: `rmmod emsy_lcd`, `/dev/lcd` gone, `insmod`, `/dev/buttons` back).
- [ ] **Step 2:** `make vm-test` → FAIL.
- [ ] **Step 3:** Implement `buttons.c`: `devm_request_threaded_irq(irq, hard, thread, IRQF_TRIGGER_RISING|IRQF_TRIGGER_FALLING|IRQF_ONESHOT, "emsy_btn", btn)`. Hard: `btn->edge_ns = ktime_get_ns(); return IRQ_WAKE_THREAD;` only. Thread: `level = gpiod_get_value_cansleep()`; under `btn_lock` `debounce_edge(&db, edge_ns, level)`; on true push `{edge_ns,id,level}` (under `ring_lock`), `wake_up_interruptible`, `mod_delayed_work(system_wq, &settle, nsecs_to_jiffies(EMSY_DEBOUNCE_NS) + 1)`. Settle: read level, `debounce_timeout`; on true push with `ktime_get_ns()`. Initial `reported` = level at setup. fops: open `atomic_cmpxchg` else EBUSY; release clears; read needs `count >= sizeof(event)` else EINVAL, returns whole events, blocks unless O_NONBLOCK (EAGAIN); poll → `EPOLLIN|EPOLLRDNORM` when non-empty. Teardown: `misc_deregister`, `disable_irq` each, `cancel_delayed_work_sync` each. Implement `btn_dump`, `sim_bounce`, `lcd_test` button part (interactive without `--no-buttons`: prompts `Bam UP/DOWN/OK/BACK` on terminal and LCD; exactly one press+release per button within 10 s → `PASS btn_up` …).
- [ ] **Step 4:** `make ci` → PASS twice in a row (flakiness check).
- [ ] **Step 5:** Commit `"Add interrupt-driven debounced buttons and /dev/buttons"`.

---

### Task 7: Userspace logic modules (example, property, proof)

**Files:** Create `user/{sysstat,bars,menu,reaction,clockfmt,screen}.{c,h}`; Test `test/unit/test_{sysstat,bars,menu,reaction,clockfmt,screen}.c`, `test/prop/prop_{bars,reaction,sysstat,menu,screen}.c`, `test/proofs/{sysstat_harness.c,bars_harness.c}`; Modify `docs/invariants.md`.

**Interfaces** (renders fill `char lines[2][17]`, NUL-terminated, ≤ 16 chars):
- `sysstat.h`: `struct cpu_sample { unsigned long long busy, total; };` `int parse_proc_stat(const char *text, struct cpu_sample *out);` (first `cpu ` line; busy = total − idle − iowait; 0 ok / −1) `int cpu_percent(const struct cpu_sample *prev, const struct cpu_sample *cur);` (0..100; 0 if prev NULL, total delta ≤ 0, or busy delta < 0) `int parse_meminfo(const char *text, int *percent);` ((MemTotal − MemAvailable)·100 / MemTotal; −1 if a field is missing or MemTotal 0).
- `bars.h`: `void bar_glyph(unsigned level, unsigned char rows[8]);` (level 1..5: leftmost `level` of 5 columns, all 8 rows) `void bar_render(char *out, unsigned cells, int percent);` (percent clamped to 0..100; units = percent·cells·5/100 floor; `'\x05'` full, `'\x01'..'\x04'` partial, `' '` empty) `void res_render(int cpu, int ram, char lines[2][17]);` (`"CPU"` + bar(8) + `" "` + `"%3d%%"`; `"RAM"` same).
- `menu.h`: `enum screen { SCR_MENU, SCR_CLOCK, SCR_RES, SCR_REACT };` `struct menu { enum screen scr; int sel; };` `void menu_init(struct menu *m);` `enum screen menu_button(struct menu *m, int button);` (MENU: UP/DOWN wrap, OK enters sel 0→CLOCK, 1→RES, 2→REACT; other screens: BACK → MENU, else unchanged) `void menu_render(const struct menu *m, char lines[2][17]);` Items `"1.Dong ho"`, `"2.Tai nguyen"`, `"3.Phan xa"`; selected prefixed `'>'`, other `' '`; window: items `sel, sel+1` when `sel < 2`, else `1, 2`.
- `reaction.h`: `enum react_state { R_IDLE, R_WAITING, R_GO_DUE, R_GO, R_RESULT, R_EARLY };` `struct react { enum react_state st; uint64_t go_at_ns, shown_ns; unsigned last_ms, best_ms; };` `void react_init(struct react *r);` `void react_ok(struct react *r, uint64_t now_ns, unsigned rand_ms, uint64_t event_ns);` (IDLE/RESULT/EARLY → WAITING, go_at = now + rand_ms; WAITING/GO_DUE → EARLY; GO: `event_ns < shown_ns` → EARLY, else last = (event−shown)/1e6 ms, best = min, RESULT) `void react_tick(struct react *r, uint64_t now_ns);` `void react_shown(struct react *r, uint64_t shown_ns);` `void react_render(const struct react *r, char lines[2][17]);` Texts: IDLE `"Do phan xa"/"OK: bat dau"`; WAITING, GO_DUE `"San sang..."/""`; GO `"BAM!"/""`; RESULT `"%u ms"/"Ky luc: %u ms"`; EARLY `"Som qua!"/"OK: thu lai"`.
- `clockfmt.h`: `void clock_render(const struct tm *t, char lines[2][17]);` → `"    HH:MM:SS"`, `"   DD/MM/YYYY"`.
- `screen.h` (makes redraws cheap — only changed cells go to the LCD): `struct lcd_write { unsigned char row, col, len; char text[16]; };` `int screen_diff(const char old_[2][17], const char new_[2][17], struct lcd_write out[4]);` returns number of writes (each a maximal run of changed cells; runs separated by ≤ 2 unchanged cells are merged); `void screen_apply(char s[2][17], const struct lcd_write *w, int n);`

Invariants: **I8** `cpu_percent` ∈ [0,100] and no division by zero / overflow for all 64-bit inputs (proof). **I10** `bar_render` writes exactly `cells` bytes, in bounds, for any `int percent`, `cells ≤ 16` (proof). **P4** bars: filled units monotonic non-decreasing in percent. **P5** reaction: for any random op sequence, `last_ms` only changes on an event with `event_ns ≥ shown_ns`; `best_ms` = min of all results; state machine never reaches GO without `react_shown`. **P6** sysstat: random sample pairs incl. decreasing counters → 0..100. **P7** menu: `sel ∈ [0,2]` always; BACK from any screen → MENU. **P8** screen: `screen_apply(old, screen_diff(old,new))` == new; total written bytes ≤ changed cells + 2·(writes−1).

- [ ] **Step 1: Failing tests:** examples — `test_parse_proc_stat` (`"cpu  10 0 10 70 10 0 0 0 0 0\n"` → total 100, busy 20), `test_cpu_percent` ({20,100}→{70,200} = 50), `test_cpu_percent_zero_delta` (equal → 0, prev NULL → 0), `test_parse_meminfo` (1000/250 → 75; missing MemAvailable → −1), `test_bar_render` (8 cells: 0 % spaces; 100 % 8×`\x05`; 50 % 4×`\x05`+4 spaces; 53 % 4×`\x05`,`\x01`,3 spaces), `test_bar_glyph` (3 → rows 0x1C; 5 → 0x1F), `test_res_render` ((45,100) → `"CPU"`+bar+`"  45%"`, len 16; line1 ends `"100%"`), `test_menu_nav`, `test_menu_render`, `test_react_flow` (ok(0,3000) → WAITING; tick 2999 ms → WAITING; 3000 ms → GO_DUE; shown 3001 ms → GO; ok(event 3251 ms) → RESULT 250, best 250, render `"250 ms"`), `test_react_early`, `test_react_press_before_shown_is_early` (shown 5000 ms, event 4990 ms → EARLY), `test_react_best_keeps_min` (300, 280, 400 → 280), `test_clock_render` (2026-12-14 09:05:07), `test_screen_diff_single_char` (one cell changed → 1 write, len 1), `test_screen_diff_identical` (0 writes). Properties P4–P8, proofs I8, I10.
- [ ] **Step 2:** `make check prop prove` → FAIL.
- [ ] **Step 3:** Implement the six modules.
- [ ] **Step 4:** `make lint check prop prove cover` → PASS, 100 % coverage, ≤ 60 s.
- [ ] **Step 5:** Commit `"Add menu, reaction, bars, stats, clock and screen-diff logic with properties and proofs"`.

---

### Task 8: `lcd_menu` application + systemd unit

**Files:** Create `user/lcd_menu.c`, `scripts/sd/lcd-menu.service`; Modify `test/vm/vm_tests.sh`, `scripts/vm/build-initramfs.sh`.

**Interfaces:**
- Consumes: Task 5 `lcdio`, Task 7 modules, `/dev/buttons`.
- `lcd_menu` (no args): load glyphs 1..5 (`bar_glyph`), `menu_init`, draw. Loop: `poll` `/dev/buttons` with 50 ms timeout; only `pressed == 1` acts. Render current screen into `new`, `screen_diff(shown, new)`, for each write: SET_CURSOR + write `len` bytes, then `screen_apply(shown, …)`. Clock/resources re-render each second (resources keep previous `cpu_sample`). Reaction: entering SCR_REACT → `react_init`; OK → `react_ok(now, 2000 + rand() % 3000, ev.timestamp_ns)`; each loop `react_tick`; on GO_DUE write GO lines, then `react_shown(clock_gettime(CLOCK_MONOTONIC))`. Cannot open a device → exit 1.
- `lcd-menu.service`: `[Unit] StartLimitIntervalSec=0`; `[Service] ExecStart=/usr/local/bin/lcd_menu`, `Restart=always`, `RestartSec=2`; `[Install] WantedBy=multi-user.target`.

- [ ] **Step 1: Failing VM tests:** `menu_smoke` (clear xfer; `lcd_menu &`; sleep 1; log has `D 3E`; DOWN then OK (lines 9, 10 via `sim_bounce d:50` / `u:50`); sleep 1.5; log has `D 43`,`D 50`,`D 55`; BACK; kill); `menu_idle_quiet` (in the clock screen, over 3 s the xfer log grows by ≤ 3·8 `D` lines — only changed digits are written). Both run before `rmmod_insmod`.
- [ ] **Step 2:** `make vm-test` → FAIL.
- [ ] **Step 3:** Implement `lcd_menu.c` and the unit.
- [ ] **Step 4:** `make ci` → PASS.
- [ ] **Step 5:** Commit `"Add lcd_menu demo app with diffed redraws and systemd unit"`.

---

### Task 9: Free CI (GitHub Actions)

**Files:** Create `.github/workflows/ci.yml`, `docs/ci.md`.

**Interfaces:**
- Job `fast` (`ubuntu-24.04`, every push/PR): install the Task 1 apt set, `make lint check prop prove cover`, `scripts/ci/check-fix-has-test.sh ${{ github.event.before }}..${{ github.sha }}` (PR: base..head).
- Job `vm` (needs `fast`): cache `~/emsy/linux` (key: branch name) and `~/.cache/ccache` (key: hash of `scripts/vm/vm.config` + kernel HEAD); `make vm-test`; upload QEMU log as artifact on failure.
- Job `pi` (on `workflow_dispatch` and tags `v*` only — long build): `make pi`, `scripts/verify-pi-build.sh`, upload `out/pi/` as artifact (an SD payload the team can download).
- `PROP_ITERS=100000` in CI (10× local) with the seed printed; a nightly `schedule` run repeats `make prop` with fresh seeds.
- `docs/ci.md`: how to push to a GitHub repo (private repos get 2,000 free minutes/month; public repos are unlimited), how to re-run a failing seed locally.
- **Requires the user's OK before any push**: creating the GitHub repo and pushing is outward-facing. The executor prepares the workflow and asks; without a remote, `make ci` + hooks are the gate.

- [ ] **Step 1:** Validate the workflow locally: `actionlint .github/workflows/ci.yml` (install via `go install` or the release binary) → no errors.
- [ ] **Step 2:** Introduce a deliberate failing property (flip an assertion) on a scratch branch, run `make ci` → FAIL; revert.
- [ ] **Step 3:** After the user approves a remote: push, confirm `fast` and `vm` jobs green; trigger `pi` once via `workflow_dispatch`; record durations in `docs/perf.md`.
- [ ] **Step 4:** Commit `"Add GitHub Actions CI with lint, proofs, properties, VM and Pi jobs"`.

---

### Task 10: Pi kernels (module + built-in) and DT overlay

**Files:** Create `dts/emsy-lcd-overlay.dts`, `scripts/export-patch.sh`, `scripts/verify-pi-build.sh`; Modify `scripts/build-kernel.sh` (`pi-m`, `pi-y`), `Makefile` (`pi`).

**Interfaces:**
- `out/pi/`: `kernel8-mod.img`, `kernel8-builtin.img`, `modules-mod/`, `modules-builtin/` (`modules_install INSTALL_MOD_PATH=… INSTALL_MOD_STRIP=1`), `emsy_lcd.ko` (copied out of `modules-mod` and **deleted there**), `overlays/emsy-lcd.dtbo`.
- Overlay: `/plugin/`, `compatible = "brcm,bcm2835"`, `target-path = "/"`, node `emsy_lcd: emsy-lcd` on `&gpio` with Global-Constraints pins; data/control `GPIO_ACTIVE_HIGH`, buttons `(GPIO_ACTIVE_LOW | GPIO_PULL_UP)`. Build: `cpp -nostdinc -I ~/emsy/linux/include -undef -x assembler-with-cpp | dtc -@ -W no-unit_address_vs_reg -I dts -O dtb`; dtc must print no warnings.
- `export-patch.sh` → `patches/0001-misc-add-emsy_lcd-driver.patch` (`git add -N` + `git diff` in `~/emsy/linux`).

- [ ] **Step 1:** Write `verify-pi-build.sh`: `CONFIG_EMSY_LCD=m` in `pi-m/.config`, `=y` in `pi-y/.config`; `emsy_lcd_probe` in `pi-y/System.map`; `modinfo -F vermagic out/pi/emsy_lcd.ko` contains `-emsy-mod`; `modinfo -F alias` contains `of:N*T*Chcmute,emsy-lcd`; no `emsy_lcd.ko` under `modules-mod`; `fdtdump` of the dtbo shows `hcmute,emsy-lcd` and a `__fixups__` entry for `gpio`; `pi-y` build log has no warnings from `drivers/misc/emsy_lcd`.
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3:** Implement targets (`bcm2711_defconfig`, `scripts/config --set-str LOCALVERSION … -m|-e EMSY_LCD`, `olddefconfig`, `make Image modules dtbs`), overlay, export script. Run builds in the background.
- [ ] **Step 4:** `verify-pi-build.sh` → PASS; patch contains `drivers/misc/{Kconfig,Makefile}` hunks.
- [ ] **Step 5:** Commit `"Build Pi module/built-in kernels and DT overlay"`.

---

### Task 11: SD payload, installer, wiring and lab runbook

**Files:** Create `scripts/sd/{install-sdcard.sh,install.sh,switch-kernel.sh,test-install-sdcard.sh}`, `test/fixtures/config.txt`, `docs/wiring.md`, `docs/lab-runbook.md`.

**Interfaces:**
- `install-sdcard.sh <boot_dir>` (WSL, SD FAT partition, after Raspberry Pi Imager wrote **Raspberry Pi OS Lite 64-bit** with SSH and user `pi`): copy both kernel images and `overlays/emsy-lcd.dtbo`; create `<boot_dir>/emsy/` with `modules-mod.tar.gz`, `modules-builtin.tar.gz`, `emsy_lcd.ko`, `bin/{lcd_menu,lcd_test,btn_dump}`, `lcd-menu.service`, `install.sh`, `switch-kernel.sh`; idempotently append `dtoverlay=emsy-lcd`, `enable_uart=1` under `[all]`; never set `kernel=`. (Windows cannot write the Pi's ext4 root and WSL cannot mount USB card readers — hence the one-time on-Pi installer.)
- `install.sh` (on the Pi, `sudo bash /boot/firmware/emsy/install.sh`, idempotent): untar both module trees to `/lib/modules`, `depmod` both, `emsy_lcd.ko` → `/opt/emsy/`, binaries → `/usr/local/bin`, unit → `/etc/systemd/system`, `systemctl enable lcd-menu`, `timedatectl set-timezone Asia/Ho_Chi_Minh`, `switch-kernel.sh builtin`.
- `switch-kernel.sh <builtin|mod|stock> [--no-reboot]`: rewrite/remove the `kernel=` line under `[all]` in `${CONFIG_TXT:-/boot/firmware/config.txt}`.

- [ ] **Step 1:** `test-install-sdcard.sh`: temp dir with `test/fixtures/config.txt` (a stock Pi OS config); run `install-sdcard.sh` twice → files present, `dtoverlay=emsy-lcd` exactly once, no `kernel=`; `CONFIG_TXT=… switch-kernel.sh mod --no-reboot` → exactly one `kernel=kernel8-mod.img`; `stock` removes it.
- [ ] **Step 2:** Run → FAIL. **Step 3:** Implement. **Step 4:** Run → PASS; `make lint` (shellcheck) clean.
- [ ] **Step 5:** Write `docs/wiring.md` (pin table BCM + header pin; LCD pin-by-pin incl. RW→GND, V0 pot, backlight resistor unless on-module; buttons to GND; ASCII breadboard; **74HCT245 variant**: VCC 5 V, DIR→5 V, /OE→GND, A1–A6 from Pi RS/E/D4–D7, B1–B6 to LCD) and `docs/lab-runbook.md` (shopping list; pre-lab checklist; first boot on stock kernel → SSH or USB-TTL serial (pins 8/10, 115200) → `install.sh`; **Đáp ứng** demo: `switch-kernel.sh mod`, `sudo insmod /opt/emsy/emsy_lcd.ko`, `lsmod | grep emsy`, `ls -l /dev/lcd /dev/buttons`, `echo "Xin chao" > /dev/lcd`, menu appears within 2 s, `sudo systemctl stop lcd-menu && sudo rmmod emsy_lcd`; **Tốt** demo: `switch-kernel.sh builtin`, `/dev/lcd` present at boot, `grep emsy /lib/modules/$(uname -r)/modules.builtin`; `lcd_test` needs `lcd-menu` stopped; troubleshooting: contrast pot, 74HCT245 swap, `dmesg | grep emsy`, `cat /sys/kernel/debug/emsy_lcd/xfer`, `sudo date -s` without network).
- [ ] **Step 6:** Commit `"Add SD payload, installer, kernel switch, wiring and lab runbook"`.

---

### Task 12: Deletion pass — smallest codebase that keeps every gate green

**Files:** Modify any; Create `docs/simplification.md`.

**Interfaces:** none new. Rule: a line stays only if a spec requirement or a test/proof/invariant needs it.

- [ ] **Step 1:** Measure baseline: `cloc driver user scripts test` and `make cover` report → record in `docs/simplification.md` (LOC per directory, coverage, `make ci` time).
- [ ] **Step 2:** List deletion candidates with the reason each is safe: code with 0 coverage on the host or never hit in the VM (temporarily add `pr_debug` counters or `gcov` on userspace tools under QEMU-user), duplicated helpers between `lcd_test`/`lcd_menu`/`btn_dump`, script options nobody calls, defensive checks already proven unnecessary by I1–I10 (keep the ones guarding user input: ioctl args, read sizes).
- [ ] **Step 3:** Delete in small commits; after each, `make ci` must stay green (and `verify-pi-build.sh` if Kbuild/overlay/scripts changed). A deletion that turns a gate red is reverted, not patched around.
- [ ] **Step 4:** Target: **half** the non-test LOC of the Step 1 baseline. If a deletion would drop a spec requirement, stop there and record the final ratio and why in `docs/simplification.md`.
- [ ] **Step 5:** Re-run `scripts/bench.sh`; commit `"Simplify: remove unneeded code (N → M LOC)"`.

---

### Task 13: Lab bring-up (manual, week 8)

Results recorded in `docs/lab-runbook.md`.

- [ ] **Step 1:** Stock boot → `install.sh` → built-in kernel: `dmesg | grep emsy_lcd` shows `probed (4 data, 4 buttons)`; LCD shows the menu.
- [ ] **Step 2:** `sudo systemctl stop lcd-menu && lcd_test` → all PASS; text and glyphs visibly correct.
- [ ] **Step 3:** All 3 menu items work; reaction times plausible (150–500 ms).
- [ ] **Step 4:** Switch to `mod`; run the Đáp ứng script end to end.
- [ ] **Step 5:** Any hardware bug found → fixed at home under the bug → property-test rule (a `fix` commit with a new test and an `invariants.md` row), `make ci` green, SD payload refreshed before week 9.
