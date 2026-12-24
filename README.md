# Xưởng firmware cho máy Metalio E-Ink

Ứng dụng Windows để chạy thử, kiểm, nạp, sao lưu, khôi phục và cứu máy đọc sách Metalio E-Ink. Miễn phí, giao diện tiếng Việt, không cần dòng lệnh.

Tác giả: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn) · [English below](#english)

[**Tải bộ cài cho Windows**](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest) · [Xem video hướng dẫn](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest/download/XuongFirmware_huong_dan.mp4) · [Đưa công cụ .lua vào máy](huong-dan/dua-cong-cu-lua-vao-may.md)

![Xưởng firmware, phần Giả lập](huong-dan/anh/1_gia_lap.png)

## Máy được hỗ trợ

| Máy | Tình trạng |
| :--- | :--- |
| Metalio E-Ink 4 Plus (4,7 inch, chip ESP32-S31) | Dùng được |
| Metalio E-Ink 4 (3,97 inch) và máy khác | Chưa hỗ trợ. **Đừng nạp** |

> [!WARNING]
> Sao lưu máy trước khi nạp. Đây là dự án cá nhân, độc lập, không thuộc Metalio hay CloudZao; nạp firmware là do bạn tự quyết định và tự chịu rủi ro.

## Ứng dụng làm được gì

| Phần | Việc |
| :--- | :--- |
| **Giả lập** | Chạy firmware trên máy tính như máy thật, có đủ màn cảm ứng và phím. Thả firmware hoặc công cụ `.lua` vào là chạy |
| **Kiểm thử** | Thử firmware với các tình huống như rút điện, hỏng thẻ nhớ, hỏng cảm ứng, cạn pin. Bản hỏng thì không cho nạp |
| **Nạp** | Ghi firmware qua cáp USB, đọc lại và so từng byte |
| **Sao lưu, khôi phục** | Chép trọn 16 MB trong máy ra máy tính, trả lại đúng như cũ khi cần |
| **Cứu máy** | Từng bước đưa máy không lên trở lại |

Dùng được với firmware khác cho cùng máy, không riêng bản đi kèm: thả tệp `.bin` hoặc `.zip` vào phần Kiểm thử.

![Khôi phục xong, đọc lại đúng từng byte](huong-dan/anh/9_khoi_phuc.png)

## Bắt đầu

1. Tải `XuongFirmware-1.1.1-setup.exe` ở [trang phát hành](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest) và cài. Bộ cài chưa ký số nên Windows có thể cảnh báo: bấm **Thông tin thêm**, rồi **Vẫn chạy**.
2. Mở ứng dụng, bấm **Bật** ở phần Giả lập. Chưa có máy thật vẫn dùng thử được.
3. Muốn nạp vào máy: làm theo [Nạp, sao lưu và khôi phục](huong-dan/nap-va-khoi-phuc.md).

Cần Windows 10 (1809) trở lên, bản 64-bit.

## Đưa công cụ .lua vào máy qua ứng dụng

Máy chạy EDT-OS thêm được công cụ và trò chơi viết bằng `.lua`, không phải nạp lại firmware.

1. Phần **Giả lập**, bấm **Tệp thử**, thả tệp `.lua` vào. Công cụ mở ngay trên máy ảo.
2. Bấm **Thử lỗi**. Ứng dụng tự bấm khắp màn khoảng 30 giây, rồi báo đạt hoặc chỉ ra dòng sai.
3. Trên máy thật: **Cài đặt > Kết nối > Ổ USB**, cắm cáp.
4. Bấm **Chép vào máy**. Rút ổ an toàn, bấm Home, mở **Công cụ** là thấy.

![Thả tệp .lua, chạy trên máy ảo](huong-dan/anh/2_lua.png)

Hướng dẫn từng bước có hình: [Đưa công cụ .lua vào máy](huong-dan/dua-cong-cu-lua-vao-may.md). Tự viết công cụ, hoặc nhờ AI viết: [HUONG_DAN.md](firmware/edt-os/cong-cu-lua/HUONG_DAN.md).

## Firmware đi kèm: EDT-OS

Bộ cài có sẵn **EDT-OS 1.5.0**, firmware tiếng Việt cho E-Ink 4 Plus của cùng tác giả. Đọc truyện tranh và sách chữ, nghe MP3, đọc sách thành tiếng Việt không cần mạng, thẻ nhanh có mã QR, lịch âm, trò chơi. Không bắt buộc phải dùng.

Để có giọng đọc và công cụ trên máy thật, tải `EDT-OS-1.5.0-the-nho.zip` ở trang phát hành rồi giải nén vào gốc thẻ nhớ. Mã nguồn và cách dựng: [`firmware/edt-os`](firmware/edt-os).

## Có gì trong repo

| Thư mục | Nội dung |
| :--- | :--- |
| [`ung-dung/`](ung-dung) | Mã nguồn Xưởng firmware |
| [`huong-dan/`](huong-dan) | Nạp và khôi phục, đưa công cụ `.lua` vào máy |
| [`firmware/edt-os/`](firmware/edt-os) | Firmware đi kèm: tệp dựng sẵn, mã nguồn, bảy công cụ `.lua` |

## Còn hạn chế

- Bộ cài chưa ký số.
- Nạp và khôi phục đã làm thật trên một máy, ngày 25/12/2026. Các đời mạch khác có thể chạy khác.
- Phần Đổi tệp (đổi phim, sách nói) cần bộ công cụ riêng, bộ cài này chưa có. Sách, truyện, nhạc thông thường chép thẳng vào thẻ là đọc được.
- EDT-OS 1.5.0 chưa đọc được thẻ nhớ không có bảng phân vùng. Định dạng lại thẻ thành exFAT hoặc FAT32 trên Windows là được.

## Giấy phép

Mã của ứng dụng theo [MIT](LICENSE). EDT-OS dựa trên [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT) và FreeInk SDK (MIT); tệp firmware đã dựng có wolfSSL nên theo **GPL 3.0**, mã nguồn đầy đủ nằm trong repo. Danh sách đầy đủ: [GIAY_PHEP.md](GIAY_PHEP.md).

---

## English

Xưởng firmware ("Firmware Workshop") is a free Windows app for Metalio E-Ink readers: emulate, test, flash, back up, restore and rescue the device. The interface is in Vietnamese.

Author: **Nguyễn Duy Tùng**, [duytung.vn](https://duytung.vn)

**Supported device:** Metalio E-Ink 4 Plus only (4.7-inch panel, ESP32-S31). Do not flash the 3.97-inch E-Ink 4. Back up first. This is an independent personal project, not affiliated with Metalio or CloudZao, and you flash at your own risk.

**Quick start.** Install `XuongFirmware-1.1.1-setup.exe` from [Releases](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest) (not code-signed, so SmartScreen may warn), open it and press **Bật** (Start) to run the emulator. To flash: run **Kiểm thử** (Test) on a build, plug the device in, then follow the main button under **Nạp** (Flash). It asks for a backup first. Other firmware for the same device works too: drop its `.bin` or `.zip` into **Kiểm thử**.

**Add a .lua tool** (devices running EDT-OS). Under **Giả lập** (Emulator) press **Tệp thử** (Test files) and drop the file in; it opens in the emulator at once. **Thử lỗi** (Find errors) taps around for about 30 seconds and names the failing line, if any. On the device open **Cài đặt > Kết nối > Ổ USB** (Settings > Connections > USB drive), then press **Chép vào máy** (Copy to device).

**Bundled firmware.** The installer includes EDT-OS 1.5.0, an optional Vietnamese-first firmware by the same author. Prebuilt files and complete source are in `firmware/edt-os/`.

**Licenses.** The app is MIT. EDT-OS is based on CrossPoint Reader (MIT); its compiled firmware contains wolfSSL and is distributed under GPL 3.0. See [GIAY_PHEP.md](GIAY_PHEP.md).
