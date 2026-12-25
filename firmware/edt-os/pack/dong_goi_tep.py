"""Gói tệp đăng kèm bản phát hành: firmware đã dựng và bộ thẻ nhớ mẫu. Dùng: python dong_goi_tep.py [số bản tốt]"""
import sys, zipfile
from pathlib import Path
G = Path(__file__).resolve().parents[2]; R = G / "3_output"; BT = R / "ban_tot"; ban = (G / ".source/pack/phien_ban.txt").read_text(encoding="utf-8").strip()
so = int(sys.argv[1]) if len(sys.argv) > 1 else max(int(d.name) for d in BT.iterdir() if d.name.isdigit())
DOC = f"""EDT-OS {ban} cho Metalio E-Ink 4 Plus (màn 4,7 inch, chip ESP32-S31)
Tác giả: Nguyễn Duy Tùng, https://duytung.vn

Cách dùng: mở Xưởng firmware, thả nguyên tệp .zip này vào Kho firmware, bấm Kiểm thử, đạt thì bấm Cài vào máy.
Chỉ dùng cho Metalio E-Ink 4 Plus. Sao lưu máy trước khi nạp.

Bốn tệp và vị trí trong bộ nhớ máy:
  bootloader.bin  0x2000
  partitions.bin  0x8000
  boot_app0.bin   0xE000
  firmware.bin    0x10000

Tệp đã dựng theo giấy phép GPL 3.0 vì có wolfSSL.
Mã nguồn đầy đủ: https://github.com/gabeohp91/xuong-firmware-metalio, thư mục firmware/edt-os
"""
def goi(ten, ds):
    f = R / ten
    with zipfile.ZipFile(f, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for t, nguon in ds: z.writestr(t, nguon) if isinstance(nguon, str) else z.write(nguon, t)
    print(f"{ten}: {len(ds)} tệp, {f.stat().st_size / 1e6:.1f} MB")
fw = BT / str(so) / "firmware"
goi(f"EDT-OS-{ban}-firmware.zip", [(n + ".bin", fw / (n + ".bin")) for n in ("bootloader", "partitions", "boot_app0", "firmware")] + [("DOC_TRUOC.txt", DOC), ("GPL-3.0.txt", G / ".source/crosspoint/licenses/GPL-3.0.txt")])
the = R / "the_kinh_giay"
goi(f"EDT-OS-{ban}-the-nho.zip", [(f.relative_to(the / "tep").as_posix(), f) for f in sorted((the / "tep").rglob("*")) if f.is_file()] + [("GIAY_PHEP.txt", the / "GIAY_PHEP.txt")])
