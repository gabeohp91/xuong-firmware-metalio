"""Thẻ nhớ của firmware mới. Thiết kế: .research/research_the_nho/CAU_TRUC_THE.md
  the_nho.py tao  <thư mục thẻ>   tạo các thư mục còn thiếu, không đụng tệp nào có sẵn
  the_nho.py kiem <thư mục thẻ>   báo tệp để nhầm chỗ, chỉ đọc
"""
import os, re, sys
from pathlib import Path

LOAI = {"Truyen": "cbz", "TaiLieu": "epub txt pdf docx", "Nghe/Nhac": "mp3 wav", "Nghe/SachNoi": "mp3 wav", "Nghe/Phim": "avi", "TheNhanh": "txt vcf png jpg jpeg", "Anh": "png jpg jpeg",
        "CaiThem/CongCu": "lua", "CaiThem/Phong": "ttf otf", "CaiThem/TuDien": "ifo idx dict dz syn"}   # khớp với NOI_DE trong kg_the.cpp
CU = {"CongCu": "CaiThem/CongCu", "Phong": "CaiThem/Phong", "TuDien": "CaiThem/TuDien"}   # chỗ cũ tới bản 1.6, máy tự chuyển lúc mở
MAY = "mucluc bia doc giong khoa thungrac nhatky".split()
CAM = re.compile(r'[<>:"|?*\\/]')


def tao(goc: Path):
    them = 0
    for d in [*LOAI, "Anh/HinhNen", "Anh/ManCho", "TheNhanh/RiengTu", ".may", *(f".may/{x}" for x in MAY)]:
        if not (goc / d).is_dir(): (goc / d).mkdir(parents=True); them += 1
    if os.name == "nt":
        import ctypes; ctypes.windll.kernel32.SetFileAttributesW(str(goc / ".may"), 2)
    print(f"Đã tạo {them} thư mục trong {goc}")
    return 0


def kiem(goc: Path):
    loi, dem = [f"{a}: chỗ cũ, máy sẽ tự chuyển vào {b} khi mở" for a, b in CU.items() if (goc / a).is_dir()], {}
    for t, duoi in LOAI.items():
        if not (goc / t).is_dir(): loi.append(f"thiếu thư mục {t}"); continue
        for f in (goc / t).rglob("*"):
            if not f.is_file() or f.name.startswith("."): continue
            r = f.relative_to(goc); d = f.suffix[1:].lower(); dem[t] = dem.get(t, 0) + 1
            if "RiengTu" in r.parts: loi.append(f"{r}: ảnh riêng tư chưa mã hoá, ai cầm thẻ cũng xem được")
            elif d not in duoi.split() and not (t in ("Truyen", "Nghe/Nhac", "Nghe/SachNoi", "Nghe/Phim") and f.stem.lower() == "bia" and d in ("jpg", "jpeg", "png", "webp")):
                hop = [k for k, v in LOAI.items() if d in v.split()]; loi.append(f"{r}: máy không đọc ở đây" + (f", nên chuyển sang {hop[0]}" if hop else ""))
            if f.stat().st_size == 0: loi.append(f"{r}: tệp rỗng")
            if f.stat().st_size >= 4 << 30: loi.append(f"{r}: từ 4 GB trở lên, thẻ FAT32 không chứa được")
            if t == "Truyen" and len(r.parts) > 3: loi.append(f"{r}: nằm quá sâu, chỉ nên Truyen/<bộ>/<tập>")
    print("Số tệp:", ", ".join(f"{k} {v}" for k, v in dem.items()) or "chưa có tệp nào")
    print("\n".join("! " + x for x in loi) if loi else "Không có gì để nhầm chỗ")
    return 1 if loi else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    if len(sys.argv) != 3 or sys.argv[1] not in ("tao", "kiem"): sys.exit(__doc__)
    g = Path(sys.argv[2]).resolve()
    if not g.is_dir(): sys.exit(f"Không thấy {g}")
    if os.name == "nt" and g.drive.upper() == os.environ.get("SystemDrive", "C:").upper() and g == Path(g.anchor): sys.exit("Đây là ổ Windows, dừng lại.")
    sys.exit({"tao": tao, "kiem": kiem}[sys.argv[1]](g))
