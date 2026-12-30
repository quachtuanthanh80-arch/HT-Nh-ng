# Hướng dẫn chạy trên Raspberry Pi 4 (ở nhà và ở lab)

Làm theo thứ tự từ trên xuống. Nhóm có Pi 4 riêng nên làm hết phần 1–7 ở nhà trước, rồi mang nguyên bộ đã chạy được đến phòng C404B để demo. Đấu dây xem [wiring.md](wiring.md).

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

Xong bước này, LCD phải hiện menu mà không cần gõ gì. Chưa hiện thì xem phần 8.

## 4. Kiểm tra phần cứng

```sh
uname -r                          # 6.12.x-emsy-builtin+
sudo dmesg | grep emsy_lcd        # probed (4 data, 4 buttons)
sudo systemctl stop lcd-menu      # lcd_test cần dùng nút một mình
lcd_test
sudo systemctl start lcd-menu
```

`lcd_test` in PASS/FAIL cho từng mục. Khi nó in `Bam UP`, `Bam DOWN`, `Bam OK`, `Bam BACK`, bấm đúng nút đó một lần, mỗi nút có 10 giây. Nhìn LCD để xác nhận chữ và ký tự ô cờ hiện đúng, vì chương trình không tự nhìn được màn hình.

Thử tiếp cả 4 mục trong menu. Thời gian phản xạ bình thường vào khoảng 150–500 ms.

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

### 5.4. Đấu phản xạ hai người

Trong menu chọn `3.Dau phan xa`. A đặt sẵn ngón tay lên nút UP, B lên nút DOWN, chưa ai bấm.

1. Bấm OK. LCD hiện `San sang...` trong 2–5 giây.
2. Khi hiện `BAM!`, ai bấm trước thì thắng. Dòng trên là thời gian phản xạ của người thắng, dòng dưới là người kia chậm hơn bao nhiêu.
3. Chơi thêm một ván, cho một người bấm trước khi có `BAM!`: người đó bị xử thua (`som qua!`).

Điều cần nói với giảng viên: mỗi nút có luồng ngắt riêng, nên khi hai người bấm gần như cùng lúc, thứ tự sự kiện trong hàng đợi có thể ngược với thứ tự bấm. Chương trình chọn người thắng theo thời điểm driver ghi ngay trong ngắt cứng, không theo thứ tự đọc được.

### 5.5. Độ trễ đo trực tiếp

Trong menu chọn `4.Do tre` rồi bấm UP, DOWN hoặc OK vài lần. LCD hiện thời gian từ lúc nhấn đến khi LCD nhận đủ chữ. Bấm BACK để thoát.

## 6. Đo đạc cho báo cáo

Làm ở nhà, khi phần 4 đã đạt. Thẻ cài từ trước khi có `measure.sh` thì làm lại bước 2.2, 2.3 và chạy lại `install.sh` (phần 3, bước 3).

Script tự dừng menu, đo, rồi trả mọi thứ về như cũ, kể cả khi bấm Ctrl+C. Mỗi phép đo tự kết thúc sau 15 giây không ai bấm nút, sau đó hỏi đã bấm bao nhiêu lần. **Người bấm phải tự đếm**, vì con số này dùng để biết driver có bỏ sót lần nào không.

**6.1. Độ trễ và độ dội** (kernel `builtin`, khoảng 10 phút):

```sh
sudo bash /boot/firmware/emsy/measure.sh idle      # 100 lần nhấn, khoảng 1 lần mỗi giây
sudo bash /boot/firmware/emsy/measure.sh load      # như trên, mọi nhân CPU đều bận
sudo bash /boot/firmware/emsy/measure.sh bounce    # mỗi nút 25 lần; LCD không đổi vì driver đang được gỡ
```

Nếu số lần nhấn bị lệch thì đo lại lượt đó và đếm kỹ hơn trước khi kết luận driver bỏ sót.

**6.2. Thời điểm driver sẵn sàng**, 5 lần khởi động cho mỗi kernel. Với kernel `builtin`, lặp lại 5 lần:

```sh
sudo bash /boot/firmware/emsy/measure.sh boot
sudo reboot
```

Với kernel `mod`, bình thường module được nạp bằng tay nên không so sánh được. Bật tự nạp trước:

```sh
sudo bash /boot/firmware/emsy/measure.sh boot-auto-on
sudo bash /boot/firmware/emsy/switch-kernel.sh mod
```

Sau khi Pi khởi động lại, lặp lại 5 lần `measure.sh boot` và `sudo reboot`. Đo xong **phải tắt tự nạp**, nếu không thì phần demo 5.2 sẽ báo `File exists`:

```sh
sudo bash /boot/firmware/emsy/measure.sh boot-auto-off
sudo bash /boot/firmware/emsy/switch-kernel.sh builtin
```

**6.3. Vẽ biểu đồ.** Tắt Pi (`sudo poweroff`), cắm thẻ vào laptop, chép các file trong `emsy/results` của ổ `bootfs` vào `docs/measurements/` của repo, rồi chạy trong WSL:

```sh
python3 -m venv ~/venv && ~/venv/bin/pip install matplotlib    # chỉ lần đầu
~/venv/bin/python scripts/plot_measurements.py docs/measurements
```

Kết quả là `summary.md` và 4 ảnh PNG trong cùng thư mục. Cách đọc và các giới hạn phải ghi vào báo cáo: [measurements/README.md](measurements/README.md).

## 7. Khi mọi thứ đã chạy

- [ ] Quay video cả hai mức, thấy rõ LCD, tay bấm nút và màn hình lệnh
- [ ] Chụp mạch đã nối, ảnh LCD ở từng màn hình (dùng cho báo cáo)
- [ ] Lưu log cho báo cáo:
  ```sh
  { cat /proc/device-tree/model; echo; uname -a; sudo dmesg | grep -i emsy; grep emsy_btn /proc/interrupts; } > ~/lab-log.txt
  ```
- [ ] Ghi lại mọi lỗi kèm lệnh đã chạy, để sửa trước tuần 9
- [ ] Tắt đúng cách: `sudo poweroff`, chờ đèn xanh tắt hẳn rồi mới rút nguồn

## 8. Khi gặp lỗi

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
| `insmod` báo `File exists` | Module đã nạp: `sudo rmmod emsy_lcd` rồi làm lại. Nếu lần khởi động nào cũng bị thì chưa tắt tự nạp: `measure.sh boot-auto-off` |
| `insmod` báo `Invalid module format` | Đang chạy sai kernel: `switch-kernel.sh mod` |
| Đồng hồ sai giờ | Không có mạng: `sudo date -s "2027-01-05 09:00"` (thay bằng giờ thật) |

**Xem driver đã gửi gì ra LCD:**

```sh
sudo cat /sys/kernel/debug/emsy_lcd/xfer
```

Đúng dữ liệu mà màn hình sai thì lỗi ở dây hoặc mức điện áp, không phải ở driver.

**Kernel mới không khởi động được:** rút nguồn, cắm thẻ vào laptop, xóa dòng `kernel=...` trong `config.txt` của ổ `bootfs`. Pi sẽ quay lại kernel gốc. Nếu còn đăng nhập được thì dùng `switch-kernel.sh stock`.
