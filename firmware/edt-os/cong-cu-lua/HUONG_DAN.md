# Tự làm công cụ, trò chơi cho Kính giấy

Mỗi công cụ là một tệp chữ đuôi `.lua`. Chép vào thư mục `CaiThem\CongCu` trên thẻ nhớ (hoặc gửi qua Nhận tệp), mở lại phần Công cụ là thấy. Muốn AI viết giúp thì đưa nguyên tệp này kèm một tệp mẫu trong thư mục.

Công cụ chỉ vẽ lên màn, nhận bấm và cất dữ liệu của riêng nó. Nó không đọc được thẻ nhớ, mạng hay cài đặt của máy. Công cụ bị lỗi thì máy hiện dòng lỗi, không treo.

## Tệp ngắn nhất

```lua
-- ten: Đếm
-- phu: Bấm để đếm
-- hinh: cong
local n = may.doc("n", 0)
function ve()
  may.chu(0, 420, n, {co = 200, dam = true, canh = "giua", rong = may.rong})
  may.nut(40, 1060, 604, 112, function() n = n + 1; may.luu("n", n) end, {chu = "Thêm một", den = true})
end
```

Bốn dòng khai báo ở đầu tệp: `ten` (tên hiện trên ô), `phu` (dòng nhỏ, nên dưới 12 chữ cái), `hinh` (tên biểu tượng), `nhom: tro choi` nếu muốn nằm trong mục Trò chơi. Khai báo phải nằm trong 600 byte đầu.

## Hàm máy sẽ gọi

| Hàm | Khi nào |
| :--- | :--- |
| `ve()` | Vẽ lại cả màn. Bắt buộc có. Nút chỉ được khai ở đây |
| `phim(p, giu)` | Bấm phím Trước, Sau: `p` là `"truoc"` hoặc `"sau"`. Trả `false` nếu không cần vẽ lại |
| `vuot(huong)` | `"trai"`, `"phai"`, `"len"`, `"xuong"`. Trả `false` nếu không cần vẽ lại |

Bấm nút xong máy tự gọi `ve()`. Đặt `toanman = true` thì máy không vẽ thanh trên và nút lùi; khi đó công cụ phải tự có nút gọi `may.lui()`.

## Bảng `may`

Màn rộng `may.rong` = 684, cao `may.cao` = 1216 điểm. Khi có thanh trên thì vẽ từ y = 206 trở xuống. Màu từ 0 (đen) đến 255 (trắng). `may.taytrai` là `true` khi người dùng chọn tay trái.

| Lệnh | Việc |
| :--- | :--- |
| `may.chu(x, y, chữ, {co, dam, mau, canh, rong, dong})` | Một dòng chữ. `canh`: `"giua"`, `"phai"`, tính trong bề rộng `rong`; quá `rong` thì cắt. Trả bề rộng |
| `may.chunhieu(x, y, chữ, {co, rong, dong, toida, canh, mau, dam})` | Chữ nhiều dòng, `toida` là số dòng nhiều nhất |
| `may.rongchu(chữ, {co, dam})` | Đo bề rộng |
| `may.o(x, y, w, h, {nen, vien, mauvien, bo})` | Ô chữ nhật, `bo` là góc tròn |
| `may.doan(x1, y1, x2, y2, dày, màu)` | Đoạn thẳng |
| `may.tron(x, y, bán kính, {nen, vien, mauvien})` | Hình tròn |
| `may.hinh(tên, x, y, cỡ, màu)` | Biểu tượng có sẵn của máy |
| `may.qr(x, y, cạnh, chữ)` | Mã QR |
| `may.nut(x, y, w, h, hàm, {chu, hinh, den, co, giu})` | Nút. Không có `chu`, `hinh` thì chỉ là vùng bấm. `giu` là hàm khi giữ ngón tay |
| `may.velai(sach)` | Vẽ lại; `true` thì quét sạch bóng mờ |
| `may.bao(chữ)` | Dòng báo ngắn |
| `may.hoi(tiêu đề, nội dung, chữ trên nút, hàm)` | Hộp hỏi. Không có hàm thì chỉ để đọc |
| `may.go(tiêu đề, chữ sẵn, hàm(chữ))` | Bàn phím tiếng Việt |
| `may.chon(tiêu đề, {danh sách}, hàm(số thứ tự), đang chọn)` | Chọn một trong danh sách |
| `may.luu(tên, giá trị)`, `may.doc(tên, mặc định)` | Cất và lấy số, chữ, đúng sai. Tổng tối đa 64 KB |
| `may.ghim(chữ)` | Dòng chữ được phép hiện ở màn chờ, nhiều dòng cách nhau bằng xuống dòng. Chỉ hiện khi người dùng chọn Ghim ra màn chờ trong menu của công cụ. Gọi lại mỗi khi nội dung đổi; chữ rỗng là bỏ |
| `may.ngay()` | `{ngay, thang, nam, gio, phut, thu}`, hoặc `nil` khi máy chưa có giờ |
| `may.amlich(ngày, tháng, năm)` | Trả ngày âm, tháng âm |
| `may.tich()` | Mili giây từ lúc mở máy |
| `may.hen(ms, hàm)` | Gọi một lần sau ít nhất 200 ms. Mỗi lúc một hẹn |
| `may.lui()` | Đóng công cụ |

Có sẵn `string`, `table`, `math`, `utf8` của Lua 5.4. Không có `os`, `io`, `require`.

## Giới hạn và cách làm hợp màn e-ink

- Mỗi lần máy gọi công cụ, mã được chạy tối đa 4 giây và dùng tối đa 3 MB bộ nhớ.
- Màn đổi hình chậm: đừng làm hoạt cảnh, đếm giây hay thanh kéo. Mỗi lần bấm đổi hình một lần.
- Nút từ 105 điểm (khoảng 9 mm), chữ từ 30.
- Hợp nhất là việc theo lượt: cờ, giải đố, danh sách, máy tính, tra cứu.

## Thử trước khi chép

Chép tệp vào `2_process\the_kg\CaiThem\CongCu` rồi mở `CHAY_SIMULATOR.cmd`.
