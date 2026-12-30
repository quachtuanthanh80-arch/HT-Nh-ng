# Sơ đồ đấu dây: Raspberry Pi 4 + LCD 1602 + 4 nút nhấn

Số chân ở đây khớp với [`dts/emsy-lcd-overlay.dts`](../dts/emsy-lcd-overlay.dts). Đổi chân thì sửa overlay và build lại, không sửa code driver.

**LCD của nhóm là bản 3.3V. Mạch này không dùng chân 5V nào của Pi (chân 2 và 4).** Cắm nhầm 5V có thể làm hỏng LCD và chân GPIO.

**Rút nguồn Pi trước khi cắm hoặc đổi dây.**

## 1. Header 40 chân của Pi 4

Cầm Pi sao cho header ở cạnh phải, cổng USB ở phía dưới: chân 1 nằm trên cùng bên trái, chân 2 trên cùng bên phải. Các chân nhóm dùng được ghi tên trong ngoặc vuông.

```
                 trái    phải
[nguồn] 3V3     ( 1)    ( 2)  5V      KHÔNG DÙNG
         GPIO2  ( 3)    ( 4)  5V      KHÔNG DÙNG
         GPIO3  ( 5)    ( 6)  GND     [GND testboard]
         GPIO4  ( 7)    ( 8)  GPIO14  [serial TXD, dự phòng]
           GND  ( 9)    (10)  GPIO15  [serial RXD, dự phòng]
[UP]    GPIO17  (11)    (12)  GPIO18
[DOWN]  GPIO27  (13)    (14)  GND     [GND của USB-TTL]
[OK]    GPIO22  (15)    (16)  GPIO23  [BACK]
           3V3  (17)    (18)  GPIO24
        GPIO10  (19)    (20)  GND
         GPIO9  (21)    (22)  GPIO25
        GPIO11  (23)    (24)  GPIO8
           GND  (25)    (26)  GPIO7
         GPIO0  (27)    (28)  GPIO1
[RS]     GPIO5  (29)    (30)  GND
[E]      GPIO6  (31)    (32)  GPIO12
[D4]    GPIO13  (33)    (34)  GND
[D5]    GPIO19  (35)    (36)  GPIO16
[D6]    GPIO26  (37)    (38)  GPIO20
           GND  (39)    (40)  GPIO21  [D7]
```

## 2. LCD 1602 (bản 3.3V, không có module I2C)

| Chân LCD | Tên | Nối tới |
|---|---|---|
| 1 | VSS | GND |
| 2 | VDD | **3.3V (chân 1 của Pi)** |
| 3 | V0 | chân giữa của biến trở 10k; hai chân ngoài nối 3.3V và GND |
| 4 | RS | GPIO5 (chân 29) |
| 5 | RW | **GND, bắt buộc** |
| 6 | E | GPIO6 (chân 31) |
| 7–10 | D0–D3 | bỏ trống (chế độ 4-bit) |
| 11 | D4 | GPIO13 (chân 33) |
| 12 | D5 | GPIO19 (chân 35) |
| 13 | D6 | GPIO26 (chân 37) |
| 14 | D7 | GPIO21 (chân 40) |
| 15 | A | 3.3V qua điện trở 220Ω |
| 16 | K | GND |

Vì sao RW phải nối GND: driver chỉ ghi, không đọc. Khi RW ở mức cao, LCD cũng xuất tín hiệu ra D4–D7 trong lúc Pi đang xuất, hai bên đẩy nhau và có thể hỏng chân. Nối GND thì LCD chỉ nhận dữ liệu.

Đèn nền tối: 220Ω là mức an toàn nhưng có thể hơi tối ở 3.3V. Mắc song song 2 điện trở (còn 110Ω) hoặc 3 điện trở (còn 73Ω). Chỉ nối thẳng 3.3V khi shop hoặc datasheet xác nhận mạch LCD đã có sẵn điện trở đèn nền.

## 3. Nút nhấn

Mỗi nút nối giữa chân GPIO và GND. Không cần điện trở ngoài, vì overlay đã bật pull-up trong Pi.

| Nút | GPIO | Chân Pi | Đầu còn lại |
|---|---|---|---|
| UP | 17 | 11 | GND |
| DOWN | 27 | 13 | GND |
| OK | 22 | 15 | GND |
| BACK | 23 | 16 | GND |

Nút 4 chân: dùng **hai chân chéo nhau**. Hai chân cùng một phía luôn thông nhau, cắm nhầm thì Pi sẽ thấy nút bị nhấn mãi.

## 4. Bố trí trên testboard

```
 Pi chân 1 (3V3) ───► thanh (+) ──┬── LCD 2 (VDD)
                                  ├── 220Ω ── LCD 15 (A)
                                  └── biến trở, chân ngoài 1

 Pi chân 6 (GND) ───► thanh (–) ──┬── LCD 1 (VSS), LCD 5 (RW), LCD 16 (K)
                                  ├── biến trở, chân ngoài 2
                                  └── một chân của cả 4 nút

 biến trở, chân giữa ──► LCD 3 (V0)

 Pi 29 ─► LCD 4  (RS)        Pi 11 ─► nút UP
 Pi 31 ─► LCD 6  (E)         Pi 13 ─► nút DOWN
 Pi 33 ─► LCD 11 (D4)        Pi 15 ─► nút OK
 Pi 35 ─► LCD 12 (D5)        Pi 16 ─► nút BACK
 Pi 37 ─► LCD 13 (D6)
 Pi 40 ─► LCD 14 (D7)
```

Lưu ý: nhiều testboard có thanh nguồn bị đứt ở giữa. Nếu dùng cả hai nửa thì nối chúng lại.

## 5. Nếu LCD trong tay là loại 5V

Dấu hiệu: cấp 3.3V, đèn nền sáng nhưng vặn hết biến trở mà chữ vẫn rất mờ hoặc không thấy. Cách tốt nhất là đổi đúng bản 3.3V. Nếu buộc phải dùng loại 5V:

- Chỉ chuyển VDD, chân A (vẫn qua điện trở) và một chân ngoài của biến trở sang 5V (chân 2 của Pi). Rút dây 3.3V khỏi thanh (+) trước: **không bao giờ nối 3.3V với 5V**.
- **RW phải nối GND trước khi cấp điện.** Nếu RW hở hoặc ở mức cao, LCD đẩy 5V vào chân GPIO.
- Nếu chữ sai hoặc chập chờn, thêm IC 74HCT245 cấp 5V để nâng 6 tín hiệu RS, E, D4–D7 từ 3.3V lên 5V.

## 6. Kiểm tra trước khi cấp điện

- [ ] Chân 2 và chân 4 (5V) của Pi **không** cắm dây nào.
- [ ] Đo thông mạch: 3.3V và GND **không** chập nhau.
- [ ] Chân 5 (RW) của LCD thông với GND.
- [ ] Không chân GPIO nào thông thẳng với thanh 3.3V.
- [ ] Mỗi nút: chỉ thông với GND khi nhấn.
- [ ] Đếm lại chân 29–40 từ phía cổng USB: chân 39 và 40 là hàng cuối cùng.
