"""Dựng một thẻ nhớ mẫu để thử Đánh giá và Làm nhẹ: tao_the.py <thư mục>. Mọi hình tự sinh. In JSON các mã tệp cần đối chiếu."""
import io, json, sys, zipfile
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "pack")); import toi_uu
G = Path(sys.argv[1]); [(G / d).mkdir(parents=True, exist_ok=True) for d in ("Anh/HinhNen", "Truyen/Kín", "TaiLieu", "TheNhanh", "Nghe/Nhac", ".may/khoa", ".may/doc")]
def hinh(w, h, hat=0):
    y, x = np.mgrid[0:h, 0:w]; a = np.stack([x * 255 // w, y * 255 // h, (x + y) * 255 // (w + h)], -1).astype(np.int16)
    if hat: a += np.random.default_rng(1).integers(-hat, hat, a.shape, dtype=np.int16)
    im = Image.fromarray(a.clip(0, 255).astype(np.uint8)); g = ImageDraw.Draw(im); g.ellipse((w // 4, h // 4, w * 3 // 4, h // 2), fill="white", outline="black", width=9); return im
def byte(im, k="PNG", **o): b = io.BytesIO(); im.save(b, k, **o); return b.getvalue()
hinh(2560, 1600, 20).save(G / "Anh/HinhNen/Núi lớn.png"); hinh(3840, 2160, 9).save(G / "Anh/Biển rộng.jpg", quality=95); hinh(684, 1216).save(G / "Anh/Vừa đẹp.jpg"); hinh(900, 700).save(G / "Anh/Ảnh động.gif")
(G / "Anh/Hỏng.jpg").write_bytes(b"khong phai anh"); hinh(2400, 2400, 9).save(G / "TheNhanh/Mã QR.png"); (G / "Nghe/Nhac/Bài.xyz").write_bytes(b"1")
for t in ("Truyen/Tập 1.cbz", "Truyen/Kín/Tập kín.cbz"):
    with zipfile.ZipFile(G / t, "w") as z: [z.writestr(f"{i:03}.jpg", byte(hinh(2400, 3400, 12 + i), "JPEG", quality=92)) for i in range(6)]
with zipfile.ZipFile(G / "TaiLieu/Sách có hình.epub", "w") as z:
    z.writestr("mimetype", "application/epub+zip"); z.writestr("a.xhtml", "<p>Chữ giữ nguyên</p>"); z.writestr("h.png", byte(hinh(2600, 3000, 9)))
(G / "TaiLieu/Bảng mã cũ.txt").write_bytes("Đêm ấy con thuyền rời bến".encode("utf-16")); (G / "TaiLieu/Chữ mới.txt").write_text("Đêm ấy con thuyền rời bến", "utf-8")
m = toi_uu.ma_tep(G / "Truyen/Tập 1.cbz"); d = G / ".may/doc" / f"{m:08x}"[:2]; d.mkdir(); (d / f"{m & 0xffffff:06x}.json").write_text('{"trang":3}')
(G / ".may/caidat.json").write_text(json.dumps({"anhCho": "/Anh/HinhNen/Núi lớn.png", "sang": 5}, ensure_ascii=False), "utf-8"); (G / ".may/ganday.json").write_text(json.dumps([{"m": m, "d": "/Truyen/Tập 1.cbz", "t": "Tập 1"}], ensure_ascii=False), "utf-8")
(G / ".may/khoa/truyen.json").write_text(json.dumps(["/Truyen/Kín"], ensure_ascii=False), "utf-8"); print(json.dumps({"ma": m}))
