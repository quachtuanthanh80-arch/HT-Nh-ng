# Số đo trên mạch thật

**Hiện chưa có số liệu nào.** Thư mục này chỉ chứa số đo thật từ Pi của nhóm. Số giả lập để thử chương trình nằm ở `test/fixtures/measurements/` và không được đưa vào báo cáo.

Cách đo: [phần 6 của hướng dẫn chạy trên Pi](../lab-runbook.md#6-đo-đạc-cho-báo-cáo). Chép các file CSV vào đây rồi chạy:

```sh
python3 scripts/plot_measurements.py docs/measurements
```

## Các file

| File | Nội dung |
|---|---|
| `idle-*.csv`, `load-*.csv` | Mỗi dòng là một lần nhấn: lúc ngắt xảy ra, lúc chương trình đọc được, lúc ghi xong ra LCD (ns) |
| `bounce-*.csv` | Mỗi dòng là một lần chân nút đổi mức; mức 0 là đang nhấn |
| `boot.csv` | Mỗi dòng là một lần khởi động: kernel, mã lần khởi động, thời điểm driver sẵn sàng (giây) |
| `summary.md`, `*.png` | Bảng và biểu đồ, do script tạo ra |

Nếu có nhiều file cùng loại, độ trễ và độ dội được tính gộp. Lượt đo nào bấm hoặc đếm sai thì xóa file đó trước khi vẽ.

## Cách đọc

- **Độ trễ** đo từ lúc driver vào ngắt cứng đến khi `write()` gửi xong 32 ký tự ra LCD. Khoảng này gồm hai phần: từ nút đến chương trình, và từ chương trình đến LCD.
- **p99**: 99% số lần nhấn nhanh hơn hoặc bằng giá trị này. Với 100 mẫu, nó gần như là lần chậm nhất, nên đừng rút kết luận mạnh từ riêng con số này.
- **Độ dội** đo từ lần đổi mức đầu đến lần đổi mức cuối của một lần nhấn hoặc nhả. Driver bỏ qua 20 ms sau lần đổi mức đầu, nên cột "Lâu hơn 20 ms" bằng 0 nghĩa là cửa sổ này đủ dài cho các nút của nhóm.

## Giới hạn phải ghi trong báo cáo

- Độ trễ không gồm thời gian từ lúc tiếp điểm chạm nhau đến lúc CPU vào ngắt, và thời gian tinh thể lỏng đổi màu.
- Các lần dội quá sát nhau có thể bị kernel gộp, nên số lần dội là mức tối thiểu.
- Số lần nhấn do người đếm nên có thể sai. Nếu lệch thì đo lại trước khi kết luận.
- Đồng hồ của log kernel bắt đầu sau firmware, nên thời điểm sẵn sàng không tính từ lúc cắm điện.
- Module được nạp bằng một service riêng, chạy sớm trong quá trình khởi động. Kết quả so sánh hai cách build trong điều kiện đó, không phải so với việc gõ `insmod` bằng tay.
