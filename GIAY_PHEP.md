# Giấy phép / Licenses

| Phần | Giấy phép | Nơi có nguyên văn |
| :--- | :--- | :--- |
| Mã do Nguyễn Duy Tùng viết: `ung-dung/`, `firmware/edt-os/crosspoint/src/kinhgiay`, `firmware/edt-os/cong-cu-lua`, `firmware/edt-os/pack`, `firmware/edt-os/kg_thu` | MIT | [LICENSE](LICENSE) |
| CrossPoint Reader | MIT, © 2025 CrossPoint Reader organization | `firmware/edt-os/crosspoint/LICENSE` |
| FreeInk SDK | MIT, © 2026 FreeInk | `firmware/edt-os/crosspoint/freeink-sdk/LICENSE` |
| CrossPoint Simulator | MIT, © 2026 Julia Nguyen | `firmware/edt-os/crosspoint-simulator/LICENSE` |
| **Tệp firmware đã dựng** (`firmware/edt-os/edt-os-*`) | **GPL 3.0**, vì có wolfSSL | `firmware/edt-os/crosspoint/licenses/GPL-3.0.txt` |
| epdiy (trình điều khiển màn) | LGPL 3.0 | `firmware/edt-os/crosspoint/freeink-sdk/libs/display/epdiy/LICENSE` |
| Arduino-ESP32, WebSockets | LGPL 2.1 | `firmware/edt-os/crosspoint/licenses/LGPL-2.1.txt` |
| Lua, MiniMp3, Quirc, Vtts, phông chữ, mẫu ngắt từ | Theo từng phần | `firmware/edt-os/crosspoint/lib/*/LICENSE`, `firmware/edt-os/crosspoint/licenses` |
| Giọng đọc `.vtts` (kèm bộ thẻ nhớ) | Apache 2.0, [tuanpmt/vtts](https://github.com/tuanpmt/vtts) | `GIAY_PHEP.txt` trong tệp zip |
| Từ điển phát âm (CMUdict) | BSD 2 điều khoản, © Carnegie Mellon University | `GIAY_PHEP.txt` trong tệp zip |
| Chip ảo esp-emu | Apache 2.0, Espressif | `ung-dung/esp-emu-1.6.0/LICENSE` |
| Thư viện trong ứng dụng Windows | MIT, Apache 2.0, MPL 2.0… | `GIAY_PHEP.txt` cài cùng ứng dụng |

Mã nguồn tương ứng với tệp firmware đã dựng nằm trọn trong `firmware/edt-os/`; cách dựng ở [firmware/edt-os/README.md](firmware/edt-os/README.md). Tên thư viện mà trình dựng tự tải về, kèm số phiên bản, ghi trong `firmware/edt-os/crosspoint/platformio.ini` và `platformio.local.ini`.

The compiled firmware is GPL 3.0 because it links wolfSSL. Its corresponding source is in `firmware/edt-os/`; build steps are in [firmware/edt-os/README.md](firmware/edt-os/README.md).

Tên sản phẩm và nhãn hiệu thuộc về chủ của chúng. Dự án này độc lập, không được Metalio, CloudZao, CrossPoint hay Espressif bảo trợ.
