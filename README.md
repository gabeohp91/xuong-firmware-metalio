# EDT-OS và Xưởng firmware cho Metalio E-Ink 4 Plus

Firmware tiếng Việt cho máy đọc sách Metalio E-Ink 4 Plus, và ứng dụng Windows để chạy thử, kiểm, nạp, sao lưu, khôi phục và cứu máy.

Tác giả: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn) · [English below](#english)

[**Tải bộ cài cho Windows**](https://github.com/gabeohp91/edt-os/releases/latest) · [Xem video hướng dẫn](https://github.com/gabeohp91/edt-os/releases/latest/download/EDT-OS_huong_dan.mp4) · [Đưa công cụ .lua vào máy](huong-dan/dua-cong-cu-lua-vao-may.md)

![Giả lập EDT-OS trong Xưởng firmware](huong-dan/anh/1_gia_lap.png)

> [!WARNING]
> Chỉ dùng cho **Metalio E-Ink 4 Plus** (màn 4,7 inch, chip ESP32-S31). Đừng nạp vào E-Ink 4 bản 3,97 inch hay máy khác. Sao lưu máy trước khi nạp. Đây là dự án cá nhân, độc lập, không thuộc Metalio hay CloudZao; nạp firmware là do bạn tự quyết định và tự chịu rủi ro.

## Có gì trong repo

| Thư mục | Nội dung |
| :--- | :--- |
| [`firmware/`](firmware) | EDT-OS: tệp đã dựng sẵn (`edt-os-1.5.0`), mã nguồn đầy đủ, bảy công cụ và trò chơi `.lua` |
| [`ung-dung/`](ung-dung) | Xưởng firmware: mã nguồn ứng dụng Windows |
| [`huong-dan/`](huong-dan) | Nạp và khôi phục, đưa công cụ `.lua` vào máy, tự viết công cụ |

## Bắt đầu trong năm phút

1. Tải `XuongFirmware-1.1.0-setup.exe` ở [trang phát hành](https://github.com/gabeohp91/edt-os/releases/latest) và cài. Bộ cài chưa ký số nên Windows có thể cảnh báo: bấm **Thông tin thêm**, rồi **Vẫn chạy**.
2. Mở ứng dụng, bấm **Bật** ở phần Giả lập. Bạn dùng thử được EDT-OS ngay trên máy tính, chưa cần máy thật.
3. Muốn nạp vào máy: làm theo [Nạp, sao lưu và khôi phục](huong-dan/nap-va-khoi-phuc.md).
4. Tải `EDT-OS-1.5.0-the-nho.zip`, giải nén vào gốc thẻ nhớ để có giọng đọc tiếng Việt và các công cụ.

Cần Windows 10 (1809) trở lên, bản 64-bit.

## Đưa công cụ .lua vào máy qua ứng dụng

Công cụ và trò chơi của EDT-OS là tệp chữ đuôi `.lua`. Không phải nạp lại firmware.

1. Phần **Giả lập**, bấm **Tệp thử**, thả tệp `.lua` vào. Công cụ mở ngay trên máy ảo.
2. Bấm **Thử lỗi**. Ứng dụng tự bấm khắp màn khoảng 30 giây, rồi báo đạt hoặc chỉ ra dòng sai.
3. Trên máy thật: **Cài đặt > Kết nối > Ổ USB**, cắm cáp.
4. Bấm **Chép vào máy**. Rút ổ an toàn, bấm Home, mở **Công cụ** là thấy.

![Thả tệp .lua, chạy trên máy ảo](huong-dan/anh/2_lua.png)

Hướng dẫn từng bước có hình: [huong-dan/dua-cong-cu-lua-vao-may.md](huong-dan/dua-cong-cu-lua-vao-may.md). Tự viết công cụ, hoặc nhờ AI viết: [firmware/cong-cu-lua/HUONG_DAN.md](firmware/cong-cu-lua/HUONG_DAN.md).

## EDT-OS làm được gì

- **Đọc truyện tranh**: CBZ, thư mục ảnh, PDF; tủ sách có bìa, nhớ chỗ đọc.
- **Đọc chữ**: EPUB, TXT, DOCX, PDF; đổi phông, cỡ chữ; bảng mã tiếng Việt cũ.
- **Nghe**: MP3, và đọc sách thành tiếng bằng giọng Việt chạy ngay trong máy, không cần mạng.
- **Công cụ**: thẻ nhanh có mã QR, danh thiếp, lịch âm, máy tính, từ điển, việc cần làm, trò chơi hợp với giấy điện tử.
- **Riêng tư**: khoá bằng mã PIN theo tệp hoặc thư mục.
- Mỗi phím một vai ở mọi màn, dùng được cả tay trái.

## Vì sao khó làm hỏng máy

- Firmware nào cũng phải qua phần Kiểm thử trên máy ảo mới nạp được.
- Phải có bản sao lưu nguyên vẹn của đúng máy đó thì ứng dụng mới ghi trọn máy.
- Lần sau nạp bản mới thì ghi vào ngăn trống, bản đang chạy giữ nguyên. Bản mới sập lúc khởi động thì máy tự về bản cũ.
- Ghi xong, ứng dụng đọc lại và so từng byte rồi mới cho máy khởi động.
- Máy không lên thì có phần Cứu máy, làm từng bước.

Đã nạp và khôi phục thật trên một máy, ngày 25/12/2026. Các đời mạch khác nhau có thể chạy khác: hãy sao lưu trước.

## Chưa làm được

- Bộ cài chưa ký số.
- Phần Đổi tệp (đổi phim, sách nói) cần bộ công cụ riêng, bộ cài này chưa có. Sách, truyện, nhạc thông thường chép thẳng vào thẻ là đọc được.
- Thẻ nhớ không có bảng phân vùng thì EDT-OS 1.5.0 chưa đọc được. Định dạng lại thẻ thành exFAT hoặc FAT32 trên Windows là được.

## Giấy phép

Mã của tác giả theo MIT. EDT-OS dựa trên [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT) và FreeInk SDK (MIT). Tệp firmware đã dựng có chứa wolfSSL nên theo **GPL 3.0**; mã nguồn đầy đủ nằm trong [`firmware/`](firmware). Danh sách đầy đủ: [GIAY_PHEP.md](GIAY_PHEP.md).

---

## English

EDT-OS is a Vietnamese-first firmware for the Metalio E-Ink 4 Plus e-reader. Xưởng firmware ("Firmware Workshop") is a Windows app to emulate, test, flash, back up, restore and rescue the device.

Author: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn)

**For the Metalio E-Ink 4 Plus only** (4.7-inch panel, ESP32-S31). Do not flash it to the 3.97-inch E-Ink 4. Back up first. This is an independent personal project, not affiliated with Metalio or CloudZao, and you flash at your own risk. The interface is in Vietnamese.

| Folder | Contents |
| :--- | :--- |
| `firmware/` | EDT-OS: prebuilt files, complete source, seven `.lua` tools and games |
| `ung-dung/` | Source of the Windows app |
| `huong-dan/` | Guides (Vietnamese) |

**Quick start.** Install `XuongFirmware-1.1.0-setup.exe` from [Releases](https://github.com/gabeohp91/edt-os/releases/latest) (not code-signed, so SmartScreen may warn), open it and press **Bật** (Start) to try EDT-OS in the emulator. To flash: run **Kiểm thử** (Test) on the build, plug the device in, then follow the main button under **Nạp** (Flash). It asks for a backup first.

**Add a .lua tool.** Under **Giả lập** (Emulator) press **Tệp thử** (Test files) and drop the file in; it opens in the emulator at once. **Thử lỗi** (Find errors) taps around for about 30 seconds and names the failing line, if any. On the device open **Cài đặt > Kết nối > Ổ USB** (Settings > Connections > USB drive), then press **Chép vào máy** (Copy to device).

**Safety.** Builds must pass emulator tests before flashing. Updates go to the unused slot, so the running version stays available. Every write is read back and compared byte by byte before the device is restarted.

**Licenses.** The author's code is MIT. EDT-OS is based on CrossPoint Reader (MIT). The compiled firmware contains wolfSSL and is therefore distributed under GPL 3.0, with complete source in `firmware/`. See [GIAY_PHEP.md](GIAY_PHEP.md).
