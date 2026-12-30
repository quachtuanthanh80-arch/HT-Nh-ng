# Thiết kế: Đo đạc trên mạch thật và đấu phản xạ 2 người

Ngày: 2026-12-30. Bổ sung cho [thiết kế driver](2026-12-14-lcd-button-driver-design.md).

## 1. Mục đích và lý do

Nhóm muốn bài khác các báo cáo tham khảo. Ngắt cho nút, chống dội, device tree, module + built-in thì
báo cáo LCD2004 trên Pi 5 đã có đủ. Cả ba báo cáo làm driver đều không có số đo hiệu năng, và một
báo cáo tự ghi là chưa đo độ trễ từ nút đến LCD. Nhóm chọn khác ở hai chỗ:

1. **Đo đạc (phần chính):** số liệu thật, có biểu đồ, thành một chương trong báo cáo.
2. **Đấu phản xạ 2 người (phần thêm nhỏ):** demo cho thấy driver biết ai nhấn trước.

## 2. Mục tiêu / Không làm / Thất bại

**Mục tiêu**
- Có số đo cho: độ trễ nút → LCD, độ dội của nút, số lần nhấn bị mất, thời điểm driver sẵn sàng.
- Mỗi biểu đồ trong báo cáo vẽ lại được từ file CSV gốc nằm trong repo.
- Hai người chơi được ngay trên 4 nút hiện có.

**Không làm**
- Không sửa driver, không mua thêm linh kiện.
- Không đo thời gian tinh thể LCD đổi màu (cần camera nhanh hoặc cảm biến quang).
- Không tính tỉ số nhiều ván, không lưu kỷ lục.

**Coi là thất bại dù "chạy được"**
- Số trong báo cáo là số minh họa, số giả lập hoặc số đo trong máy ảo.
- Báo cáo nêu con số mà không nói đo bằng cách nào và giới hạn ở đâu.

**Thay đổi so với thiết kế cũ:** thiết kế cũ ghi "Không game". Nhóm bỏ điều đó cho riêng trò đấu
phản xạ, vì nó dùng trực tiếp dấu thời gian của driver. Các mục "Không làm" khác giữ nguyên.

## 3. Các hướng đã cân nhắc

1. **Chỉ đo đạc.** Mạnh cho báo cáo và vấn đáp, nhưng demo trông vẫn như cũ.
2. **Chỉ đổi demo.** Dễ gây ấn tượng, nhưng ít nội dung cho báo cáo.
3. **Cả hai, đo đạc là chính.** ĐÃ CHỌN. Hai phần dùng chung dấu thời gian nên phần thêm nhỏ.

## 4. Đo đạc

### 4.1 Bốn phép đo

| Phép đo | Cách đo | Số mẫu |
|---|---|---|
| Độ trễ nút → LCD | `t_irq`: giờ driver ghi trong ngắt. `t_read`: chương trình nhận được sự kiện. `t_done`: ghi xong 32 ký tự ra LCD. Báo cáo cả tổng và từng đoạn | 100 lần nhấn lúc rảnh, 100 lần lúc cả 4 nhân CPU chạy hết công suất |
| Nhấn bị mất | Dùng chung lượt đo lúc CPU đầy tải: một người bấm và đếm đúng 100, so với số sự kiện trong CSV | 100 |
| Độ dội | Tạm tách driver khỏi thiết bị, đọc thẳng chân GPIO, ghi mọi lần đổi mức | 25 lần nhấn-nhả × 4 nút |
| Thời điểm sẵn sàng | Giờ của dòng `emsy_lcd: probed` trong log kernel | 5 lần khởi động mỗi kernel |

Đồng hồ là CLOCK_MONOTONIC ở cả driver lẫn chương trình nên trừ trực tiếp được.

**Dự đoán để đối chiếu:** độ trễ chỉ vài ms. Driver báo ngay ở lần chạm đầu tiên, 20 ms chống dội
nằm *sau* đó, và mỗi ký tự LCD chờ 50–100 µs. Nếu số đo lệch xa thì phải tìm lý do.

**Thời điểm sẵn sàng của module:** bình thường nhóm nạp module bằng tay nên không so được. Khi đo,
script bật một service tạm nạp module lúc khởi động, đo xong thì gỡ để demo mức Đáp ứng không đổi.

### 4.2 Các phần cần làm

- `user/lcd_lat.c`: đo độ trễ, in CSV `seq,button,irq_ns,read_ns,done_ns`.
- `user/gpio_edges.c`: ghi lần đổi mức của các chân nút qua GPIO character device của kernel.
  Tự viết thay cho `gpiomon` vì cú pháp `gpiomon` khác nhau giữa bản 1 và 2, có thể chưa được cài,
  và chương trình tự viết thì chạy thử được trong máy ảo.
- `user/latency.c`: đếm, trung bình, lớn nhất. Dùng chung cho `lcd_lat` và màn hình "Do tre".
- `scripts/sd/measure.sh`, chạy trên Pi với `idle | load | bounce | boot`. Script dừng service menu
  trước khi đo (`/dev/buttons` chỉ cho một chương trình mở) và **luôn khôi phục** service, driver và
  tải CPU khi xong, kể cả khi bấm Ctrl+C. CSV được chép vào phân vùng boot để đọc được trên Windows.
- `scripts/plot_measurements.py`: đọc CSV, tính trung vị, p99, lớn nhất và vẽ biểu đồ PNG.
- CSV thật đặt ở `docs/measurements/`, kèm ngày đo và tên kernel.

### 4.3 Màn hình "Do tre" (mục 4 trong menu)

```
NUT->LCD    n=37
TB 2.9 MAX 4.1ms
```
(Số minh họa.) Mỗi lần nhấn UP, DOWN hoặc OK: vẽ lại đủ 32 ký tự và đo lần vẽ đó, rồi cập nhật số.
BACK về menu, vào lại thì đếm từ đầu.

### 4.4 Giới hạn phải ghi trong báo cáo

- Không gồm thời gian từ lúc chạm điện đến lúc CPU vào ngắt, và thời gian tinh thể LCD đổi màu.
- Các lần dội quá sát nhau có thể bị gộp, nên số lần dội là mức tối thiểu.
- Đếm 100 lần nhấn bằng tay có thể sai; nếu lệch thì đo lại lượt đó trước khi kết luận.
- Log kernel bắt đầu sau firmware, nên thời điểm sẵn sàng không phải tính từ lúc cắm điện.

## 5. Đấu phản xạ 2 người

Thay mục "3.Phan xa" (một người). Một người chơi một mình vẫn xem được thời gian của mình.

**Luật**
- OK bắt đầu ván. Màn hình hiện "San sang...", chờ ngẫu nhiên 2–5 giây rồi hiện "BAM!".
- Người A bấm UP, người B bấm DOWN. BACK về menu.
- Bấm trước khi "BAM!" hiện xong là phạm luật và thua ngay. Cả hai cùng phạm thì ai bấm sớm hơn thua.
- Sau "BAM!", ván kết thúc khi cả hai đã bấm, hoặc 1 giây sau lần bấm đầu.
- Thắng thua so bằng **dấu thời gian trong sự kiện**, không theo thứ tự đọc được: hai nút có hai
  luồng xử lý ngắt riêng nên sự kiện có thể vào hàng đợi ngược thứ tự.
- Quá 5 giây không ai bấm thì ván hủy.

**Màn hình kết quả**
```
A thang!  214 ms      A thang!  214 ms      B som qua!
B cham hon 12 ms      B khong bam           A thang!
```
Chênh lệch dưới 10 ms hiện một số lẻ (`3.4ms`), từ 100 ms hiện bằng giây (`0.4 s`), để vừa 16 cột.
Trùng đúng từng nano giây thì hiện "Hoa!".

Luật nằm trong `user/duel.c`, không đụng phần cứng. File này thay `user/reaction.c`.

## 6. Kiểm thử

- **Unit test và property test** cho `duel.c` và `latency.c`. Tính chất chính: đảo thứ tự đọc hai sự
  kiện thì người thắng không đổi; bấm trước "BAM!" không bao giờ thắng; mọi dòng không quá 16 ký tự.
- **Máy ảo:** chơi trọn một ván bằng nút giả lập; `lcd_lat` ra đúng số dòng CSV và
  `irq <= read <= done`; `gpio_edges` ghi đủ số lần đổi mức đã tạo; tách rồi gắn lại driver không
  gây lỗi kernel. Số đo trong máy ảo chỉ để thử công cụ.
- **Script vẽ biểu đồ:** thử bằng CSV mẫu trong thư mục test, không đặt vào `docs/measurements/`.
- Cập nhật `docs/invariants.md` (tính chất P5 của trò cũ chuyển sang luật mới) và
  `docs/lab-runbook.md` (cách đo từng bước, kịch bản đấu với thầy).

## 7. Để người làm tự quyết

Tên hàm, cách chia test, màu và kiểu biểu đồ.
