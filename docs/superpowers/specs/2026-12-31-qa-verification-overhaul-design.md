# Thiết kế: Nâng cấp QA/QC, Kiểm chứng Hình thức, Property Test, Coverage và Sửa Phản ví dụ

Ngày: 2026-12-31. Bổ sung cho [thiết kế driver](2026-12-14-lcd-button-driver-design.md) và [thiết kế đo đạc & đấu phản xạ](2026-12-30-measurements-and-duel-design.md).

> **Trạng thái:** Đã gộp toàn bộ 9 điểm phản biện và 2 phát hiện từ vòng builder-check độc lập. Chờ người dùng duyệt trước khi lập kế hoạch triển khai.

## 1. Mục đích và lý do

Ban đầu, người dùng đặt 4 thử thách (tăng tốc 100x, xóa 50% mã nguồn, biến mọi lỗi thành property test, tìm & chứng minh/tìm phản ví dụ cho mọi bất biến ngầm định). Hai hướng đầu đã được loại bỏ rõ ràng:

- **Tăng tốc 100x:** `driver/emsy_lcd/lcd.c` nối `RW=GND` nên phải giữ độ trễ cố định theo datasheet HD44780 (50–100 µs/byte và 2 ms cho `CLEAR`/`HOME`), tạo trần vật lý không thể tăng tốc 100x.
- **Xóa 50% mã nguồn:** code thực thi vốn đã gọn (`driver/` 887 dòng, `user/` 1.433 dòng, `scripts/` 1.082 dòng, `test/` 2.237 dòng). Cắt một nửa mà không mất tính năng trái ngược với yêu cầu dễ hiểu khi vấn đáp và mâu thuẫn với việc mở rộng kiểm chứng.

Thiết kế này tập trung hoàn toàn vào **QA, QC, kiểm chứng hình thức (CBMC), property-based testing, độ phủ dòng + nhánh (line + branch coverage), mutation check, và phát hiện + sửa phản ví dụ của các bất biến ngầm định**.

Quyết định phạm vi đã được người dùng chốt: **Phương án 1** — sửa triệt để mọi phản ví dụ thật ở cả `driver/` lẫn `user/`/`scripts/`, giữ toàn bộ proof và property test xanh, và cập nhật đầy đủ `docs/invariants.md` (chấp nhận rằng sau khi sửa `driver/`, CI job `vm`/`pi` hoặc WSL cục bộ sẽ build lại kernel VM và hai kernel Pi).

## 2. Mục tiêu / Không làm / Coi là thất bại

### Mục tiêu
1. **Chứng minh hình thức (CBMC) phủ 10/10 module C thuần** (`emsy_lcd_text.c`, `emsy_debounce.c`, `emsy_ring.c`, `sysstat.c`, `bars.c`, `duel.c`, `screen.c`, `latency.c`, `menu.c`, `clockfmt.c`) **cùng** một harness mô hình hóa xen kẽ luồng đồng thời (concurrency) cho `driver/emsy_lcd/buttons.c` (`buttons_conc_harness.c`), **link trực tiếp** vào `emsy_debounce.c` và `emsy_ring.c` thật.
2. **Sửa toàn bộ phản ví dụ thực tế `C1–C12`** (mục 5.1, gồm cả lỗi Use-After-Destroy ở `core.c`/`lcd.c`, khóa riêng từng nút + mở cửa sổ chống dội khi timeout ở `buttons.c`/`emsy_debounce.c`, và lỗi spin/underflow ở `lcd_lat.c`/`lcd_menu.c`).
3. **Property test phủ 10/10 module C thuần** (thêm `test/prop/prop_clockfmt.c`) cùng property test thuần stdlib trong bộ nhớ cho `scripts/plot_measurements.py` (`test/ci/test_plot_prop.py` với ngân sách riêng `PY_PROP_ITERS`, không bị CI `PROP_ITERS=100000` làm tràn ngân sách 60 s), và siết chặt generator biên/đối nghịch ở các `prop_*.c` hiện có.
4. **Phân tách rõ hồi quy xác định và seed PRNG:** lỗi cấu trúc/lịch sử/biên xác định được hồi quy bằng unit/CI/CBMC test; `test/prop/regressions.txt` hỗ trợ cú pháp `<test> <seed> [iters]` (và comment `#`, mặc định `iters=1000`), chỉ lưu các seed thực sự tái hiện lỗi trên bản generator cuối cùng.
5. **Ép 100% line VÀ 100% branch coverage** (`--fail-under-line 100 --fail-under-branch 100`) trong `make cover` trên cả 10 module C thuần (không dùng exclusion pragmas, không thêm nhánh chết phòng thủ nội bộ); đưa `scripts/sd/test-install-sdcard.sh` và `test/ci/test_plot_prop.py` vào `make check`; kiểm thử logic biên `C10` bằng helper thuần Python không cần `matplotlib`.
6. **Thêm cổng kiểm định mutation tự động** (`scripts/ci/mutation-check.sh` và target `make mutate`) chạy trong bản sao tạm, **chạy đúng test/proof mục tiêu cho từng mutant** trong phạm vi Hướng A (10 module C thuần + `scripts/plot_measurements.py` + mô hình `buttons_conc_harness.c`).
7. **Cập nhật `docs/invariants.md`** thành sổ đăng ký đầy đủ các bất biến tường minh, bất biến ngầm định, giả định, ranh giới mô hình đồng thời, CBMC proof, property test và phản ví dụ `C1–C12`.

### Không làm
- Không đổi timing HD44780 hay sơ đồ đấu dây; không phá vỡ ABI/ioctl trong `driver/emsy_lcd/emsy_lcd.h`.
- Không tái cấu trúc sâu `buttons.c`/`lcd.c` sang lớp shim/giả lập kernel API để chạy trên host (Hướng B đã bị loại).
- Không build kernel QEMU VM hay cross-compile kernel Pi trong VM remote này (không có `$HOME/emsy/linux`, `aarch64-linux-gnu-gcc`, `checkpatch.pl`, hay QEMU cục bộ).
- Không thêm thư viện Python bên thứ ba (như `hypothesis`) vào `make fast`, và không bắt buộc cài `matplotlib` trong CI.

### Coi là thất bại dù "chạy được"
- Proof CBMC rỗng/tầm thường (siết `__CPROVER_assume` quá mức để giấu lỗi thật) hoặc nới lỏng các cờ kiểm tra (`--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --conversion-check --unwinding-assertions` phải luôn bật).
- Bỏ qua nhánh chết/chưa phủ bằng chú thích loại trừ coverage, hoặc tự tạo nhánh phòng thủ không thể đạt tới trong hàm `static`.
- Dùng PRNG seed làm "QA theater" (ghi seed không kiểm chứng hoặc không tái hiện được lỗi khi chạy lại trên bản generator hiện tại).
- Làm gãy `checkpatch.pl --strict`, `cppcheck`, `shellcheck -x`, `scripts/ci/check-fix-has-test.sh`, `test/vm/vm_tests.sh`, hoặc `scripts/verify-pi-build.sh`.
- Làm `make fast` vượt ngân sách 60 giây trong `docs/perf.md` (cả cục bộ lẫn trên CI với `PROP_ITERS=100000`).

## 3. Ràng buộc

- **Ổn định UAPI:** giữ nguyên struct và mã ioctl trong `driver/emsy_lcd/emsy_lcd.h`.
- **Chuẩn kernel & đồng bộ:** tuân thủ `checkpatch.pl --strict --no-tree --ignore FILE_PATH_CHANGES`; thứ tự khóa nghiêm ngặt `b->lock` -> `p->ring_lock` (mutex riêng từng nút, không bao giờ đảo chiều); không ngủ dưới `ring_lock` hay trong `emsy_btn_hardirq`; sạch KASAN và kmemleak.
- **Rủi ro biên dịch kernel không có tại chỗ:** VM remote hiện tại không có `$HOME/emsy/linux`, `aarch64-linux-gnu-gcc`, `checkpatch.pl` hay QEMU, nên các thay đổi ở `core.c`, `lcd.c`, `buttons.c`, `emsy_lcd_priv.h` **không thể kbuild-compile cục bộ**. Bắt buộc phải đẩy lên GitHub Actions CI (`fast`, `vm`, và chạy `pi` thủ công/tag) hoặc kiểm tra trong WSL trước khi nạp lên Raspberry Pi 4.
- **Phân tích tĩnh:** `cppcheck --enable=warning,style,performance,portability --error-exitcode=1` sạch trên `driver/emsy_lcd/emsy_*.c`, `user/*.c`, `test/unit/*.c`, `test/prop/*.c`; `shellcheck -x` sạch trên mọi `*.sh` và `.githooks/*`.
- **Luật bug -> test:** mọi commit có tiêu đề bắt đầu bằng `fix` phải sửa cả `test/*` và `docs/invariants.md` (cưỡng chế bởi `scripts/ci/check-fix-has-test.sh`).
- **CI:** job `fast` chạy trên `ubuntu-24.04` với biến môi trường toàn cục `PROP_ITERS=100000` (`gcc`, `cppcheck`, `shellcheck`, `cbmc`, `gcovr`, không có `matplotlib`).
- **Môi trường hiện tại:** khi triển khai sẽ cài `cbmc`, `gcovr`, `shellcheck` bằng `sudo apt-get` (khớp `scripts/setup-wsl.sh`).

## 4. Các hướng đã cân nhắc

| Hướng | Nội dung | Đánh đổi | Kết luận |
|---|---|---|---|
| **A. Kiểm chứng hai tầng trong `make fast`** | CBMC phủ 10/10 module C thuần + harness mô hình concurrency cho `buttons.c` (link trực tiếp `emsy_debounce.c`/`emsy_ring.c`) + sửa `C1–C12` + property tests + 100% line & branch coverage + `make mutate`. | Giữ driver gọn gàng, dễ vấn đáp; `make fast` dự kiến ~15–25 s (dư dưới 60 s). Mô hình concurrency tách một lớp mỏng khỏi keo kernel của `buttons.c`; sửa kernel code cần CI `vm`/`pi` xác nhận. | **ĐÃ CHỌN** |
| **B. Chiết xuất sâu driver ra C thuần** | Tái cấu trúc `buttons.c`/`lcd.c` kèm kernel-API shim trên host để biên dịch/chứng minh trực tiếp 1:1. | Xóa khoảng cách mô hình nhưng phình kiến trúc `driver/emsy_lcd/`, khó giải thích khi vấn đáp và sửa lớn code kernel khi không có QEMU tại chỗ. | Loại |
| **C. Gọn tối giản** | Sửa phản ví dụ và phủ 10 module C thuần, bỏ qua mô hình concurrency CBMC và `make mutate`. | Nhanh hơn, nhưng lỗi race ở `buttons.c` thiếu chứng minh hình thức và không tự động xác nhận độ nhạy của bộ test. | Loại |

## 5. Thiết kế chi tiết

### 5.1 Danh mục phản ví dụ đã tìm thấy và hướng sửa (`C1–C12`)

Hiện trạng đo nền (`gcov -b`) cho thấy 10 module C thuần đạt 100% line, nhưng **chưa đạt 100% branch** tại: `user/sysstat.c` (85,29% / 34 nhánh), `driver/emsy_lcd/emsy_debounce.c` (87,50% / 8 nhánh), `user/screen.c` (95,00% / 20 nhánh), `user/duel.c` (96,39% / 83 nhánh).

#### C1 & C2 — Race condition, nghẽn chéo 4 nút, dội biên timeout và sự kiện cũ (`buttons.c`, `emsy_lcd_priv.h`, `emsy_debounce.{h,c}`)
- **Phản ví dụ:**
  1. `emsy_btn_thread` nhả `btn_lock` trước khi gọi `emsy_btn_emit`, nên `emsy_btn_settle` có thể xen vào và đẩy `release` trước `press` vào ring (vi phạm I4 và I13).
  2. `emsy_btn_settle` gọi `gpiod_get_value_cansleep` ngoài khóa, có thể đọc mức GPIO cũ rồi đóng nhầm cửa sổ chống dội mới mở.
  3. Dùng chung một `p->btn_lock` cho cả 4 nút: giữ mutex suốt `gpiod_get_value_cansleep()` khiến nút A ngủ khi đọc GPIO sẽ chặn luôn nút B.
  4. Luồng IRQ cũ giữ `ts < window_end_ns` chạy trễ sau khi `settle` đóng cửa sổ có thể phát sự kiện với dấu thời gian lùi ngược.
  5. Khi `debounce_timeout` phát sự kiện (ví dụ nhả sau tap ngắn) mà chỉ đặt `window_open = false` không mở cửa sổ chống dội mới, cạnh dội cơ học 1 µs ngay sau timeout sẽ phát thành nhấn giả (vi phạm tinh thần `I12`).
- **Hướng sửa:**
  - `emsy_lcd_priv.h`: thay `p->btn_lock` dùng chung bằng `struct mutex lock;` riêng trong từng `struct emsy_btn`. Thứ tự khóa nghiêm ngặt: `b->lock` -> `p->ring_lock` (bên trong `ring_lock` không ngủ).
  - `emsy_debounce.{h,c}`: đổi chữ ký thành `bool debounce_timeout(struct debounce *d, u64 now_ns, bool level);`.
    - Trong `debounce_edge(d, now_ns, level)`: bỏ qua cạnh nếu `now_ns < d->window_end_ns` (bất kể `window_open` mở hay đóng), tránh cạnh trễ làm lùi thời gian.
    - Trong `debounce_timeout(d, now_ns, level)`:
      - Nếu `!d->window_open || now_ns < d->window_end_ns`: trả `false`, không đổi trạng thái.
      - Nếu `level == d->reported`: đặt `d->window_open = false; d->window_end_ns = now_ns;` và trả `false`.
      - Nếu `level != d->reported`: đặt `d->reported = level; d->window_open = true; d->window_end_ns = now_ns + EMSY_DEBOUNCE_NS;` và trả `true` — **mở cửa sổ chống dội mới 20 ms ngay cả khi timeout phát sự kiện**, nhờ đó `I12` (`>= 20 ms` giữa mọi cặp sự kiện liên tiếp trên cùng một nút: `edge->edge`, `edge->timeout`, `timeout->edge`, `timeout->timeout`) đúng đồng nhất dưới giả định `A1 (now_ns < 2^63)`.
  - `driver/emsy_lcd/buttons.c`: giữ `mutex_lock(&b->lock)` bao trùm toàn bộ thao tác `gpiod_get_value_cansleep` + quyết định debounce + `emsy_btn_emit` + `mod_delayed_work`.
    - Trong `emsy_btn_settle`, lấy `now = ktime_get_ns()` **trước** khi gọi `gpiod_get_value_cansleep()` bên trong `b->lock`, để một lần nhấn mới xảy ra lúc đang ngủ đọc GPIO luôn có `ts >= now` và không bị nuốt mất.
    - Nếu `debounce_timeout` trả `true` (đã mở cửa sổ mới) **hoặc** `b->db.window_open && now < b->db.window_end_ns` (work chạy sớm), lên lịch lại bằng `mod_delayed_work(system_wq, &b->settle, nsecs_to_jiffies(b->db.window_end_ns - now) + 1)`.
  - `docs/invariants.md`: làm rõ `I13` đảm bảo dấu thời gian không giảm **trên từng nút riêng lẻ**; giữa hai nút khác nhau có hai IRQ thread độc lập nên có thể xen kẽ khi vào hàng đợi (khớp giả định trong `user/duel.h`).

#### C3 — Rò rỉ/UAF khi `emsy_btn_setup` lỗi giữa chừng và teardown mất cân đối (`driver/emsy_lcd/buttons.c`)
- **Phản ví dụ:** Trong `emsy_btn_setup`, nếu nút `i` lỗi (hoặc `misc_register` thất bại), các IRQ và `delayed_work` của nút `0..i-1` và `mutex` chưa được giải phóng. Ở `emsy_btn_teardown`, `disable_irq` không đồng nhất với hủy IRQ tường minh (`devm_free_irq`).
- **Hướng sửa:** Thêm nhãn unwind `err_irq:` trong `emsy_btn_setup` và chuẩn hóa `emsy_btn_teardown` dùng chung helper hủy: với từng nút đã đăng ký thành công, gọi `devm_free_irq(p->dev, p->btn[j].irq, &p->btn[j])`, `cancel_delayed_work_sync(&p->btn[j].settle)`, rồi `mutex_destroy(&p->btn[j].lock)` (theo đúng thứ tự ngược lúc khởi tạo).

#### C4 — Bất biến ngầm định của `emsy_btn_read` và `lcd.c` (ghi nhận hợp đồng)
- `emsy_btn_read` (`driver/emsy_lcd/buttons.c`): khi `copy_to_user` lỗi (`-EFAULT`), lô sự kiện đã pop khỏi ring bị bỏ (nhất quán với `evdev` của Linux).
- `driver/emsy_lcd/lcd.c`: `emsy_lcd_write` giữ `lcd_lock` theo từng chunk `<= 64` byte (`LCD_WRITE_CHUNK`), nên thao tác ghi cả màn hình 32 ô là nguyên tử trước người ghi khác; `LCD_IOC_SET_CUSTOM_CHAR` trả địa chỉ DDRAM về `min(cur.col, 15)` trong khi `cur.col == 16` vẫn chặn ghi ký tự tràn dòng. Ghi tường minh vào `docs/invariants.md`.

#### C5 — Tràn số, mất đối xứng, underflow, thiếu kiểm tra biên và nhánh switch ở `user/duel.{h,c}`
- **Phản ví dụ:**
  1. Hai người phạm luật cùng một nanosecond: `find_foul` dùng `<` nghiêm ngặt nên luôn xử A thua, phá tính đối xứng A/B.
  2. `render_loser` tính `press_ns[loser] - press_ns[winner]` và ép sang `unsigned int` *trước* khi kiểm tra `!d->pressed[loser]` hoặc `gap > DUEL_SECOND_NS`, gây unsigned underflow & narrowing truncation.
  3. Các phép cộng `now_ns + rand_ms * NS_PER_MS`, `press_ns + DUEL_FOUL_GRACE_NS`, `shown_ns + DUEL_NOBODY_NS`, `press_ns + DUEL_SECOND_NS` tràn `uint64_t` gần `UINT64_MAX`.
  4. `duel_press` không kiểm tra `who ∈ {0, 1}`.
  5. `switch (d->st)` trong `duel_render` liệt kê đủ 5 giá trị `enum` nhưng không có `default:`, khiến GCC sinh nhánh mặc định ẩn (0% taken) chặn 100% branch coverage.
- **Hướng sửa:**
  - Thêm `DR_BOTH_FOUL` vào `enum duel_result` (`user/duel.h`); khi cả hai cùng phạm luật (`< shown_ns`) ở cùng `press_ns`, kết thúc với `DR_BOTH_FOUL` và hiển thị `"Ca hai som qua!"` / `"OK: choi lai"` (<= 16 ô).
  - Chuyển mọi kiểm tra quá hạn sang so sánh hiệu không tràn (`now_ns >= t && now_ns - t >= DELTA`). Lưu mốc bắt đầu chờ `start_now_ns` + `wait_ns` (hoặc điều kiện tương đương không cộng tràn) thay vì `go_at_ns = now_ns + rand_ms * NS_PER_MS`.
  - Chặn `if (who != 0 && who != 1) return;` ngay đầu `duel_press` (kèm unit test phủ cả hai nhánh).
  - Trong `render_loser`: kiểm tra `!d->pressed[loser]` trước khi trừ `press_ns[loser] - press_ns[winner]`, kiểm tra `gap > DUEL_SECOND_NS` trước khi chia/ép sang `unsigned int`.
  - **Không** thêm nhánh chết phòng thủ vào hàm `static reaction_ms()` (để tránh tự phá 100% branch coverage); thay vào đó **chứng minh hình thức** trong `duel_harness.c` rằng tiền điều kiện `d->pressed[d->winner] && d->press_ns[d->winner] >= d->shown_ns` luôn đúng khi `d->st == D_DONE && (d->res == DR_WIN || d->res == DR_TIE)`.
  - Đổi một case cuối (như `D_DONE`) của `switch (d->st)` trong `duel_render` thành `default:` (giống `switch (d->res)` cùng file) để loại bỏ nhánh mặc định ẩn không thể chạm tới.

#### C6 — Tràn bộ cộng dồn trong `user/latency.{h,c}`
- **Phản ví dụ:** `sum_ns` tràn `uint64_t` và `n` tràn `unsigned int` làm phá bất biến `avg <= max` (trước đây `prop_latency.c` dịch phải `>> 10` nên che giấu lỗi).
- **Hướng sửa:** Ưu tiên dùng **`unsigned __int128 sum_ns`** (ngắn gọn, dễ giải thích khi vấn đáp; với `n <= UINT_MAX` và mẫu `uint64_t`, tổng luôn `< 2^96 << 2^128` nên tuyệt đối không tràn), bão hòa khi `n == UINT_MAX` (giữ nguyên thống kê, kèm unit test phủ cả hai nhánh), và cung cấp `uint64_t lat_avg_ns(const struct lat *l)`. Chỉ chuyển sang phương án dự phòng `(avg_ns, rem_ns)` nếu `cppcheck` hoặc CBMC 5.95 trên môi trường này từ chối/quá chậm với `__int128` (lựa chọn do builder xác minh khi chạy thật). Cập nhật `test_latency.c` và `prop_latency.c` (`lcd_menu.c` không chạm trực tiếp trường nội bộ).

#### C7 — UB dịch bit âm và tràn số trong `user/bars.c`
- **Phản ví dụ:** `bar_glyph(level > 5, rows)` khiến `5 - level` wrap `UINT_MAX`, gây UB khi dịch trái `0x1F << ...`; `bar_render` tràn `unsigned int` nếu `cells > UINT_MAX / 500`.
- **Hướng sửa:** Kẹp `if (level > 5) level = 5;` trong `bar_glyph` (kèm unit test phủ cả `level > 5`); nâng phép tính `units` trong `bar_render` sang `uint64_t`.

#### C8 — Nhánh chết, tràn cộng và khớp nhầm hậu tố trong `user/sysstat.c`
- **Phản ví dụ:**
  1. Dòng 19 `return q > 100 ? 100 : (int)q;` có nhánh `q > 100` là **nhánh chết** (khi `part < whole` và `part > ULLONG_MAX / 100`, về toán học `part / (whole / 100) <= 100` luôn đúng).
  2. `parse_proc_stat` cộng dồn 8 giá trị `v[0..7]` không kiểm tra tràn `unsigned long long`.
  3. `meminfo_field` dùng `strstr(text, name)` nên dễ khớp nhầm trường trùng hậu tố (ví dụ `"XMemTotal:"`).
- **Hướng sửa:** Xóa nhánh chết `q > 100` (chứng minh cận `q <= 100` trực tiếp trong CBMC); kiểm tra tràn cộng khi tính `total` trong `parse_proc_stat` (trả `-1` nếu tràn); quét `meminfo_field` theo đầu dòng (giống `parse_proc_stat` tìm `"cpu "`).

#### C9 — Trường âm và signed overflow trong `user/clockfmt.c`
- **Phản ví dụ:** Trường âm trong `struct tm` hoặc `tm_year > INT_MAX - 1900` gây định dạng dấu trừ vượt bề rộng 16 ô hoặc UB signed overflow.
- **Hướng sửa (quy tắc chuẩn hóa chính xác):**
  - `tm_hour`, `tm_min`, `tm_sec`, `tm_mday`: nếu `< 0` thì kẹp về `0`, ngược lại giữ nguyên `% 100`.
  - `tm_mon`: nếu `< 0` thì kẹp về `0`, sau đó tính `((unsigned int)mon + 1U) % 100U` (không tràn dấu ở `INT_MAX`).
  - Năm: tính `long long year = (long long)t->tm_year + 1900LL;`, nếu `< 0` thì kẹp về `0`, sau đó `% 10000`.

#### C10 — Histogram crash khi mọi mẫu bằng 0 trong `scripts/plot_measurements.py`
- **Phản ví dụ:** Khi `top == 0`, `bins = [0.0] * 41` làm `matplotlib` ném `ValueError: bins must increase monotonically`; `ax.set_xlim(0, 0)` cảnh báo trục suy biến; `percentile([], p)` ném `IndexError`.
- **Hướng sửa:** Tách **helper thuần Python** `hist_bins(top, count=40)` và `axis_max(val, scale)` dùng sàn dương khi cực đại bằng 0 (`top or 1.0`, `val or 1.0`) để `plot_test.py` và `test_plot_prop.py` **luôn** kiểm tra nhánh `top == 0`/`mean == 0`/`boot == 0` ngay cả trên CI không cài `matplotlib` (và giữ thêm test xuất PNG thật nếu có `matplotlib`). Trong `percentile`, ném `ValueError` tường minh khi danh sách rỗng. Đồng thời tách `parse_csv_lines(lines, columns=None)` (được gọi bởi `read_csv(path, columns=None)`) để property test CSV chạy trong bộ nhớ.

#### C11 — Debugfs Use-After-Destroy mutex trong `driver/emsy_lcd/core.c` và `driver/emsy_lcd/lcd.c`
- **Phản ví dụ:** Cả `emsy_lcd_remove` và nhánh lỗi `err_lcd` trong `core.c` đều gọi `emsy_lcd_teardown(p)` (`mutex_destroy(&p->lcd_lock)`) **trước** `debugfs_remove_recursive(p->dbg_dir)`. Nếu có tiến trình đang đọc/ghi `/sys/kernel/debug/emsy_lcd/xfer` trong lúc `rmmod`/`unbind`, `emsy_xfer_show`/`emsy_xfer_clear` sẽ khóa một mutex đã bị hủy. Ngoài ra, trong `emsy_lcd_setup` (`lcd.c`), nếu `misc_register` lỗi sau `debugfs_create_file`, `lcd_lock` chưa được destroy.
- **Hướng sửa:** Trong `emsy_lcd_setup` (`lcd.c`), gọi `misc_register(&p->lcd_misc)` **trước** `debugfs_create_file("xfer", ...)`, và gọi `mutex_destroy(&p->lcd_lock)` nếu `misc_register` thất bại. Trong `core.c` (cả `emsy_lcd_remove` lẫn `err_lcd:`), gọi `debugfs_remove_recursive(p->dbg_dir)` **trước** `emsy_lcd_teardown(p)`.

#### C12 — Spin vô hạn khi unbind và underflow ở `user/lcd_lat.c`, `user/lcd_menu.c`
- **Phản ví dụ:**
  1. `user/lcd_lat.c`: vòng lặp chỉ kiểm `poll(&pfd, 1, quiet) == 0`; nếu driver bị `unbind` giữa chừng khiến `poll` trả `POLLERR`/`POLLHUP`/`POLLNVAL` và `read` lỗi (không phải `EAGAIN`/`EINTR`), chương trình sẽ quay vô hạn 100% CPU.
  2. `user/lcd_menu.c`: `measure_press()` tính `mono_ns() - event_ns` không chặn underflow; vòng lặp `poll` cũng không thoát sạch khi `/dev/buttons` gặp lỗi `POLLERR`/`POLLHUP`/`POLLNVAL` để systemd khởi động lại.
- **Hướng sửa:** Trong `lcd_lat.c`, kiểm tra `revents & (POLLERR | POLLHUP | POLLNVAL)` hoặc lỗi `read()` khác `EAGAIN`/`EINTR` để thoát sạch với mã lỗi khác 0. Trong `lcd_menu.c`, chặn underflow `now >= event_ns ? now - event_ns : 0` trước khi gọi `lat_add`, và thoát sạch `return 1` khi `poll()` trả `POLLERR`/`POLLHUP`/`POLLNVAL` để systemd restart.

### 5.2 Ma trận chứng minh hình thức CBMC (`test/proofs/`)

Giữ nguyên toàn bộ cờ kiểm tra nghiêm ngặt trong `test/proofs/run-proofs.sh`:
`--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --conversion-check --unwinding-assertions` (chỉ được tinh chỉnh mức `--unwind` riêng nếu cần, không bao giờ bỏ `--unwinding-assertions`).

**Chiến lược giữ `make fast <= 60 s`:** các proof có phép chia 64-bit hoặc máy trạng thái lặp (`latency_harness.c`, `menu_harness.c`, `debounce_harness.c`, `ring_harness.c`, `lcd_text_harness.c`) viết theo dạng **quy nạp 1 bước** từ trạng thái bất kỳ thỏa bất biến; trong `user/screen.c`, pad 16 byte một lần cho mỗi hàng trước vòng diff để bỏ `strnlen()` khỏi vòng lặp lồng nhau và thu nhỏ công thức SAT.

| Harness | Module / đối tượng | Bất biến được chứng minh |
|---|---|---|
| `lcd_text_harness.c` *(hiện có)* | `driver/emsy_lcd/emsy_lcd_text.c` | `i1_text_step` (quy nạp con trỏ, `CHAR`, `GOTO`, `CLEAR`), `i2_ddram_addr`. |
| `debounce_harness.c` *(cập nhật)* | `driver/emsy_lcd/emsy_debounce.c` | `i3_timeout_settles` (cửa sổ đến hạn: `level == reported` thì đóng cửa sổ, `level != reported` thì emit & mở cửa sổ mới 20 ms; đến sớm/đã đóng là no-op), `i4_emits_alternate`, từ chối cạnh cũ `now_ns < window_end_ns`, và `I12` đồng nhất (`>= 20 ms` giữa mọi cặp emit liên tiếp dưới `A1`). |
| `ring_harness.c` *(hiện có)* | `driver/emsy_lcd/emsy_ring.c` | `i5_ring_bounds` (cận `head`, `count`, empty pop là no-op). |
| `sysstat_harness.c` *(mở rộng)* | `user/sysstat.c` | `i8_cpu_percent` (0..100, không tràn/chia 0, chứng minh trực tiếp không cần nhánh `q > 100`), kiểm tra helper cộng không tràn cho `parse_proc_stat`. |
| `bars_harness.c` *(mở rộng)* | `user/bars.c` | `i10_bar_render` (mọi `percent`, `cells <= 16`, không tràn), thêm `bar_glyph` với mọi `unsigned int level` (không UB, pixel trong `0x00..0x1F`). |
| `duel_harness.c` *(mới)* | `user/duel.c` | Tính đối xứng A/B khi đảo thứ tự đọc (gồm `DR_BOTH_FOUL`), không ai bấm trước `shown_ns` thắng, tiền điều kiện của `reaction_ms` (`pressed[winner] && press_ns[winner] >= shown_ns` khi `DR_WIN`/`DR_TIE`), không tràn/underflow ở biên `UINT64_MAX`, `who` ngoài `{0, 1}` bị bỏ qua. |
| `screen_harness.c` *(mới)* | `user/screen.c` | `screen_diff` trả `0 <= n <= SCREEN_MAX_WRITES`, `row < 2`, `len > 0`, `col + len <= 16`, không nuốt > 2 ô không đổi, `screen_apply` khôi phục đúng `new_` (sau khi pre-pad từng hàng). |
| `latency_harness.c` *(mới)* | `user/latency.c` | **Quy nạp 1 bước** từ trạng thái bất kỳ thỏa bất biến (`n == 0 => avg == max == 0`, `n > 0 => sum <= n * max_ns`) trên toàn miền `uint64_t`: bảo toàn bất biến, `0 <= lat_avg_ns(l) <= l.max_ns`, bão hòa không tràn tại `n == UINT_MAX`. |
| `menu_harness.c` *(mới)* | `user/menu.c` | Quy nạp 1 bước cho mọi `sel ∈ 0..3`, mọi `scr`, mọi `button`: `sel` trong `0..3`, `BACK` từ màn con về `SCR_MENU`, trả về đúng `m->scr`. |
| `clockfmt_harness.c` *(mới)* | `user/clockfmt.c` | Với mọi `struct tm` (gồm âm, `INT_MIN`, `INT_MAX`), helper chuẩn hóa không gây signed overflow và đầu ra nằm trong `0..99` / `0..9999`. |
| `buttons_conc_harness.c` *(mới)* | Mô hình concurrency `driver/emsy_lcd/buttons.c` (**link trực tiếp `emsy_debounce.c` và `emsy_ring.c` thật**) | Mô hình hóa xen kẽ bất định của `emsy_btn_thread` và `emsy_btn_settle` (có giả lập GPIO đổi trước/sau khi lấy khóa `b->lock`, `now` lấy trước đọc GPIO trong `settle`) cùng `emsy_ring` dưới `b->lock` -> `p->ring_lock`: chứng minh sự kiện cùng nút luôn xen kẽ nhấn/nhả (`I4`), dấu thời gian không giảm (`I13`), cách nhau `>= 20 ms` (`I12`), và không đảo chiều khóa. |

**Ranh giới kiểm chứng và chống Model Drift:**
- `buttons_conc_harness.c` link trực tiếp `emsy_debounce.c` và `emsy_ring.c` (không nhân bản logic thuần). Tuy nhiên nó chứng minh *mô hình* của giao thức khóa/luồng trong `buttons.c`, **không thay thế** kiểm tra runtime kernel (`lockdep`, `KASAN`, `kmemleak`, `C3` unwind, `C11` debugfs teardown) trên CI `vm` + rà soát code. Phải ghi rõ điều này trong `docs/invariants.md`.
- Với các hàm gọi `snprintf`/`sscanf` (`duel_render`, `lat_render`, `res_render`, `clock_render`, `parse_proc_stat`, `parse_meminfo`), nếu mô hình libc của CBMC quá nặng làm chậm SAT solver, chứng minh phần logic số học/trạng thái/tràn bằng CBMC trên helper thuần tương ứng và phủ đầu ra chuỗi đầy đủ bằng property test (ASan/UBSan).

### 5.3 Property tests, Regressions, Coverage và Mutation check

1. **Property tests mới và nâng cấp:**
   - Thêm `test/prop/prop_clockfmt.c`: sinh ngẫu nhiên `struct tm` (ưu tiên giá trị âm, `INT_MIN`, `INT_MAX`, `INT_MAX - 1900`), kiểm tra không crash/UBSan, hai dòng kết thúc `\0` trong 17 byte, không chứa `-`.
   - Thêm `test/ci/test_plot_prop.py` (thuần stdlib Python, in `seed=`, đọc `PROP_SEED`, dùng biến riêng **`PY_PROP_ITERS` mặc định `1000`** để không bị biến CI `PROP_ITERS=100000` làm chậm):
     - Kiểm tra `percentile`, `latency_stats`, `bursts`, `hist_bins`/`axis_max` (gồm cực đại = 0), và `parse_csv_lines` **trong bộ nhớ** (không tạo file tạm trong vòng lặp).
     - Chạy thêm một tập nhỏ cố định (~20 ca) kiểm tra `read_csv(path)` qua file thật. Tổng thời gian dưới 1 giây.
   - Siết generator biên cho các `prop_*.c` hiện có:
     - `prop_duel.c`: sinh cả `DR_BOTH_FOUL`, mốc thời gian sát `UINT64_MAX`, `who` ngoài `{0, 1}`, kiểm tra đối xứng A/B đầy đủ.
     - `prop_latency.c`: bỏ dịch phải `>> 10` để sinh toàn miền `uint64_t` (kể cả `UINT64_MAX`), kiểm tra `lat_avg_ns <= max_ns` và đối chiếu với tham chiếu chính xác.
     - `prop_bars.c`: phủ thêm `bar_glyph` (gồm `level > 5` dưới UBSan) và `res_render` (độ dài 16, clamp 0..100).
     - `prop_sysstat.c`: phủ `parse_proc_stat` (tràn cộng 8 cột, dòng rác) và `parse_meminfo` (trùng hậu tố `"XMemTotal:"`, `avail > total`, `total == 0`).
     - `prop_debounce.c`: xen kẽ `debounce_timeout` sớm/đúng hạn/đã đóng, cạnh cũ `now < window_end_ns`, kiểm tra `I12` (`>= 20 ms`) cho mọi cặp emit (`edge` và `timeout`).

2. **Hồi quy hóa trung thực (không "QA theater"):**
   - Lỗi xác định, lỗi cấu trúc/lịch sử và các ca biên (`C5–C10`, `6e9051d`, `splat_check`, `col > 16`, `meminfo_field` trùng hậu tố, `parse_proc_stat` tràn, `plot` `top == 0`) được hồi quy trực tiếp bằng **unit test / CI test / CBMC proof xác định**.
   - Sửa `test/prop/Makefile` hỗ trợ `test/prop/regressions.txt` với cú pháp `<test> <seed> [iters]` (bỏ qua dòng trống và comment `#`, mặc định **`iters=1000`** để không bị `PROP_ITERS=100000` nhân lên trên CI). Chỉ ghi vào `regressions.txt` những seed đã **kiểm chứng thật** là tái hiện lỗi trên bản generator cuối cùng (và ghi comment ánh xạ các lỗi không thuộc dạng PRNG seed sang unit/CI/CBMC/VM test tương ứng).

3. **Coverage gate & tích hợp `make check`:**
   - Nâng target `cover` trong `test/unit/Makefile` lên `--fail-under-line 100 --fail-under-branch 100` trên cả 10 module C thuần (zero exclusion pragmas).
   - Nối `bash scripts/sd/test-install-sdcard.sh` và `python3 test/ci/test_plot_prop.py` vào target `check` trong `Makefile`.
   - Trong `test/ci/plot_test.py`: luôn test `hist_bins(0)` / `axis_max(0)` / `percentile([])` / `parse_csv_lines` không cần `matplotlib`; giữ thêm test `draw_charts()` xuất PNG thật (tự động skip có thông báo rõ khi thiếu `matplotlib`).

4. **Kiểm định mutation tự động (`scripts/ci/mutation-check.sh` + `make mutate`):**
   - Tạo bản sao tạm (`mktemp -d`, tự dọn bằng `trap`) để không làm bẩn working tree.
   - **Phạm vi trung thực theo Hướng A:** chỉ cài mutant lên **10 module C thuần + `scripts/plot_measurements.py` + `buttons_conc_harness.c` (mutant mô hình khóa/giao thức)**; **không** cài mutant lên `C3`, `C11` hay khóa kernel thật trong `buttons.c` (do không biên dịch kernel trên host — những mục đó được bảo vệ bởi code review + `checkpatch` + CI `vm` lockdep/KASAN/kmemleak).
   - Mỗi mutant chỉ chạy **đúng cổng kiểm tra mục tiêu** (unit test / property test / CBMC proof tương ứng) thay vì chạy lại toàn bộ `make fast` để giữ tổng thời gian gọn (~10–25 s).
   - Bao phủ tối thiểu 1 mutant cho mỗi bất biến/phản ví dụ trong phạm vi: `col >= 16` -> `col > 16`, `part * 100 / whole`, bỏ mở cửa sổ 20 ms khi timeout emit, bỏ từ chối cạnh cũ `now_ns < window_end_ns`, bỏ `DR_BOTH_FOUL`, bỏ chống tràn `duel`/`latency`, bỏ kẹp `bar_glyph`, dùng lại `strstr` trong `meminfo_field`, bỏ kiểm tra tràn `parse_proc_stat`, bỏ chuẩn hóa âm/tràn `clockfmt`, trả bin `[0.0]` khi `top == 0` trong `hist_bins`, và bỏ giữ `b->lock` qua `emit` trong `buttons_conc_harness.c`.
   - Exit 1 và in rõ tên mutant sống sót nếu có. Giữ `make mutate` là target riêng ngoài `make fast` để `make fast` luôn dư dưới 60 s.

5. **Cập nhật `docs/invariants.md`:**
   - Cập nhật bảng đăng ký cho `C1–C12`, làm rõ phạm vi `I13` (per-button monotonicity) và `I12` (mọi cặp emit kể cả `timeout`), ghi nhận hợp đồng `C4` (`emsy_btn_read` `-EFAULT`, chunk atomicity `emsy_lcd_write`, `LCD_IOC_SET_CUSTOM_CHAR` cursor restore), ghi rõ giới hạn mô hình `buttons_conc_harness.c`, ánh xạ đủ 11 harness CBMC, property test, unit/CI regression và kết quả đo `make fast`/`make mutate` mới.

## 6. Để người triển khai tự quyết

- Tên hàm/ký hiệu nội bộ trong các harness CBMC mới và giá trị `--unwind` riêng cho từng proof (luôn giữ `--unwinding-assertions` và toàn bộ cờ kiểm tra tràn/con trỏ/biên).
- Chọn `unsigned __int128` làm mặc định cho `user/latency.c` và chỉ chuyển sang `(avg_ns, rem_ns)` nếu `cppcheck` hoặc CBMC 5.95 trên máy này không chấp nhận hoặc quá chậm.
- Cách định dạng log của `scripts/ci/mutation-check.sh` và tập mutant bổ sung ngoài danh sách tối thiểu ở mục 5.3.4.
- Lựa chọn cụ thể case nào trong `switch (d->st)` ở `user/duel.c` được đổi thành `default:`.
