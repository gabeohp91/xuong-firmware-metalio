# Khác gì so với bản gốc

Nguồn: https://github.com/tuanpmt/vtts, thẻ `v0.13.0`, commit `794e36c52b3b1e73da56e4c7bbb0f4dbf5ad8289`, giấy phép Apache-2.0 (tệp LICENSE và NOTICE chép nguyên từ thẻ này). Từ `v0.14.0` tác giả đổi sang PolyForm Noncommercial: **không chép thêm mã hay tệp giọng từ v0.14.0 trở đi vào đây.**

Đã sửa ngày 24/12/2026 cho firmware Metalio E-Ink 4 Plus. Tệp nào sửa đều có dòng "Sửa đổi cho firmware..." ở đầu.

| Tệp | Thay đổi |
| :--- | :--- |
| `src/vtts_langs.h` | Mọi ngôn ngữ tuỳ chọn mặc định tắt, chỉ còn tiếng Việt và tiếng Anh. |
| `src/vtts_synth.c`, `src/vtts.h` | Khối tính lớn hơn (VTTS_BLOCK 64, HEAD_BLOCK 16, STREAM_STEP 64). Bảng tra và trạng thái dòng (22 KB tĩnh) chuyển sang khối do nơi gọi cấp: `vtts_bang_bytes`, `vtts_dat_bang`. Chặn NaN từ tệp hỏng ở `fast_gelu` và `run_durations`. |
| `src/vtts_text.c`, `src/vtts_text.h` | Mảng tĩnh 13 KB chuyển vào `vtts_text_ws`. Thêm `vtts_text_loai_tu`. |
| `src/vtts_text_en.c`, `src/vtts_text_en.h` | Vùng nháp tĩnh 4 KB thành tham số của `vtts_en_normalize`. |
| `src/vtts_port_s31.c` | Từ `ports/esp32p4/vtts_port_p4.c`: đổi tên, bọc điều kiện chỉ dịch cho ESP32-S31 có PIE. |
| `src/vtts_par_freertos.c`, `src/vtts_par.h` | Rút gọn từ `ports/freertos/vtts_par_freertos.c`: chỉ S31, thêm `vtts_par_mo`, `vtts_par_dong`. |

Các tệp còn lại giữ nguyên từng byte. Tiếng tạo ra trên máy tính trùng từng mẫu với `vtts_say` của bản gốc.

Từ điển `lex_en.bin` (không nằm trong thư viện, là tệp tuỳ chọn trên thẻ) dựng từ CMUdict bằng `scripts/frontend/build_lexicon.py` của bản gốc. CMUdict: Copyright (C) 1993-2015 Carnegie Mellon University, BSD 2 điều, xem NOTICE.
