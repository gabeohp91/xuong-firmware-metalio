# Đưa công cụ .lua vào máy qua ứng dụng

Công cụ và trò chơi của EDT-OS là tệp chữ đuôi `.lua`. Đưa vào máy chỉ là chép một tệp, không phải nạp lại firmware.

Repo có sẵn bảy tệp trong [`firmware/edt-os/cong-cu-lua`](../firmware/edt-os/cong-cu-lua): 2048, Cờ ca rô, Dò mìn, Sudoku, Xếp số 15, Ô ăn quan, Việc cần làm. Bấm vào tệp, rồi bấm nút tải về của GitHub.

## Bước 1. Chạy thử trên máy ảo

Mở ứng dụng, ở phần **Giả lập** bấm **Tệp thử**, rồi thả tệp `.lua` vào ô nhận. Thả thẳng lên hình máy cũng được. Ứng dụng tự bật máy ảo và mở công cụ.

![Thả tệp .lua vào, công cụ mở ngay](anh/2_lua.png)

Đang sửa tệp trong trình soạn thảo thì cứ lưu lại: máy ảo tự nạp bản mới.

## Bước 2. Thử lỗi

Bấm **Thử lỗi** ở dòng của công cụ. Ứng dụng mở một máy ảo riêng, bấm, vuốt và nhấn phím ngẫu nhiên khoảng 30 giây. Có lỗi thì nó ghi rõ dòng nào sai.

![Kết quả thử lỗi](anh/3_thu_loi.png)

## Bước 3. Chép vào máy thật

1. Trên máy đọc sách, mở **Cài đặt > Kết nối > Ổ USB**.
2. Cắm cáp USB-C. Windows hiện thêm một ổ đĩa, đó là thẻ nhớ của máy.
3. Trong ứng dụng, bấm **Chép vào máy**. Ứng dụng chép xong thì đọc lại để chắc tệp nguyên vẹn.
4. Rút ổ an toàn, bấm **Home** trên máy, mở **Công cụ**. Công cụ mới nằm ở đó.

![Đã chép vào máy](anh/4_chep_vao_may.png)

Trùng tên với công cụ đã có thì bản mới thay bản cũ, dữ liệu của công cụ vẫn còn.

## Không dùng ứng dụng

Chép tệp `.lua` vào thư mục `CaiThem/CongCu` trên thẻ nhớ (EDT-OS trước 1.7.0 thì là `CongCu` ở gốc thẻ), bằng đầu đọc thẻ hay chế độ Ổ USB đều được.

## Tự viết công cụ

Đọc [firmware/edt-os/cong-cu-lua/HUONG_DAN.md](../firmware/edt-os/cong-cu-lua/HUONG_DAN.md). Muốn nhờ AI viết thì gửi cho AI tệp đó, kèm một tệp `.lua` mẫu và mô tả bạn cần gì. Thả kết quả vào ứng dụng để thử.

Công cụ chỉ vẽ lên màn, nhận bấm và cất dữ liệu của riêng nó. Nó không đọc được thẻ nhớ, mạng hay cài đặt của máy, nên thử tệp của người khác không làm lộ dữ liệu của bạn.

## Hay gặp

| Hiện tượng | Cách xử lý |
| :--- | :--- |
| Ứng dụng báo chưa thấy thẻ | Máy chưa bật Ổ USB, hoặc cáp chỉ sạc mà không truyền dữ liệu |
| Không thấy công cụ trên máy | Rút ổ an toàn rồi bấm Home, để máy đọc lại thẻ |
| Máy hiện một dòng lỗi khi mở | Tệp có lỗi. Chạy Thử lỗi trong ứng dụng để biết dòng nào |
