# Xưởng firmware

Ứng dụng Windows để chạy thử, kiểm, nạp, sao lưu, khôi phục và cứu máy đọc sách Metalio E-Ink. Hiện hỗ trợ E-Ink 4 Plus.

| Thư mục | Nội dung |
| :--- | :--- |
| `xuong-fw/loi` | Phần lõi: nhận dạng firmware, thư viện, nói chuyện với máy qua USB, máy ảo |
| `xuong-fw/src-tauri` | Cửa sổ ứng dụng |
| `xuong-fw/giao-dien` | Giao diện |
| `xuong-fw/thu` | Bộ thử trọn ứng dụng, chạy trên máy giả, không đụng máy thật |
| `bo_mach_ao` | Bảng mạch ảo: màn, cảm ứng, phím, pin, thẻ nhớ quanh chip ảo |
| `xuong` | Các phép kiểm thử firmware và bảng chuẩn thiết kế |
| `esp-emu-1.6.0` | Chip ảo của Espressif (Apache 2.0) |
| `dong-goi` | Kịch bản đóng bộ cài và bản portable, dành cho cây thư mục gốc của tác giả |

## Dựng lại

Cần [Rust](https://rustup.rs) và Visual Studio Build Tools (C++).

```powershell
cd ung-dung/xuong-fw
cargo test -p xuong-loi
cargo build --release -p xuong-firmware
```

Tệp chạy ở `target/release/xuong-firmware.exe`. Ứng dụng cất dữ liệu ở `%LOCALAPPDATA%\XuongFirmware` (bản portable cất cạnh tệp chạy); chỉ định chỗ khác bằng `--goc <thư mục>`. Muốn có sẵn EDT-OS để chạy thử thì cài bằng bộ cài ở [trang phát hành](https://github.com/gabeohp91/xuong-firmware-metalio/releases/latest).

Có gì mới ở từng bản: [xuong-fw/CHANGELOG.md](xuong-fw/CHANGELOG.md).
