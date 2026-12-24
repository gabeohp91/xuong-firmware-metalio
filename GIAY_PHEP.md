# Giấy phép / Licenses

| Phần | Giấy phép | Nơi có nguyên văn |
| :--- | :--- | :--- |
| Mã do Nguyễn Duy Tùng viết: `ung-dung/`, `firmware/crosspoint/src/kinhgiay`, `firmware/cong-cu-lua`, `firmware/pack`, `firmware/kg_thu` | MIT | [LICENSE](LICENSE) |
| CrossPoint Reader | MIT, © 2025 CrossPoint Reader organization | `firmware/crosspoint/LICENSE` |
| FreeInk SDK | MIT, © 2026 FreeInk | `firmware/crosspoint/freeink-sdk/LICENSE` |
| CrossPoint Simulator | MIT, © 2026 Julia Nguyen | `firmware/crosspoint-simulator/LICENSE` |
| **Tệp firmware đã dựng** (`firmware/edt-os-*`) | **GPL 3.0**, vì có wolfSSL | `firmware/crosspoint/licenses/GPL-3.0.txt` |
| epdiy (trình điều khiển màn) | LGPL 3.0 | `firmware/crosspoint/freeink-sdk/libs/display/epdiy/LICENSE` |
| Arduino-ESP32, WebSockets | LGPL 2.1 | `firmware/crosspoint/licenses/LGPL-2.1.txt` |
| Lua, MiniMp3, Quirc, Vtts, phông chữ, mẫu ngắt từ | Theo từng phần | `firmware/crosspoint/lib/*/LICENSE`, `firmware/crosspoint/licenses` |
| Giọng đọc `.vtts` (kèm bộ thẻ nhớ) | Apache 2.0, [tuanpmt/vtts](https://github.com/tuanpmt/vtts) | `GIAY_PHEP.txt` trong tệp zip |
| Từ điển phát âm (CMUdict) | BSD 2 điều khoản, © Carnegie Mellon University | `GIAY_PHEP.txt` trong tệp zip |
| Chip ảo esp-emu | Apache 2.0, Espressif | `ung-dung/esp-emu-1.6.0/LICENSE` |
| Thư viện trong ứng dụng Windows | MIT, Apache 2.0, MPL 2.0… | `GIAY_PHEP.txt` cài cùng ứng dụng |

Mã nguồn tương ứng với tệp firmware đã dựng nằm trọn trong `firmware/`; cách dựng ở [firmware/README.md](firmware/README.md). Tên thư viện mà trình dựng tự tải về, kèm số phiên bản, ghi trong `firmware/crosspoint/platformio.ini` và `platformio.local.ini`.

The compiled firmware is GPL 3.0 because it links wolfSSL. Its corresponding source is in `firmware/`; build steps are in [firmware/README.md](firmware/README.md).

Tên sản phẩm và nhãn hiệu thuộc về chủ của chúng. Dự án này độc lập, không được Metalio, CloudZao, CrossPoint hay Espressif bảo trợ.
