# Hướng dẫn chạy trên Raspberry Pi 4 (ở nhà và ở lab)

Làm theo thứ tự từ trên xuống. Nhóm có Pi 4 riêng nên làm hết phần 1–6 ở nhà trước, rồi mang nguyên bộ đã chạy được đến phòng C404B để demo. Đấu dây xem [wiring.md](wiring.md).

## 1. Linh kiện

- [ ] Raspberry Pi 4 2GB và nguồn USB-C 5V 3A
- [ ] Thẻ microSD (từ 8GB) đã chuẩn bị theo phần 2; nên có thêm một thẻ dự phòng
- [ ] Đầu đọc thẻ
- [ ] LCD 1602 bản **3.3V**, không có module I2C, đã hàn hàng rào 16 chân
- [ ] 4 nút nhấn 12x12, biến trở 10k, điện trở 220Ω (vài cái), testboard
- [ ] Dây đực–cái (Pi → testboard, cần 12 sợi) và dây cắm testboard, mang dư
- [ ] USB-TTL loại 3.3V (không bắt buộc, dự phòng khi không có mạng)
- [ ] Đồng hồ đo, laptop có WSL và repo này

## 2. Chuẩn bị thẻ nhớ (ở nhà)

**2.1. Ghi hệ điều hành.** Trong Raspberry Pi Imager chọn Raspberry Pi 4 → **Raspberry Pi OS Lite (64-bit)**. Trong phần tùy chỉnh:
- user `pi`, đặt mật khẩu dễ nhớ
- bật SSH bằng mật khẩu
- nhập Wi-Fi: dùng hotspot điện thoại của nhóm, vì mạng ở lab có thể không cho dùng

**2.2. Lấy bộ file đã build.** Trên GitHub: Actions → lượt chạy `ci` có job *Pi kernels + SD payload* thành công → tải `emsy-pi-payload` ở mục Artifacts. Giải nén vào thư mục gốc của repo trong WSL:

```sh
unzip -o /mnt/c/Users/<tên>/Downloads/emsy-pi-payload.zip
ls out/pi user/build/aarch64
```

Hoặc tự build: `make pi && bash scripts/verify-pi-build.sh && make -C user`.

**2.3. Chép vào thẻ.** Cắm lại thẻ, xem ổ `bootfs` mang chữ gì trong Windows (ví dụ E:):

```sh
sudo mkdir -p /mnt/e
sudo mount -t drvfs E: /mnt/e
bash scripts/sd/install-sdcard.sh /mnt/e
sudo umount /mnt/e
```

Phải thấy dòng `SD card ready`. Eject thẻ trong Windows rồi mới rút.

**2.4. Cắm sẵn mạch** lên testboard và làm hết danh sách kiểm tra ở cuối [wiring.md](wiring.md).

## 3. Khởi động lần đầu

1. Cắm thẻ, nối dây, rồi mới cấp nguồn. Lần đầu Pi tự khởi động lại để chuẩn bị thẻ, nên chờ vài phút.
2. Đăng nhập bằng một trong hai cách:
   - **SSH**, laptop và Pi cùng hotspot:
     ```sh
     ssh pi@raspberrypi.local
     ```
     Nếu không tìm thấy tên, xem địa chỉ IP trong danh sách thiết bị của hotspot.
   - **Serial** khi không có mạng: TXD của USB-TTL → chân 10, RXD → chân 8, GND → chân 14, **không nối dây nguồn**. Mở PuTTY, chọn Serial, tốc độ 115200.
3. Xác nhận đời Pi, rồi cài (chỉ một lần cho mỗi thẻ):
   ```sh
   cat /proc/device-tree/model; echo
   sudo bash /boot/firmware/emsy/install.sh
   ```
   Pi tự khởi động lại vào kernel có driver tích hợp.

Xong bước này, LCD phải hiện menu mà không cần gõ gì. Chưa hiện thì xem phần 7.

## 4. Kiểm tra phần cứng

```sh
uname -r                          # 6.12.x-emsy-builtin+
sudo dmesg | grep emsy_lcd        # probed (4 data, 4 buttons)
sudo systemctl stop lcd-menu      # lcd_test cần dùng nút một mình
lcd_test
sudo systemctl start lcd-menu
```

`lcd_test` in PASS/FAIL cho từng mục. Khi nó in `Bam UP`, `Bam DOWN`, `Bam OK`, `Bam BACK`, bấm đúng nút đó một lần, mỗi nút có 10 giây. Nhìn LCD để xác nhận chữ và ký tự ô cờ hiện đúng, vì chương trình không tự nhìn được màn hình.

Thử tiếp cả 3 mục trong menu. Thời gian phản xạ bình thường vào khoảng 150–500 ms.

## 5. Kịch bản demo

### 5.1. Mức Tốt: driver biên dịch chung với kernel

```sh
sudo bash /boot/firmware/emsy/switch-kernel.sh builtin
```

Sau khi Pi khởi động lại:

```sh
uname -r                                              # 6.12.x-emsy-builtin+
lsmod | grep emsy                                     # không có gì: không phải module
grep emsy /lib/modules/$(uname -r)/modules.builtin    # driver nằm trong kernel
ls -l /dev/lcd /dev/buttons                           # có sẵn ngay khi khởi động
```

### 5.2. Mức Đáp ứng: driver dạng module

```sh
sudo bash /boot/firmware/emsy/switch-kernel.sh mod
```

Sau khi Pi khởi động lại, LCD chưa hiện gì vì driver chưa được nạp:

```sh
uname -r                                  # 6.12.x-emsy-mod+
ls /dev/lcd                               # chưa có
sudo systemctl stop lcd-menu
sudo insmod /opt/emsy/emsy_lcd.ko
lsmod | grep emsy
ls -l /dev/lcd /dev/buttons
echo "Xin chao" > /dev/lcd
sudo systemctl start lcd-menu             # menu hiện lên
```

Gỡ module:

```sh
sudo systemctl stop lcd-menu
sudo rmmod emsy_lcd
ls /dev/lcd                               # đã mất
```

### 5.3. Ghi thẳng ra LCD từ dòng lệnh

```sh
sudo systemctl stop lcd-menu
printf '\fHCMUTE EMSY\nNhom ...' > /dev/lcd
btn_dump -n 4                             # bấm nút, xem sự kiện: nút, nhấn/nhả, thời điểm ns
```

## 6. Khi mọi thứ đã chạy

- [ ] Quay video cả hai mức, thấy rõ LCD, tay bấm nút và màn hình lệnh
- [ ] Chụp mạch đã nối, ảnh LCD ở từng màn hình (dùng cho báo cáo)
- [ ] Lưu log cho báo cáo:
  ```sh
  { cat /proc/device-tree/model; echo; uname -a; sudo dmesg | grep -i emsy; grep emsy_btn /proc/interrupts; } > ~/lab-log.txt
  ```
- [ ] Ghi lại mọi lỗi kèm lệnh đã chạy, để sửa trước tuần 9
- [ ] Tắt đúng cách: `sudo poweroff`, chờ đèn xanh tắt hẳn rồi mới rút nguồn

## 7. Khi gặp lỗi

| Hiện tượng | Kiểm tra |
|---|---|
| LCD không sáng | Chân 2, 15 (3.3V) và 1, 16 (GND) của LCD |
| Đèn nền tối | Mắc song song 2–3 điện trở 220Ω ([wiring.md](wiring.md), mục 2) |
| Đèn sáng nhưng chữ rất mờ dù vặn hết biến trở | Có thể là LCD bản 5V ([wiring.md](wiring.md), mục 5) |
| LCD sáng nhưng trống | Vặn biến trở từ đầu này sang đầu kia trước. Sau đó kiểm tra E và RS |
| Một hàng ô đen đặc | LCD có điện nhưng chưa được khởi tạo: `sudo dmesg \| grep emsy`, rồi kiểm tra E, RS, D4–D7 |
| Chữ sai hoặc lúc được lúc không | Dây lỏng hoặc D4–D7 đảo thứ tự. Kiểm tra lại từng dây theo bảng |
| LCD bị nhiễu sau khi chạm dây | Khởi động lại Pi, hoặc `rmmod` rồi `insmod` với bản module, để khởi tạo lại LCD |
| Không có `/dev/lcd` ở bản tích hợp | `uname -r` có chữ `-emsy-builtin` không; `/boot/firmware/config.txt` có dòng `dtoverlay=emsy-lcd` không |
| Nút luôn báo nhấn | Nút 4 chân cắm sai cặp chân, dùng hai chân chéo nhau |
| `lcd_test` báo `/dev/buttons busy` | `sudo systemctl stop lcd-menu` |
| `insmod` báo `File exists` | Module đã nạp: `sudo rmmod emsy_lcd` rồi làm lại |
| `insmod` báo `Invalid module format` | Đang chạy sai kernel: `switch-kernel.sh mod` |
| Đồng hồ sai giờ | Không có mạng: `sudo date -s "2027-01-05 09:00"` (thay bằng giờ thật) |

**Xem driver đã gửi gì ra LCD:**

```sh
sudo cat /sys/kernel/debug/emsy_lcd/xfer
```

Đúng dữ liệu mà màn hình sai thì lỗi ở dây hoặc mức điện áp, không phải ở driver.

**Kernel mới không khởi động được:** rút nguồn, cắm thẻ vào laptop, xóa dòng `kernel=...` trong `config.txt` của ổ `bootfs`. Pi sẽ quay lại kernel gốc. Nếu còn đăng nhập được thì dùng `switch-kernel.sh stock`.
