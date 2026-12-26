# Xưởng firmware cho máy Metalio E-Ink

Ứng dụng Windows miễn phí, giao diện tiếng Việt, để **thay phần mềm cho máy đọc sách Metalio E-Ink 4 Plus** mà không cần biết lập trình: chạy thử trên máy tính trước, sao lưu máy, cài vào máy, và đưa máy về như cũ khi cần.

Tác giả: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn) · [English below](#english)

## Tải về

Chọn **một** trong hai tệp. Hai bản có cùng tính năng, và đều kèm sẵn firmware tiếng Việt EDT-OS 1.10.1.

| Bạn muốn | Tải tệp này |
| :--- | :--- |
| **Mở là dùng, không cần cài** | [**XuongFirmware-1.4.0-portable.exe**](https://github.com/gabeohp91/xuong-firmware-metalio/releases/download/v1.4.0/XuongFirmware-1.4.0-portable.exe) |
| **Cài vào máy**, có lối tắt trong menu Start | [**XuongFirmware-1.4.0-setup.exe**](https://github.com/gabeohp91/xuong-firmware-metalio/releases/download/v1.4.0/XuongFirmware-1.4.0-setup.exe) |

[Mọi bản đã phát hành](https://github.com/gabeohp91/xuong-firmware-metalio/releases)

**[Xem video giới thiệu và cách dùng](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest/download/XuongFirmware_gioi_thieu.mp4)** (72 giây). Các bước cắm máy được quay với máy mô phỏng. Nhạc: "Fate and Fortune" của [Scott Buckley](https://www.scottbuckley.com.au), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), đã cắt ngắn.

![Xưởng firmware, phần Giả lập](huong-dan/anh/1_gia_lap.png)

## Máy tính cần có gì?

- **Windows 10 (bản 1809) trở lên hoặc Windows 11, loại 64-bit.** Không chạy trên macOS, Linux hay điện thoại.
- **Không phải cài thêm** Python, Java, .NET hay trình điều khiển USB.
- Ứng dụng hiện cửa sổ bằng **WebView2** của Microsoft. Windows 11 có sẵn, phần lớn máy Windows 10 cũng có. Nếu máy bạn thiếu: bộ cài tự tải về giúp; bản chạy thẳng thì báo và mở trang tải của Microsoft.
- Chỉ lúc nối với máy đọc sách mới cần **cáp USB-C truyền được dữ liệu**. Nhiều cáp chỉ sạc được, không dùng được.
- **Không cần mạng.** Ứng dụng không gửi dữ liệu của bạn ra ngoài. Chỉ khi bạn bấm Kiểm tra cập nhật (hoặc bật tự kiểm tra), bấm liên kết trong Giới thiệu, hay tự mở thời tiết, Wi-Fi trên máy ảo thì mới có kết nối.

## Máy đọc sách nào dùng được?

| Máy | Tình trạng |
| :--- | :--- |
| Metalio E-Ink 4 Plus (màn 4,7 inch) | Dùng được |
| Metalio E-Ink 4 (màn 3,97 inch) và máy khác | Chưa hỗ trợ. **Đừng cài vào** |

> [!WARNING]
> Luôn sao lưu máy trước khi cài firmware. Đây là dự án cá nhân, độc lập, không thuộc Metalio hay CloudZao. Bạn tự quyết định và tự chịu rủi ro.

## Mở ứng dụng lần đầu

**Bản chạy thẳng (portable):** tạo một thư mục riêng, ví dụ `D:\XuongFirmware`, đặt tệp vừa tải vào đó rồi nháy đúp. Ứng dụng tạo thư mục `Xuong firmware - du lieu` ngay bên cạnh để chứa mọi thứ của nó, gồm cả bản sao lưu máy. Muốn chuyển sang máy tính khác thì chép cả tệp lẫn thư mục này.

**Bản cài đặt (setup):** nháy đúp, bấm Tiếp cho tới hết. Không cần quyền quản trị.

**Windows hiện bảng xanh "Windows đã bảo vệ PC của bạn"?** Bảng này hiện vì ứng dụng chưa mua chữ ký số. Bấm **Thông tin thêm**, rồi **Vẫn chạy**. Chỉ làm vậy với tệp tải từ trang này.

**Thử ngay, chưa cần máy đọc sách:** mở ứng dụng, ở phần **Giả lập** bấm **Bật**. Một chiếc máy ảo hiện ra, dùng chuột bấm như dùng ngón tay.

## Cài firmware vào máy trong 5 bước

1. Mở **Kho firmware**, ở thẻ EDT-OS bấm **Kiểm thử**. Chờ vài phút; làm một lần cho mỗi firmware.
2. Bật máy đọc sách tới màn chính, cắm cáp vào máy tính. Góc dưới bên trái ứng dụng hiện **Máy đang cắm**.
3. Mở **Sao lưu, khôi phục**, bấm **Sao lưu máy**. Đây là đường duy nhất để trả máy về đúng như cũ, nên giữ kỹ.
4. Trở lại **Kho firmware**, bấm **Cài vào máy** trên thẻ đã kiểm thử, rồi làm theo nút màu cam.
5. Chờ báo xong mới rút cáp. Trong lúc cài, màn hình máy đọc sách đứng im là bình thường.

Lần đầu chuyển từ firmware khác sang, các cài đặt lưu trong máy sẽ mất; sách trên thẻ nhớ vẫn còn. Hướng dẫn có hình cho từng bước: [Nạp, sao lưu, khôi phục và cứu máy](huong-dan/nap-va-khoi-phuc.md).

## Từng mục trong menu

Ảnh dưới đây chụp với một máy mô phỏng nên góc dưới ghi "(GIẢ)"; cắm máy thật thì chỗ đó hiện tên cổng.

### Giả lập: dùng thử máy ngay trên máy tính

![Thả công cụ .lua vào Tệp thử, máy ảo mở ngay](huong-dan/anh/2_lua.png)

Chọn firmware ở danh sách trên cùng, bấm **Bật**. Chuột thay ngón tay: bấm, giữ, kéo để vuốt. Bốn phím bên hông và các phím dưới màn đều bấm được.

| Nút | Để làm gì |
| :--- | :--- |
| **Bật / Tắt** | Mở và tắt máy ảo |
| **Tệp thử** | Thả tệp `.bin`, `.zip` (firmware) hoặc `.lua` (công cụ, trò chơi) vào là chạy ngay. Có nút **Thử lỗi** và **Chép vào máy** cho công cụ `.lua` |
| **Thước** | Hiện lưới và khoanh vùng trên màn, để mô tả vị trí khi góp ý thiết kế |
| **Công cụ** | Chọn cách chạy **Nhanh** hoặc **Đúng chip**, đổi mức pin, thử các sự cố. **Mở thư mục thẻ nhớ ảo** để bỏ sách, truyện của bạn vào đọc thử |
| **Theo dõi** | Xem máy ảo đang làm gì, dành cho người viết firmware |

### Kho firmware: thêm, kiểm thử, cài và xoá

![Kho firmware](huong-dan/anh/5_kho.png)

Mỗi firmware là một thẻ có sẵn nút.

| Nút | Để làm gì |
| :--- | :--- |
| Ô **Thêm firmware** | Thả tệp `.bin`, `.zip` vào, hoặc bấm để chọn. Thêm nhiều tệp một lúc được |
| **Kiểm thử** | Cho firmware chạy qua 11 tình huống trên máy ảo, như rút điện, hỏng thẻ nhớ, cạn pin. Bản hỏng thì không cho cài |
| **Cài vào máy** | Hiện ra khi đã kiểm thử và không có mục hỏng |
| **Chạy thử** | Mở firmware đó trong phần Giả lập |
| **Xoá** | Bỏ khỏi kho. Lỡ tay thì bấm **Lấy lại**, hoặc mở **Đã xoá** ở cuối trang |
| **Dọn bản cũ** | Xoá nhiều bản cùng lúc |
| **Đọc máy**, **Chạy bản này** | Xem hai firmware đang nằm trong máy, và chuyển sang bản kia |

Bấm vào hình của thẻ để xem kết quả từng phép thử.

### Nạp: ghi firmware vào máy

![Nạp xong](huong-dan/anh/8_nap_xong.png)

Bấm **nút to màu cam** và làm theo lời hỏi. Ứng dụng tự nhắc việc cần làm tiếp: đọc máy, sao lưu, rồi mới nạp. Ghi xong, ứng dụng đọc lại và so từng byte. Máy có hai ngăn: bản mới vào ngăn trống, bản cũ nằm nguyên ở ngăn kia để quay về.

### Sao lưu, khôi phục: giữ lại và trả về nguyên trạng

![Sao lưu máy](huong-dan/anh/7_sao_luu.png)

**Sao lưu máy** chép toàn bộ 16 MB trong máy ra máy tính. **Khôi phục** đưa máy về đúng lúc sao lưu; phải gõ `khoi phuc` để khỏi bấm nhầm. **Mở thư mục** để chép bản sao lưu ra chỗ khác cho chắc. Tệp này có thể chứa mật khẩu Wi-Fi của bạn, đừng gửi cho ai.

### Cứu máy: khi máy không lên

![Cứu máy](huong-dan/anh/10_cuu_may.png)

Làm từ trên xuống, máy lên thì dừng. Cách đầu tiên không cần cáp: tắt máy, giữ phím **Giảm** rồi bật máy, giữ tiếp khoảng 3 giây, máy về bản trước.

### Chuẩn thiết kế

Bảng cỡ chữ, cỡ nút và giới hạn của máy, dành cho người viết firmware hoặc công cụ `.lua`. Dùng bình thường thì bỏ qua.

### Các nút ở cuối menu

| Nút | Để làm gì |
| :--- | :--- |
| **Giới thiệu** | **Kiểm tra cập nhật** và tải bản mới; tác giả, trang web, mã nguồn. Có bản mới thì nút này đổi thành "Có bản …" |
| **Tay phải / Tay trái** | Đổi bên đặt menu cho thuận tay |
| **Thu gọn** | Thu menu còn biểu tượng |
| **Máy đang cắm / Chưa cắm máy** | Cho biết ứng dụng đã nhận ra máy đọc sách chưa |

### Cập nhật ứng dụng

1. Mở **Giới thiệu**, bấm **Kiểm tra cập nhật**. Bản 1.3.0 trở về trước chưa có nút này: tải thẳng ở đầu trang.
2. Có bản mới thì bấm **Tải bản mới**, trình duyệt sẽ tải đúng loại bạn đang dùng.
3. Đóng ứng dụng. Bản portable: chuyển tệp mới vào thư mục đang chứa ứng dụng rồi mở lên. Bản cài: chạy tệp vừa tải để cài đè.

Firmware trong kho và bản sao lưu máy vẫn còn. Muốn ứng dụng tự hỏi mỗi ngày một lần thì đánh dấu **Tự kiểm tra khi mở ứng dụng**; mặc định ô này tắt.

## Thêm công cụ, trò chơi vào máy

Máy chạy EDT-OS nhận thêm công cụ và trò chơi là tệp `.lua`, không phải cài lại firmware. Trong **Giả lập** bấm **Tệp thử**, thả tệp vào để chạy thử. Trên máy đọc sách mở **Cài đặt > Kết nối > Ổ USB**, cắm cáp, rồi bấm **Chép vào máy**.

Từng bước có hình: [Đưa công cụ .lua vào máy](huong-dan/dua-cong-cu-lua-vao-may.md). Có sẵn 2048, Cờ ca rô, Dò mìn, Sudoku, Xếp số 15, Ô ăn quan, Việc cần làm trong [`cong-cu-lua`](firmware/edt-os/cong-cu-lua). Muốn tự viết hoặc nhờ AI viết: [HUONG_DAN.md](firmware/edt-os/cong-cu-lua/HUONG_DAN.md).

## Hay gặp

| Hiện tượng | Cách xử lý |
| :--- | :--- |
| Nháy đúp mà không thấy cửa sổ | Chờ khoảng 10 giây ở lần mở đầu. Nếu có bảng báo thiếu WebView2, bấm OK để tải của Microsoft |
| Bấm Bật thì hiện "Failed loading SDL3 library" | Lỗi của bản 1.3.0 trở về trước: gói tải về thiếu thư viện. Tải bản mới, đặt đè lên tệp cũ (hoặc cài đè); dữ liệu và bản sao lưu máy vẫn còn |
| Cắm cáp mà ứng dụng không thấy máy | Bật máy tới màn chính, tắt chế độ Ổ USB trên máy, đổi cáp khác, cắm thẳng vào máy tính |
| Không có nút **Cài vào máy** | Bấm **Kiểm thử** trước. Bản có mục hỏng thì không cài được |
| Đang cài thì tuột cáp | Cắm lại, làm lại đúng bước vừa rồi. Bản cũ vẫn nằm ở ngăn kia |
| Windows hỏi quyền truy cập mạng | Bản 1.1.1 trở về trước có hỏi khi bật máy ảo; bấm Huỷ vẫn dùng được. Từ 1.2.0 không còn hỏi |
| Phần mềm diệt virus cảnh báo | Ứng dụng chưa có chữ ký số nên có thể bị nghi nhầm. Mã nguồn nằm trọn trong trang này |
| Dữ liệu nằm ở đâu | Bản portable: thư mục `Xuong firmware - du lieu` cạnh tệp exe. Bản cài: `%LOCALAPPDATA%\XuongFirmware` |
| Muốn gỡ | Bản portable: xoá tệp và thư mục dữ liệu. Bản cài: gỡ trong Cài đặt của Windows. **Chép bản sao lưu máy ra chỗ khác trước** |

## Firmware đi kèm: EDT-OS 1.10.1

Firmware tiếng Việt cho E-Ink 4 Plus, cùng tác giả, không bắt buộc phải dùng. Đọc truyện tranh và sách chữ, xem ảnh dạng lưới ảnh nhỏ, nghe nhạc và sách nói, đọc sách thành tiếng Việt không cần mạng, tai nghe Bluetooth, thẻ nhanh có mã QR, lịch âm, trò chơi.

Muốn có giọng đọc và công cụ trên máy thật: tải [EDT-OS-1.10.1-the-nho.zip](https://github.com/gabeohp91/xuong-firmware-metalio/releases/download/v1.4.0/EDT-OS-1.10.1-the-nho.zip), giải nén vào gốc thẻ nhớ. Có gì mới: [CHANGELOG](firmware/edt-os/CHANGELOG.md).

## Còn hạn chế

- Chưa có chữ ký số nên Windows có thể cảnh báo.
- Mới thử cài và khôi phục thật trên một máy. EDT-OS 1.10.1 đã qua mọi phép thử trên máy ảo và đã cài lên máy đó. Phần nghe sách và đổi tiếng từ tai nghe Bluetooth về loa trong chưa được nghe thử lại trên máy thật.
- Kiểm thử đạt không có nghĩa là chắc chắn chạy tốt trên máy thật: máy ảo chưa mô phỏng Wi-Fi, Bluetooth và âm thanh.

## Dành cho người phát triển

| Thư mục | Nội dung |
| :--- | :--- |
| [`ung-dung/`](ung-dung) | Mã nguồn ứng dụng và cách dựng |
| [`firmware/edt-os/`](firmware/edt-os) | Firmware đi kèm: tệp dựng sẵn, mã nguồn, công cụ `.lua` |
| [`huong-dan/`](huong-dan) | Hướng dẫn có hình |

Ứng dụng theo giấy phép [MIT](LICENSE). EDT-OS dựa trên [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT) và FreeInk SDK (MIT); tệp firmware đã dựng có wolfSSL nên theo **GPL 3.0**, mã nguồn đầy đủ nằm trong repo. Danh sách đầy đủ: [GIAY_PHEP.md](GIAY_PHEP.md).

---

## English

Xưởng firmware ("Firmware Workshop") is a free Windows app for the **Metalio E-Ink 4 Plus** e-reader: try firmware in an emulator, back up the device, flash it, and restore it. The interface is in Vietnamese. Author: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn).

**Download one of these** (same features, both include the EDT-OS 1.10.1 firmware):

- [XuongFirmware-1.4.0-portable.exe](https://github.com/gabeohp91/xuong-firmware-metalio/releases/download/v1.4.0/XuongFirmware-1.4.0-portable.exe): no installation. Put it in its own folder; its data folder is created next to it.
- [XuongFirmware-1.4.0-setup.exe](https://github.com/gabeohp91/xuong-firmware-metalio/releases/download/v1.4.0/XuongFirmware-1.4.0-setup.exe): regular installer, no admin rights needed.

**Requirements.** 64-bit Windows 10 (1809) or later. No Python, Java, .NET or USB driver to install. The window uses Microsoft WebView2, which ships with Windows 11 and most Windows 10 PCs; the installer downloads it if missing, and the portable version points you to Microsoft's page. The files are not code-signed, so SmartScreen may warn: choose **More info**, then **Run anyway**.

**Only the 4.7-inch E-Ink 4 Plus is supported.** Do not flash the 3.97-inch E-Ink 4. Back up first. This is an independent personal project, not affiliated with Metalio or CloudZao, and you flash at your own risk.

**Flash in five steps.** (1) **Kho firmware** (Library): press **Kiểm thử** (Test) on a build. (2) Turn the device on and plug it in with a data cable. (3) **Sao lưu, khôi phục** (Backup, restore): press **Sao lưu máy** (Back up). (4) Back in the library press **Cài vào máy** (Install) and follow the orange button. (5) Unplug only when it says it is done.

**Menu.** **Giả lập**: emulator. **Kho firmware**: add, test, install and delete builds. **Nạp**: flash. **Sao lưu, khôi phục**: back up and restore. **Cứu máy**: rescue a device that will not start. **Chuẩn thiết kế**: design reference for developers.

**Updates.** **Giới thiệu** (About), then **Kiểm tra cập nhật** (Check for updates) asks GitHub for the latest version and opens the right download. Automatic checking is off by default.

**Licenses.** The app is MIT. EDT-OS is based on CrossPoint Reader (MIT); its compiled firmware contains wolfSSL and is distributed under GPL 3.0, with complete source in `firmware/edt-os/`. See [GIAY_PHEP.md](GIAY_PHEP.md).
