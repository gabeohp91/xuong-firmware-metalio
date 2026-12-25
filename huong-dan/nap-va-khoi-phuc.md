# Nạp, sao lưu, khôi phục và cứu máy

Chỉ dùng cho Metalio E-Ink 4 Plus. Cần cáp USB-C có truyền dữ liệu, pin còn trên 30%.

## Nạp EDT-OS

1. **Kiểm thử.** Mở **Kho firmware**, ở thẻ EDT-OS bấm **Kiểm thử**. Máy ảo chạy thử những tình huống như rút điện, hỏng thẻ nhớ, hỏng cảm ứng, cạn pin. Mất vài phút, chỉ phải làm một lần cho mỗi bản.

   ![Kết quả kiểm thử](anh/6_kiem_xong.png)

2. **Cắm máy.** Góc dưới bên trái đổi thành **Máy đang cắm**. Không thấy thì bấm phím Nguồn cho máy thức, đổi cáp, hoặc cắm thẳng vào máy tính, không qua bộ chia.

3. **Sao lưu.** Mở phần Sao lưu, khôi phục, bấm **Sao lưu máy**. Ứng dụng chép toàn bộ 16 MB trong máy ra máy tính. Đây là đường duy nhất để trả máy về đúng như cũ, nên giữ thêm một bản ở chỗ khác. Tệp có thể chứa mật khẩu Wi-Fi: đừng gửi cho ai.

   ![Sao lưu xong](anh/7_sao_luu.png)

4. **Nạp.** Trở lại **Kho firmware**, bấm **Cài vào máy** trên thẻ vừa kiểm thử. Ứng dụng mở phần Nạp; bấm nút to màu cam và làm theo lời hỏi.

   ![Nạp xong](anh/8_nap_xong.png)

Trong lúc làm, màn hình của máy đứng im. Đừng rút cáp. Lỡ đứt giữa chừng thì cắm lại và bấm lại lệnh vừa rồi.

**Lần đầu**, từ firmware khác sang: ứng dụng ghi trọn 16 MB, cài đặt lưu trong máy sẽ mất. Sách trên thẻ nhớ không đổi. **Các lần sau**, bản mới vào ngăn trống, bản đang chạy giữ nguyên. Bản mới sập lúc khởi động thì máy tự về bản cũ.

## Khôi phục

Mở phần Sao lưu, khôi phục, chọn bản sao lưu, bấm **Khôi phục**, gõ `khoi phuc`. Ứng dụng chỉ nhận bản sao lưu còn nguyên vẹn và đúng của máy đang cắm.

![Khôi phục xong](anh/9_khoi_phuc.png)

## Máy không lên

Mở phần **Cứu máy** và làm từ trên xuống, máy lên thì dừng.

1. **Không cần cáp:** tắt máy, giữ phím Giảm rồi bật máy, giữ tiếp 3 giây. Máy về bản trước.
2. **Đưa máy vào chế độ nạp:** giữ phím Nguồn 8 giây cho tắt hẳn; giữ phím Menu, bấm phím Nguồn khoảng 2 giây, thả cả hai. Màn hình không đổi gì là đúng.
3. Trong ứng dụng: Khởi động lại, rồi Về bản trước, rồi Khôi phục.

![Phần Cứu máy](anh/10_cuu_may.png)

## Dọn bản cũ

Trong **Kho firmware**, bấm **Xoá** trên từng thẻ, hoặc **Dọn bản cũ** để xoá nhiều bản một lúc. Bản mới nhất không xoá được, bản sao lưu máy không bị đụng tới. Bản bỏ đi nằm trong mục **Đã xoá** ở cuối trang: bấm **Lấy lại** để dùng tiếp, bấm **Xoá hẳn** thì mới mất.

## Tệp để nạp bằng công cụ khác

[`firmware/edt-os/edt-os-1.10.1`](../firmware/edt-os/edt-os-1.10.1) có bốn tệp, ghi vào các địa chỉ: `bootloader.bin` 0x2000, `partitions.bin` 0x8000, `boot_app0.bin` 0xE000, `firmware.bin` 0x10000. Nên dùng ứng dụng, vì ứng dụng có sao lưu, kiểm thử và đối chiếu.
