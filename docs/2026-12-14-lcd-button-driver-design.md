# Thiết kế: Device driver Linux cho LCD 16x2 + nút nhấn (Final Project – Chủ đề 2)

Môn: Hệ thống nhúng (EMSY435664E) – HCMUTE, HK1 2026-27
Ngày: 2026-12-14

## 1. Mục đích và lý do

Đề cuối kỳ chủ đề 2 yêu cầu viết device driver Linux cho LCD hoặc LED 7 đoạn, kết hợp nút nhấn,
rồi viết chương trình test và ứng dụng demo. Chấm hai mức:

- **Đáp ứng:** driver là loadable module, cài vào hệ thống (`insmod`/`modprobe`).
- **Tốt:** driver biên dịch chung với kernel (built-in).

Nhóm muốn đạt mức **Tốt**, có demo chắc chắn chạy trong buổi báo cáo tuần 9, và có code mà
mọi thành viên giải thích được khi vấn đáp. Đánh giá còn dựa trên quyển báo cáo 25–30 trang và
mức đóng góp từng thành viên.

## 2. Ràng buộc

- **Không có kit riêng.** Chỉ mượn Raspberry Pi tại phòng C404B, **thứ 3 tuần 8 và tuần 9**.
  Thẻ nhớ, LCD, nút, testboard, dây do nhóm tự mang.
- Vì vậy gần như toàn bộ phát triển và kiểm thử phải làm **ở nhà, không có phần cứng**, trên
  Windows 11 + **WSL2 Ubuntu** (đã có sẵn trên máy). Hai buổi lab chỉ dùng để nối dây và chạy thật.
- **Đời Pi của lab chưa biết.** Nhóm sẽ hỏi lab (kèm câu hỏi: có được boot thẻ nhớ riêng với
  kernel tự build không). Thiết kế nhắm Pi 3/3B+/4 (một kernel 64-bit chung,
  `bcm2711_defconfig`, `kernel8.img`). Nếu lab là **Pi 5**: build với `bcm2712_defconfig`,
  dùng bộ DTB bcm2712, overlay trỏ tới GPIO của RP1, và pull-up **không** được khai báo bằng
  `brcm,pull` (RP1 không hiểu) – vì vậy overlay dùng cờ `GPIO_PULL_UP` trên `button-gpios`
  ngay từ đầu cho cả hai đời. Code driver không đổi. Nếu lab là Pi 2 / Zero (không 64-bit),
  phải build kernel 32-bit riêng – báo lại trước khi bắt đầu build.
- Chân GPIO của Pi là 3.3V, không chịu 5V.
- Kernel Linux đã có sẵn driver `hd44780` (drivers/auxdisplay) và `gpio-keys`. Nhóm **phải tự
  viết** driver của mình, không dùng hai driver đó.

## 3. Mục tiêu / Không làm / Thất bại

**Mục tiêu**
- Một driver tự viết điều khiển LCD HD44780 16x2 (4-bit, GPIO trực tiếp) và 4 nút nhấn.
- Cùng một mã nguồn build được thành module (`=m`) **và** built-in (`=y`).
- Demo cả hai mức từ một thẻ nhớ.
- Chương trình test tự động + ứng dụng menu 3 mục (mục 7).

**Không làm**
- Không đọc ngược từ LCD (RW nối GND), không đọc busy flag.
- Không LCD qua I2C, không LED 7 đoạn.
- Không game, chữ chạy hay hiệu ứng trang trí.
- Không hỗ trợ nhiều LCD cùng lúc.

**Coi là thất bại dù “chạy được”**
- Driver chỉ là vỏ bọc quanh `hd44780`/`gpio-keys` có sẵn, hoặc nhóm không giải thích được code.
- Số chân GPIO ghi cứng trong code (dễ hỏng do kernel mới đánh số GPIO khác).
- Phải sửa code hay build lại tại lab mới chạy được.

## 4. Các hướng đã cân nhắc

1. **Một driver gộp LCD + nút, tự viết toàn bộ** – **ĐÃ CHỌN.** Một module, hai file
   thiết bị `/dev/lcd` và `/dev/buttons`, ngắt GPIO và chống dội tự viết, chân khai báo bằng
   device tree overlay. Mọi logic là của nhóm, dễ giải thích; tích hợp vào kernel chỉ một thư mục
   + một mục Kconfig.
2. **Hai driver, nút đi qua input subsystem** (`/dev/input/eventX`). Chuẩn Linux hơn, có
   `evtest`, nhưng phần nút gần như trùng `gpio-keys` (khó trả lời “nhóm tự làm gì”) và tốn gấp
   đôi công tích hợp kernel. Loại.
3. **Ghi cứng số GPIO, dùng API GPIO kiểu cũ (legacy integer).** Nhanh nhất nhưng API đã lỗi thời
   và số GPIO trên kernel Pi mới bị dời (base ≥ 512), dễ hỏng khi cắm vào kit lab. Loại.

## 5. Phần cứng

> **Cập nhật 2026-12-30:** nhóm đã có Pi 4 2GB riêng và mua LCD bản **3.3V**. Nguồn LCD lấy 3.3V, không cần
> 74HCT245. Bảng chân tín hiệu giữ nguyên. Sơ đồ đang dùng: [wiring.md](wiring.md); phần 5V dưới đây không còn áp dụng.

| Tín hiệu | Chân BCM | Chân header | Ghi chú |
|---|---|---|---|
| LCD RS | GPIO5 | 29 | |
| LCD E | GPIO6 | 31 | |
| LCD D4 | GPIO13 | 33 | |
| LCD D5 | GPIO19 | 35 | |
| LCD D6 | GPIO26 | 37 | |
| LCD D7 | GPIO21 | 40 | |
| LCD RW | GND | – | chỉ ghi; LCD không bao giờ đẩy 5V vào Pi |
| LCD VDD / VSS | 5V / GND | 2 / 6 | |
| LCD V0 | biến trở 10k | – | chỉnh tương phản |
| LCD A / K (đèn nền) | 5V qua trở ~100Ω / GND | – | |
| Nút UP | GPIO17 | 11 | nối xuống GND, pull-up nội |
| Nút DOWN | GPIO27 | 13 | |
| Nút OK | GPIO22 | 15 | |
| Nút BACK | GPIO23 | 16 | |

Các chân tránh I2C (2,3), SPI0 (7–11), UART (14,15 – để dành cho console serial dự phòng).
Nút tích cực mức thấp, dùng pull-up nội (khai báo trong device tree), không cần trở ngoài.
*(Bảng chân là đề xuất của người thiết kế; builder được đổi nếu cần, miễn cập nhật overlay và
sơ đồ đấu dây.)*

**Linh kiện cần mua** (quyết định của người thiết kế):
- LCD 1602 loại **5V, không có module I2C**, controller HD44780 hoặc tương thích. Nếu module đã
  có sẵn trở đèn nền (thường có R8/R9 trên mạch) thì bỏ trở 100Ω ngoài.
- Mức logic: HD44780 thật nhận 3.3V là mức cao (VIH 2.2V), nhưng một số bản clone cần
  ~0.7·VDD ≈ 3.5V. **Dự phòng:** mua thêm 1 IC **74HCT245** (cấp 5V, đầu vào nhận 3.3V) để
  nâng mức 6 tín hiệu RS/E/D4–D7 nếu LCD hiển thị chập chờn ở buổi lab tuần 8. Sơ đồ dây phải
  vẽ cả hai phương án.
- 4 nút nhấn, biến trở 10k, testboard, dây đực-cái, 1 USB-TTL serial 3.3V (dự phòng console).

## 6. Driver `emsy_lcd`

### 6.1 Cấu trúc
- Một platform driver, `compatible = "hcmute,emsy-lcd"`, tên module `emsy_lcd`.
- Mã nguồn: `lcd.c` (giao thức HD44780 + `/dev/lcd`), `buttons.c` (ngắt, chống dội, hàng đợi
  sự kiện, `/dev/buttons`), `core.c` (probe/remove, đọc device tree), header chung `emsy_lcd.h`
  cho cả kernel và userspace (struct sự kiện, mã ioctl).
- Lấy GPIO bằng API descriptor (`devm_gpiod_get`, `devm_gpiod_get_array`) theo tên trong DT:
  `rs-gpios`, `enable-gpios`, `data-gpios` (4 chân), `button-gpios` (4 chân, thứ tự UP, DOWN,
  OK, BACK).
- Hai thiết bị qua `misc_register`: `/dev/lcd`, `/dev/buttons`.

### 6.2 LCD (`/dev/lcd`)
- Khởi tạo 4-bit đúng trình tự datasheet HD44780 (chờ >40ms sau cấp nguồn; 0x3 ba lần;
  0x2; function set 2 dòng 5x8; display on cursor off; clear; entry mode tăng).
- Ghi nibble: đặt D4–D7, xung E ≥ 450ns, chờ ≥ 37µs/lệnh, ≥ 1.52ms cho clear/home. Không dùng
  busy flag (RW = GND) nên dùng độ trễ cố định có dư.
- Truy cập LCD được khóa bằng mutex (nhiều tiến trình ghi cùng lúc không làm hỏng màn hình).
- `write()`: in ký tự tại con trỏ hiện tại. Ký tự điều khiển:
  `\n` xuống dòng 2 cột 0 (đang ở dòng 2 thì về dòng 1), `\r` về cột 0, `\f` xóa màn hình.
  Vượt cột 16 thì bỏ qua phần thừa của dòng. Nhờ vậy `echo "Xin chao" > /dev/lcd` chạy được.
- `ioctl` (khai báo trong `emsy_lcd.h`):
  - `LCD_IOC_CLEAR`
  - `LCD_IOC_SET_CURSOR` (dòng, cột)
  - `LCD_IOC_CURSOR_MODE` (ẩn / gạch / nhấp nháy)
  - `LCD_IOC_SET_CUSTOM_CHAR` (vị trí 0–7, 8 byte mẫu) – ghi CGRAM, in bằng byte 0x00–0x07
    qua `write()`.

### 6.3 Nút nhấn (`/dev/buttons`)
- Mỗi nút một IRQ (`gpiod_to_irq`, cả cạnh lên và xuống), đăng ký bằng
  `devm_request_threaded_irq`:
  - **phần ngắt nhanh (hard IRQ)** chỉ ghi `ktime_get_ns()` (CLOCK_MONOTONIC) – để mục “đo
    phản xạ” chính xác;
  - **phần thread** đọc mức chân bằng `gpiod_get_value_cansleep()` và chống dội.
  Mọi truy cập GPIO trong driver (cả LCD) dùng API `_cansleep`, vì GPIO giả lập trong máy ảo
  (gpio-sim) là chip “có thể ngủ”; cách này cũng đúng trên Pi thật.
- BCM2835 không có debounce phần cứng nên **chống dội bằng phần mềm**: bỏ qua chuyển trạng
  thái trong vòng ~20ms sau lần chuyển hợp lệ trước (giá trị là lựa chọn của builder).
- Sự kiện vào hàng đợi vòng (vd. 32 phần tử, đầy thì bỏ sự kiện cũ nhất):
  ```c
  struct emsy_btn_event { __u64 timestamp_ns; __u8 button; __u8 pressed; __u8 pad[6]; };
  ```
- `read()` chặn đến khi có sự kiện (trả `-EAGAIN` nếu `O_NONBLOCK`); hỗ trợ `poll()` để ứng
  dụng vừa chờ nút vừa cập nhật đồng hồ mỗi giây.
- Một người mở `/dev/buttons` tại một thời điểm là đủ (builder quyết định có cho nhiều người
  đọc không).

### 6.4 Device tree
- Một overlay `emsy-lcd-overlay.dts` → `emsy-lcd.dtbo`, khai báo node `hcmute,emsy-lcd` với các
  chân ở mục 5 và cấu hình pull-up cho nút. Bật bằng `dtoverlay=emsy-lcd` trong `config.txt`.
  Dùng chung cho cả module và built-in.

### 6.5 Hai mức build
- Thư mục `drivers/misc/emsy_lcd/` trong cây kernel `raspberrypi/linux` (nhánh khớp Raspberry
  Pi OS mà nhóm cài, vd. `rpi-6.12.y`), có `Kconfig` (`config EMSY_LCD`, tristate) và `Makefile`,
  nối vào `drivers/misc/Kconfig` và `Makefile`. Giữ thêm một bản patch để báo cáo.
- Biên dịch chéo trên WSL (`aarch64-linux-gnu-`).
- **Một thẻ nhớ, hai kernel:** `kernel8-mod.img` (EMSY_LCD=m, module cài vào
  `/lib/modules/...`) và `kernel8-builtin.img` (EMSY_LCD=y). Đổi qua lại bằng dòng
  `kernel=` trong `config.txt`. Với bản module, demo `insmod`/`lsmod`/`rmmod`; với bản
  built-in, demo rằng `/dev/lcd` có sẵn ngay khi khởi động mà không cần nạp gì.
- Trên kernel module, overlay đang bật sẽ làm hệ thống **tự nạp** module khi khởi động, khiến
  `insmod` trực tiếp báo “File exists”. Vì vậy với kernel module, file `.ko` để ngoài
  `/lib/modules` (vd. `/home/pi/emsy_lcd.ko`) hoặc blacklist `emsy_lcd`, để lúc demo nạp bằng tay.
- Lưu ý: kernel built-in nên đặt version string riêng (`CONFIG_LOCALVERSION`) để hai bộ
  `/lib/modules` không giẫm lên nhau.

## 7. Phần mềm userspace (C)

### 7.1 `lcd_test` – chương trình test
Chạy tuần tự, in PASS/FAIL ra terminal:
1. Mở `/dev/lcd`, xóa màn hình, ghi chuỗi 2 dòng, đặt con trỏ, ghi đè ký tự.
2. Nạp 8 ký tự tự định nghĩa và in ra.
3. Thử các ioctl với tham số sai (dòng 5, vị trí CGRAM 9) → phải nhận lỗi `-EINVAL`.
4. Yêu cầu người dùng bấm lần lượt UP, DOWN, OK, BACK; mỗi nút phải ra đúng một sự kiện
   nhấn + một sự kiện nhả (kiểm tra chống dội), có timeout.

Việc kiểm tra màn hình hiển thị đúng là do người nhìn xác nhận; chương trình chỉ kiểm tra
giá trị trả về.

### 7.2 `lcd_menu` – ứng dụng demo
- Vòng lặp `poll()` trên `/dev/buttons` với timeout để cập nhật màn hình định kỳ.
- Menu: UP/DOWN chọn, OK vào, BACK quay lại. Ba mục:
  1. **Đồng hồ:** `HH:MM:SS` dòng 1, `DD/MM/YYYY` dòng 2, cập nhật mỗi giây.
  2. **Tài nguyên:** thanh % CPU (từ `/proc/stat`) và % RAM (từ `/proc/meminfo`), vẽ bằng ký tự
     tự định nghĩa (5 mức tô một ô → độ phân giải 1/5 ô), cập nhật ~1 giây.
  3. **Đo phản xạ:** hiện “San sang...”, chờ ngẫu nhiên 2–5s, hiện “BAM!”, ghi thời điểm
     CLOCK_MONOTONIC ngay sau khi `write` trả về; bấm OK → thời gian phản ứng = timestamp sự kiện
     − thời điểm hiện chữ, hiển thị ms và kỷ lục tốt nhất trong phiên. Bấm sớm → “Som qua!”.
- **Bắt buộc:** `lcd_menu` chạy tự động khi khởi động (systemd service), để demo không phụ thuộc
  việc lab có mạng/màn hình hay không. `lcd_test` cần console: ưu tiên SSH; nếu lab không có mạng
  thì dùng console serial qua USB-TTL (bật `enable_uart=1` sẵn trên thẻ).

### 7.3 Dòng lệnh
`echo "Xin chao" > /dev/lcd` và `printf '\fHello\nWorld' > /dev/lcd` phải chạy được.

## 8. Kiểm thử không có phần cứng

- Máy ảo QEMU `virt` aarch64 chạy trong WSL, kernel test bật `CONFIG_GPIO_SIM` (GPIO giả lập,
  hỗ trợ ngắt). Chip tạo qua configfs **không có node device tree** nên không thể trỏ
  `rs-gpios` tới nó. Builder chọn một trong hai: khai báo gpio-sim ngay trong device tree của
  máy ảo (gpio-sim có binding DT) kèm node `hcmute,emsy-lcd`, hoặc một module “board” chỉ dùng
  khi test, đăng ký platform device + GPIO lookup table.
- **Nút:** đổi pull của dòng GPIO giả (sysfs của gpio-sim) để tạo cạnh → kiểm tra sự kiện,
  chống dội, `poll`, `O_NONBLOCK`.
- **LCD:** bật chế độ debug của driver để ghi lại từng nibble/lệnh gửi ra (vd. `dev_dbg` hoặc
  tracepoint), so với trình tự mong đợi (init, clear, đặt con trỏ, CGRAM). Thời gian chính xác
  không kiểm chứng được trên máy ảo; chỉ kiểm được ở lab.
- Ứng dụng `lcd_menu`/`lcd_test` chạy được trên máy ảo với driver này.

## 9. Kế hoạch dùng hai buổi lab

- **Trước tuần 8:** thẻ nhớ đã có Raspberry Pi OS + hai kernel + overlay + chương trình
  userspace đã biên dịch, SSH bật sẵn; mạch LCD + nút đã cắm sẵn trên testboard (chỉ còn nối dây
  từ testboard vào header Pi). Mang thêm dây dự phòng, một LCD dự phòng nếu được.
- **Tuần 8:** khởi động, nối dây, chạy `lcd_test`; sửa timing/chân nếu cần (sửa ở nhà
  trong tuần, không cần kit để build lại). Quay video demo cho phần đánh giá quá trình nếu dùng chung.
- **Tuần 9:** chạy lại toàn bộ, demo và báo cáo.

## 10. Giả định khi chưa có thông tin

Nhóm chưa biết đời Pi của lab, số thành viên và thời gian còn lại. Kế hoạch đi tiếp với:
- **Pi 3/4, 64-bit** (mục 2). Khi lab trả lời khác, chỉ đổi phần build kernel/overlay.
- **Chia việc thành 5 gói** độc lập để gán cho tối đa 5 người (gộp lại nếu ít người):
  (1) LCD trong driver, (2) nút + ngắt trong driver, (3) Kconfig/overlay/build kernel/thẻ nhớ,
  (4) `lcd_test` + máy ảo test, (5) `lcd_menu` + sơ đồ mạch + báo cáo.
- **Thứ tự ưu tiên khi thiếu thời gian** (cắt từ dưới lên): module chạy trên Pi → built-in →
  `lcd_menu` đủ 3 mục → `lcd_test` → máy ảo gpio-sim → systemd/serial dự phòng.

## 11. Để lại cho builder
- Chi tiết tổ chức mã nguồn, tên hàm, kích thước hàng đợi, thời gian chống dội cụ thể.
- Cách gắn driver vào gpio-sim trong máy ảo.
- Cách cài kernel và module lên thẻ nhớ từ WSL.
- Có làm systemd service hay không.

## 12. Ngoài phạm vi thiết kế này (nhóm tự lo)
- Hỏi lab đời Pi; chuẩn bị thẻ nhớ, LCD, nút, testboard.
- Quyển báo cáo (tiếng Anh nếu lớp tiếng Anh) và trang phân công đóng góp.
