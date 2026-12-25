# EDT-OS

Firmware tiếng Việt cho Metalio E-Ink 4 Plus, đi kèm [Xưởng firmware](../../README.md). Bộ cài của ứng dụng đã có sẵn bản này.

| Thư mục | Nội dung |
| :--- | :--- |
| `edt-os-1.10.1/` | Firmware đã dựng sẵn |
| `crosspoint/` | Mã nguồn. Phần riêng của EDT-OS ở `src/kinhgiay` |
| `crosspoint-simulator/` | Chạy firmware thành cửa sổ trên máy tính |
| `pack/` | Số phiên bản, cấu hình dựng, công cụ dòng lệnh, kịch bản kiểm |
| `kg_thu/` | Bộ thử tự động và dữ liệu thử |
| `cong-cu-lua/` | Công cụ, trò chơi `.lua` và cách tự viết |

Có gì mới ở từng bản: [CHANGELOG.md](CHANGELOG.md).

## Dựng lại từ mã nguồn

Cần Python 3.11 trở lên và Git. Lần đầu tải khoảng vài GB bộ công cụ của Espressif.

```powershell
pip install -U platformio
cd firmware/edt-os/crosspoint
$env:CROSSPOINT_BAN = "1"
pio run -e kg_may
```

Kết quả ở `.pio/build/kg_may`: `bootloader.bin`, `partitions.bin`, `firmware.bin`. Tệp `boot_app0.bin` là tệp chuẩn của Arduino-ESP32, có sẵn trong `edt-os-1.10.1/`. Chạy trong Git Bash thì bỏ biến `MSYSTEM` trước, vì bộ công cụ của Espressif từ chối chạy khi thấy biến này.

Simulator (`pio run -e kg_sim`) cần thêm MSYS2 UCRT64 có `gcc` và `SDL2`.

Tệp dựng sẵn trong `edt-os-1.10.1/` cùng mã với thư mục này. Đường dẫn máy của người dựng đã được thay bằng chữ `x` và mã kiểm được tính lại (`pack/ban_phat_hanh.py`), nên không trùng từng byte với bản bạn tự dựng.

EDT-OS dựa trên [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) và FreeInk SDK. Giấy phép: [GIAY_PHEP.md](../../GIAY_PHEP.md).
