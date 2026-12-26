# Nhật ký thay đổi · Xưởng firmware

## 1.4.0 — 2026-12-26

### Thêm
- Giới thiệu có nút Kiểm tra cập nhật: hỏi GitHub số bản mới nhất, hiện có gì mới và tải đúng loại đang dùng (portable hoặc bộ cài).
- Bật được "Tự kiểm tra khi mở ứng dụng", mỗi ngày một lần. Mặc định tắt, nên không bấm thì ứng dụng không nối mạng.

### Sửa
- Bấm Bật ở Giả lập, hay thử công cụ `.lua`, thì hiện "Failed loading SDL3 library" và màn máy ảo để trống. Bản tải về thiếu hai thư viện của máy ảo. Kiểm thử, sao lưu và cài vào máy không bị ảnh hưởng.
- EDT-OS cũ còn trong kho từ các bản trước cũng bật lại được.

## 1.3.0 — 2026-12-26

### Thêm
- Đổi tệp có nút Đánh giá: xem những tệp đang nằm trên thẻ, chỉ ra tệp nặng quá mức máy cần, tệp máy chưa đọc được, tệp hỏng.
- Làm nhẹ ngay trên thẻ: ảnh, truyện và hình trong sách được đưa về cỡ vừa với màn. Bản gốc luôn được chép về máy tính trước, và chỗ đang đọc vẫn còn.
- Xem thử trước và sau, đúng như hình sẽ hiện trên màn máy.
- Chọn số mức xám 16, 8, 4 hoặc 2, độ phân giải và tương phản. Áp dụng cho cả tệp mới thả vào.
- Mục đã khoá bằng PIN và Thẻ nhanh không bị đọc hay chép ra ngoài.
- Năm mục trên nằm trong Đổi tệp, phần chỉ hiện khi máy có bộ công cụ đi cùng; hai tệp exe tải về không có.

### Thay đổi
- Ảnh lẻ thả vào được đưa về vừa kín màn, nhẹ hơn trước nhiều lần. Muốn phóng to còn nét thì chọn độ phân giải 2 lần.

### Sửa
- Vừa mở ứng dụng mà bấm sang phần khác thì bị đưa về Giả lập.
- Lần mở đầu tiên, danh sách ở Giả lập chưa ghi tên EDT-OS.
- Danh sách việc ở màn Đổi tệp có lúc hiện lại tình trạng cũ khi máy tính đang bận.

## 1.2.0 — 2026-12-25

### Thêm
- Bản chạy thẳng `XuongFirmware-1.2.0-portable.exe`: một tệp, mở là dùng, không cần cài. Dữ liệu nằm trong thư mục `Xuong firmware - du lieu` cạnh tệp đó.
- Máy thiếu WebView2 của Microsoft thì ứng dụng báo rõ và mở trang tải, thay vì im lặng không lên.
- Kho firmware, thay cho Kiểm thử: thêm, kiểm thử, cài vào máy và xoá firmware ở cùng một màn.
- Hai ngăn trong máy hiện ngay đầu màn: bản đang chạy và bản để quay về, có nút Chạy bản này.
- Mỗi firmware là một thẻ có ảnh màn hình, tình trạng kiểm thử và các nút Kiểm thử, Cài vào máy, Chạy thử, Xoá.
- Thêm nhiều tệp `.bin`, `.zip` một lúc.
- Mục Đã xoá: lấy lại được từng bản, hoặc xoá hẳn. Vừa xoá xong thì có nút Lấy lại ngay ở dòng báo.
- Xoá được firmware ngay trong ngăn Tệp thử của Giả lập.

### Thay đổi
- Phần Đổi tệp chỉ hiện khi máy có bộ công cụ đi cùng.
- Danh sách chọn ở Giả lập ghi tên và số bản, ví dụ `EDT-OS 1.7.1 (Bản tốt 20)`.

### Sửa
- Lấy lại một firmware thì kết quả kiểm thử cũ vẫn còn.
- Bật máy ảo không còn làm Windows hỏi quyền truy cập mạng. Ứng dụng chỉ dùng kết nối trong nội bộ máy tính.
- Máy đang chạy EDT-OS bản cũ thì hiện đúng tên EDT-OS, dù bản đó không có trong kho.
- Thả công cụ `.lua` khi máy tính đang bận thì công cụ vẫn tự mở, không còn dừng ở màn chính.
- Công cụ thử được cất vào `CaiThem/CongCu` trên thẻ của máy ảo, đúng chỗ EDT-OS 1.7.0 dùng; bản cũ hơn vẫn dùng `CongCu`.

## 1.1.2 — 2026-12-25

### Sửa
- Đổi tệp và Chép vào máy xếp theo thư mục mới của EDT-OS 1.7.0: nhạc vào `Nghe/Nhac`, sách nói vào `Nghe/SachNoi`, phim vào `Nghe/Phim`, công cụ `.lua`, phông chữ, từ điển vào `CaiThem`. Thẻ của bản cũ thì công cụ vẫn vào `CongCu`.

## 1.1.1 — 2026-12-25

### Sửa
- Giới thiệu và bộ cài ghi rõ: ứng dụng dành cho máy Metalio E-Ink, hiện hỗ trợ bản 4 Plus, EDT-OS là firmware đi kèm. Nút Mã nguồn mở đúng trang mới.

## 1.1.0 — 2026-12-25

### Thêm
- Dọn bản cũ, ở Kiểm thử và ở ngăn Tệp thử: chọn nhiều bản một lúc, bản mới nhất luôn được giữ, bản đang nằm trong máy được đánh dấu. Bản bị bỏ vào thư mục `_Delete`; có nút xoá hẳn riêng.
- Chép vào máy: đưa thẳng công cụ `.lua` vào thẻ nhớ của máy thật khi máy đang mở ổ USB, hoặc khi thẻ cắm qua đầu đọc.
- Giới thiệu: tác giả, trang của tác giả, mã nguồn.
- Bộ cài kèm sẵn EDT-OS và các công cụ mẫu.

## 1.0.0 — 2026-12-24

Bản đầu tiên chạy bằng một tệp `Xuong firmware.exe`, thay cho bản mở bằng trình duyệt.

### Thêm
- Năm phần theo đúng việc: Giả lập, Kiểm thử, Nạp, Sao lưu và khôi phục, Cứu máy. Thêm Đổi tệp và Chuẩn thiết kế.
- Tệp thử trong Giả lập: thả firmware (`.bin`, `.zip`) hoặc công cụ `.lua` vào là cất và chạy ngay. Tự chọn thư mục cất; sửa tệp `.lua` là máy ảo tự nạp lại.
- Thử lỗi công cụ `.lua` tự động: 48 lượt bấm trên máy ảo riêng, báo dòng mã bị lỗi, công cụ tự vẽ lại hoài và công cụ không phản hồi.

### Thay đổi
- Mở Xưởng không cần Node hay Python nữa. Riêng Đổi tệp vẫn dùng bộ công cụ trong thư mục dự án.
