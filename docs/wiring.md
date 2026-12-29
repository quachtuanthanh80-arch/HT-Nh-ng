# Sơ đồ đấu dây: Raspberry Pi 4 + LCD 1602 + 4 nút nhấn

Số chân ở đây khớp với [`dts/emsy-lcd-overlay.dts`](../dts/emsy-lcd-overlay.dts). Đổi chân thì sửa overlay và build lại, không sửa code driver.

**Rút nguồn Pi trước khi cắm hoặc đổi dây.** Chân GPIO chỉ chịu 3.3V: không để dây 5V chạm vào bất kỳ chân GPIO nào.

## 1. Header 40 chân của Pi 4

Cầm Pi sao cho header ở cạnh phải, cổng USB ở phía dưới: chân 1 nằm trên cùng bên trái, chân 2 trên cùng bên phải. Các chân nhóm dùng được ghi tên trong ngoặc vuông.

```
                 trái    phải
           3V3  ( 1)    ( 2)  5V      [nguồn LCD]
         GPIO2  ( 3)    ( 4)  5V      [đèn nền]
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

## 2. LCD 1602 (loại 5V, không có module I2C)

| Chân LCD | Tên | Nối tới |
|---|---|---|
| 1 | VSS | GND |
| 2 | VDD | 5V (chân 2 của Pi) |
| 3 | V0 | chân giữa của biến trở 10k; hai chân ngoài nối 5V và GND |
| 4 | RS | GPIO5 (chân 29) |
| 5 | RW | **GND, bắt buộc** |
| 6 | E | GPIO6 (chân 31) |
| 7–10 | D0–D3 | bỏ trống (chế độ 4-bit) |
| 11 | D4 | GPIO13 (chân 33) |
| 12 | D5 | GPIO19 (chân 35) |
| 13 | D6 | GPIO26 (chân 37) |
| 14 | D7 | GPIO21 (chân 40) |
| 15 | A | 5V qua điện trở 100Ω (bỏ điện trở nếu mạch LCD đã có sẵn trở đèn nền) |
| 16 | K | GND |

Vì sao RW phải nối GND: khi RW ở mức cao, LCD đẩy tín hiệu 5V ra D4–D7 và có thể làm hỏng Pi. Nối GND thì LCD chỉ nhận dữ liệu.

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
 Pi chân 2 (5V)  ───► thanh (+) ──┬── LCD 2 (VDD)
                                  ├── 100Ω ── LCD 15 (A)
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

## 5. Phương án dự phòng: thêm IC 74HCT245

Dùng khi LCD hiện chữ sai hoặc lúc được lúc không, dù dây và tương phản đã đúng. Một số LCD giá rẻ cần mức cao khoảng 3.5V, còn Pi chỉ cho 3.3V. IC này nhận 3.3V và xuất ra 5V.

Phải là loại **HCT**. Loại 74HC245 cấp 5V không bảo đảm nhận được mức 3.3V.

| Chân IC | Tên | Nối tới |
|---|---|---|
| 20 | VCC | 5V |
| 10 | GND | GND |
| 1 | DIR | 5V (chiều A → B) |
| 19 | /OE | GND (luôn cho phép) |
| 2 (A1) → 18 (B1) | RS | Pi 29 → LCD 4 |
| 3 (A2) → 17 (B2) | E | Pi 31 → LCD 6 |
| 4 (A3) → 16 (B3) | D4 | Pi 33 → LCD 11 |
| 5 (A4) → 15 (B4) | D5 | Pi 35 → LCD 12 |
| 6 (A5) → 14 (B5) | D6 | Pi 37 → LCD 13 |
| 7 (A6) → 13 (B6) | D7 | Pi 40 → LCD 14 |
| 8, 9 (A7, A8) | không dùng | GND |
| 12, 11 (B7, B8) | không dùng | bỏ trống |

Kiểm tra DIR (chân 1) trước khi cấp điện: nếu nối nhầm xuống GND, IC sẽ đẩy 5V ngược về Pi. Nút nhấn vẫn nối thẳng vào Pi.

## 6. Kiểm tra trước khi cấp điện

- [ ] Đo thông mạch: 5V và GND **không** chập nhau.
- [ ] Chân 5 (RW) của LCD thông với GND.
- [ ] Không chân GPIO nào thông với thanh 5V.
- [ ] Mỗi nút: chỉ thông với GND khi nhấn.
- [ ] Đếm lại chân 29–40 từ phía cổng USB: chân 39 và 40 là hàng cuối cùng.
