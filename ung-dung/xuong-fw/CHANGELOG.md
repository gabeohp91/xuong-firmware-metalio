# Nhật ký thay đổi · Xưởng firmware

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
