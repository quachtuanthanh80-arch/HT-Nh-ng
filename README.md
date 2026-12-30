# EMSY – Driver Linux cho LCD 16x2 và nút nhấn (Final Project, chủ đề 2)

Môn Hệ thống nhúng (EMSY435664E), HCMUTE, HK1 2026-27.

Đây là device driver Linux do nhóm tự viết (`emsy_lcd`). Driver điều khiển LCD 16x2 (HD44780, chế độ 4-bit, nối thẳng vào GPIO) và 4 nút nhấn trên Raspberry Pi. Driver build được theo hai cách, ứng với hai mức chấm của đề:

| Mức | Cách build | Cách dùng |
|-----|-----------|-----------|
| Đáp ứng | module (`CONFIG_EMSY_LCD=m`) | `insmod` / `rmmod` |
| Tốt | biên dịch chung với kernel (`CONFIG_EMSY_LCD=y`) | `/dev/lcd` có sẵn ngay khi khởi động |

Tài liệu thiết kế: [docs/2026-12-14-lcd-button-driver-design.md](docs/2026-12-14-lcd-button-driver-design.md). Kế hoạch triển khai: [docs/2026-12-14-lcd-button-driver-plan.md](docs/2026-12-14-lcd-button-driver-plan.md).

## Driver cung cấp gì

- **`/dev/lcd`**: dùng `write()` để in chữ. Các ký tự điều khiển: `\n` xuống dòng kia, `\r` về đầu dòng, `\f` xóa màn hình. Chữ vượt quá cột 16 bị bỏ. Các lệnh `ioctl` (khai báo trong [`emsy_lcd.h`](driver/emsy_lcd/emsy_lcd.h)):
  - `LCD_IOC_CLEAR`: xóa màn hình.
  - `LCD_IOC_SET_CURSOR`: đặt vị trí con trỏ.
  - `LCD_IOC_CURSOR_MODE`: kiểu con trỏ (ẩn, gạch dưới, nhấp nháy).
  - `LCD_IOC_SET_CUSTOM_CHAR`: nạp ký tự tự định nghĩa vào CGRAM, ô 0–7.
- **`/dev/buttons`**: mỗi lần `read()` trả về một hoặc nhiều `struct emsy_btn_event` (nút nào, nhấn hay nhả, thời điểm tính bằng ns).
  - Nút dùng ngắt GPIO và được chống dội 20 ms.
  - Hàng đợi giữ 32 sự kiện mới nhất.
  - Hỗ trợ `poll()` và `O_NONBLOCK`.
  - Mỗi lúc chỉ một chương trình được mở; chương trình thứ hai nhận lỗi `EBUSY`.
- **debugfs `/sys/kernel/debug/emsy_lcd/xfer`**: ghi lại 256 lần truyền gần nhất ra LCD, giúp gỡ lỗi khi màn hình hiển thị sai.

Thử nhanh trên Pi:

```sh
echo "Xin chao" > /dev/lcd
printf '\fDong 1\nDong 2' > /dev/lcd
```

## Chương trình đi kèm (`user/`)

| Chương trình | Công dụng |
|--------------|-----------|
| `lcd_test` | Kiểm tra mọi ioctl và mã lỗi, sau đó yêu cầu bấm lần lượt UP, DOWN, OK, BACK. In PASS/FAIL cho từng mục. Dùng `--no-buttons` để bỏ phần bấm nút. |
| `lcd_menu` | Ứng dụng demo, gồm menu 4 mục: **Đồng hồ**, **Tài nguyên** (thanh % CPU/RAM vẽ bằng ký tự tự định nghĩa), **Đấu phản xạ** (hai người, A bấm UP và B bấm DOWN; ai thắng do thời điểm ghi trong ngắt quyết định), **Độ trễ** (thời gian từ lúc nhấn đến khi LCD nhận đủ chữ). |
| `btn_dump` | In các sự kiện nút ra màn hình (`-n N`, `-t MS`, `--drain`). |
| `lcd_lat` | Đo độ trễ từ nút nhấn đến LCD, in CSV (`-n N`, `-q MS`). |
| `gpio_edges` | Ghi mọi lần đổi mức của các chân nút khi driver đã được gỡ, in CSV; dùng để đo độ dội (`-c CHIP`, `-l CHÂN,...`, `-q MS`). |
| `sim_bounce` | Chỉ dùng khi test trên máy ảo: giả lập nút nhấn và hiện tượng dội phím. |

## Đo đạc trên mạch thật

`scripts/sd/measure.sh` chạy trên Pi và đo độ trễ (CPU rảnh, CPU đầy tải), độ dội của nút và thời điểm driver sẵn sàng khi khởi động. `scripts/plot_measurements.py` chạy trên laptop, đổi các file CSV thành bảng và biểu đồ cho báo cáo. Cách làm: [phần 6 của hướng dẫn](docs/lab-runbook.md#6-đo-đạc-cho-báo-cáo). Số liệu: [docs/measurements/](docs/measurements/README.md).

## Đấu dây (Raspberry Pi 3/4, số chân BCM)

| Tín hiệu | GPIO | Chân header | | Nút (nối xuống GND) | GPIO | Chân header |
|---|---|---|---|---|---|---|
| LCD RS | 5 | 29 | | UP | 17 | 11 |
| LCD E | 6 | 31 | | DOWN | 27 | 13 |
| LCD D4 | 13 | 33 | | OK | 22 | 15 |
| LCD D5 | 19 | 35 | | BACK | 23 | 16 |
| LCD D6 | 26 | 37 | | | | |
| LCD D7 | 21 | 40 | | | | |

Ghi chú đấu dây:
- **RW nối GND**: driver chỉ ghi ra LCD, nên LCD không bao giờ xuất tín hiệu ngược về chân Pi.
- **Nguồn**: LCD của nhóm là bản 3.3V, nên VDD lấy 3.3V (chân 1 của Pi), **không cắm 5V**. Chân V0 nối biến trở 10k để chỉnh độ tương phản.
- **Nút nhấn**: dùng pull-up có sẵn trong Pi, không cần điện trở ngoài.
- **Sơ đồ đầy đủ**, gồm đèn nền và trường hợp LCD 5V: [docs/wiring.md](docs/wiring.md).

Cấu hình chân nằm trong [dts/emsy-lcd-overlay.dts](dts/emsy-lcd-overlay.dts); code driver không ghi cứng số chân nào.

## Cấu trúc thư mục

```
driver/emsy_lcd/   mã nguồn driver (core.c, lcd.c, buttons.c) và phần logic thuần (text, debounce, ring)
dts/               device tree overlay cho Pi
user/              lcd_test, lcd_menu, btn_dump, lcd_lat, gpio_edges, sim_bounce và các module logic
test/unit/         unit test chạy trên máy tính
test/prop/         test thuộc tính (dữ liệu ngẫu nhiên có seed)
test/proofs/       chứng minh bằng CBMC
test/vm/           bộ test chạy trong máy ảo QEMU
scripts/           cài đặt, build kernel, máy ảo, thẻ nhớ, đo đạc, CI
docs/              thiết kế, kế hoạch, sổ bất biến, số đo, CI
```

## Cài môi trường (Windows + WSL Ubuntu)

```sh
bash scripts/setup-wsl.sh
```

Script này cài trình biên dịch chéo aarch64, QEMU, CBMC, sparse, cppcheck và shellcheck (cần mật khẩu sudo). Sau đó nó clone kernel Raspberry Pi (`rpi-6.12.y`) vào `~/emsy/linux` và build busybox arm64 dùng cho máy ảo.

Bật git hook để mọi commit đều phải qua các bước kiểm tra:

```sh
git config core.hooksPath .githooks
```

## Build và kiểm tra

Chạy trong WSL, tại thư mục gốc của repo:

| Lệnh | Việc làm |
|------|---------|
| `make fast` | Gồm lint (checkpatch, cppcheck, shellcheck), unit test, test thuộc tính, chứng minh CBMC và coverage 100%. Mất khoảng 10 giây. |
| `bash scripts/build-kernel.sh vm` | Build kernel cho máy ảo (bật lockdep, KASAN, kmemleak). Chỉ cần chạy một lần. |
| `make vm-test` | Build lại driver và chạy toàn bộ test trong QEMU. Mất khoảng 55 giây. |
| `make ci` | Chạy `make fast` rồi `make vm-test`. |
| `make pi` | Build hai kernel cho Pi (bản module và bản tích hợp). Mất khá lâu ở lần đầu. |
| `bash scripts/verify-pi-build.sh` | Kiểm tra kết quả của `make pi`. |
| `bash scripts/export-patch.sh` | Xuất patch tích hợp driver vào cây kernel, lưu ở `patches/` (dùng cho báo cáo). |

## Chạy trên Pi

1. Dùng Raspberry Pi Imager ghi **Raspberry Pi OS Lite (64-bit)** ra thẻ nhớ, bật SSH, đặt user `pi`.
2. Từ WSL, chép mọi thứ cần thiết vào phân vùng boot (FAT) của thẻ. Ví dụ thẻ hiện là ổ E:
   ```sh
   make pi && make -C user
   bash scripts/sd/install-sdcard.sh /mnt/e
   ```
3. Cắm thẻ vào Pi và khởi động lần đầu (lúc này vẫn chạy kernel gốc). Cài một lần duy nhất:
   ```sh
   sudo bash /boot/firmware/emsy/install.sh
   ```
   Pi sẽ khởi động lại vào kernel có driver tích hợp, và `lcd_menu` tự chạy.
4. Đổi kernel để demo từng mức:
   ```sh
   sudo bash /boot/firmware/emsy/switch-kernel.sh mod       # mức Đáp ứng
   sudo insmod /opt/emsy/emsy_lcd.ko
   sudo bash /boot/firmware/emsy/switch-kernel.sh builtin   # mức Tốt
   ```
   Trước khi chạy `lcd_test` hay `rmmod`, dừng menu bằng `sudo systemctl stop lcd-menu`.

## Kiểm chứng

- **Chứng minh bằng CBMC**: đúng với mọi đầu vào.
  - Con trỏ LCD không bao giờ ghi ra ngoài 16 cột.
  - Chống dội luôn xen kẽ nhấn/nhả.
  - Bộ đệm vòng không tràn.
  - % CPU luôn trong khoảng 0–100 và không bị tràn số.
  - Thanh hiển thị không ghi ra ngoài bộ đệm.
- **Test thuộc tính**: dữ liệu ngẫu nhiên có in seed, để chạy lại đúng trường hợp lỗi bằng `PROP_SEED=<seed> make prop`.
- **Máy ảo QEMU** với GPIO giả lập (`gpio-sim`): driver chạy dưới lockdep, KASAN và kmemleak. Bất kỳ cảnh báo nào của kernel cũng làm lượt test thất bại.
- **Kiểm tra bằng lỗi cài sẵn (mutation)**: mỗi kiểm tra đều đã được thử bằng một lỗi cố ý cài vào code, và đã bắt được lỗi đó.

Chi tiết từng bất biến nằm trong [docs/invariants.md](docs/invariants.md), số đo tốc độ trong [docs/perf.md](docs/perf.md), cấu hình CI trong [docs/ci.md](docs/ci.md).

Luật của repo: commit nào có tiêu đề bắt đầu bằng `fix` phải kèm thay đổi trong `test/` và một dòng mới trong `docs/invariants.md`.

## Tình trạng

- Driver, chương trình và bộ cài thẻ nhớ đã đạt toàn bộ test trên máy tính và trên máy ảo.
- **Chưa chạy trên phần cứng thật**: sẽ thử trên Pi 4 của nhóm trước tuần 8.
- Hai kernel cho Pi 3/4 (module và tích hợp, 6.12.123) đã build và đạt toàn bộ `verify-pi-build.sh`.
- Sơ đồ đấu dây: [docs/wiring.md](docs/wiring.md). Hướng dẫn chuẩn bị thẻ nhớ và chạy ở lab: [docs/lab-runbook.md](docs/lab-runbook.md).
