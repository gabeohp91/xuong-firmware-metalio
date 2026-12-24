"""Tạo bộ tệp mẫu đủ loại để thử doi_tep.py: tao_mau.py <thư mục>. Mọi nội dung tự sinh, không lấy từ đâu."""
import io, json, subprocess, sys, unicodedata, zipfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "pack")); import doi_tep as D
G = Path(sys.argv[1]); G.mkdir(parents=True, exist_ok=True)
CHU = "Đêm ấy, con thuyền nhỏ của ông Tư rời bến. Nước sông lặng như tờ, và trăng thì sáng vằng vặc. Người cháu hỏi: “Ông ơi, mình đi đâu?” Ông không trả lời, chỉ cười; những nếp nhăn được dịp xô lại.\nTrời đã khuya, gió thổi mỗi lúc một mạnh. Ưỡn ngực, cậu bé hít một hơi dài với vẻ háo hức.\n"
P = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 60)
def trang(i, w=1200, h=1700, mau="white"):
    im = Image.new("RGB", (w, h), mau); g = ImageDraw.Draw(im); g.rectangle((60, 60, w - 60, h // 2), outline="black", width=8); g.ellipse((200, 200, 600, 600), fill=(200, 80 + i * 9 % 150, 90)); g.text((120, h // 2 + 100), f"Trang {i}: ông Tư rời bến", fill="black", font=P); return im
def ghi(f, im, **k): im.save(G / f, **k)
(G / "Mẫu UTF-8.txt").write_text(CHU, encoding="utf-8"); (G / "Mẫu UTF-16.txt").write_text(CHU, encoding="utf-16")
thuong = CHU.replace("“", '"').replace("”", '"'); nguoc = {v: k for k, v in D.TCVN3.items()}
(G / "Mẫu TCVN3.txt").write_bytes("".join(nguoc.get(c, c) for c in thuong.replace("Ư", "ư")).encode("latin-1"))
dv = {v: k for k, v in D.DAU_VNI.items()}; le = {v: k for k, v in D.VNI_LE.items()}
def vni(c):
    if c in le: return le[c]
    d = unicodedata.normalize("NFD", c); goc, dau = d[0], d[1:]
    if "\u031b" in dau: goc = {"o": "ô", "u": "ö", "O": "Ô", "U": "Ö"}[goc]; dau = dau.replace("\u031b", "")
    if not dau: return goc
    t = "".join(sorted(dau, key=lambda x: x not in "\u0302\u0306")); r = dv[t]; return goc + (r.upper() if goc.isupper() else r)
(G / "Mẫu VNI.txt").write_bytes("".join(vni(c) for c in thuong).encode("cp1252"))
d1258 = "".join(c if len(c.encode("cp1258", "ignore")) else (lambda n: unicodedata.normalize("NFC", n[0] + "".join(x for x in n[1:] if x in "\u0302\u0306\u031b")) + "".join(x for x in n[1:] if x not in "\u0302\u0306\u031b"))(unicodedata.normalize("NFD", c)) for c in thuong)
(G / "Mẫu 1258.txt").write_bytes(d1258.encode("cp1258"))
(G / "Trang web.html").write_text(f"<html><head><meta charset=utf-8><title>x</title><style>p{{}}</style></head><body><h1>Chương một</h1><p>{CHU}</p><img src='https://example.com/a.png'><h1>Chương hai</h1><p>{CHU}</p></body></html>", encoding="utf-8")
(G / "Bảng.csv").write_text("Tên,Tuổi\nÔng Tư,70\nTí,9\n", encoding="utf-8")
(G / "Ghi chú.rtf").write_text(r"{\rtf1\ansi\ansicpg1258\uc0 {\b Ti\u234 \u777 u \u273 \u7873 } Xin ch\u224 o c\u225 c b\u7841 n\par}", encoding="ascii")
for t in ("webp", "png", "gif", "bmp", "tiff", "avif"): ghi(f"Ảnh {t}.{t}", trang(1, 900, 700))
import pillow_heif; pillow_heif.register_heif_opener(); ghi("Ảnh iPhone.heic", trang(2, 1400, 1000))
bo = G / "Bộ truyện thư mục"
for t in ("Tập 1", "Tập 10", "Tập 2"):
    (bo / t).mkdir(parents=True, exist_ok=True)
    for i in range(1, 12): trang(i).save(bo / t / f"{i}.webp", quality=70)
def goi(ten, anh):
    with zipfile.ZipFile(G / ten, "w") as z:
        for n, im, dang in anh: b = io.BytesIO(); im.save(b, dang); z.writestr(n, b.getvalue())
goi("Truyện sẵn sàng.cbz", [(f"{i:02}.jpg", trang(i), "JPEG") for i in range(1, 6)]); goi("Truyện ảnh webp.cbz", [(f"{i}.webp", trang(i, 2000, 2900), "WEBP") for i in range(1, 12)])
dai = Image.new("RGB", (800, 9000), "white"); g = ImageDraw.Draw(dai)
for i in range(9): g.rectangle((40, i * 1000 + 60, 760, i * 1000 + 900), fill=(90, 90 + i * 12, 120))
goi("Truyện cuộn dọc.cbz", [("1.png", dai, "PNG"), ("2.png", dai, "PNG")])
subprocess.run([D.BAY_ZIP, "a", "-bso0", "-bsp0", str(G / "Truyện nén.cb7"), str(bo / "Tập 1" / "*")], check=True); subprocess.run([D.BAY_ZIP, "a", "-bso0", "-bsp0", "-pbimat", "-mhe=on", str(G / "Có mật khẩu.7z"), str(G / "Bảng.csv")], check=True)
tr = [trang(i) for i in range(1, 14)]; tr[0].save(G / "PDF quét.pdf", save_all=True, append_images=tr[1:])
def epub(ten, than):
    with zipfile.ZipFile(G / ten, "w") as z:
        z.writestr("mimetype", "application/epub+zip"); z.writestr("META-INF/container.xml", '<?xml version="1.0"?><container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0"><rootfiles><rootfile full-path="OEBPS/a.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        z.writestr("OEBPS/a.opf", '<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="i"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>x</dc:title><dc:identifier id="i">1</dc:identifier><dc:language>vi</dc:language></metadata><manifest>' + "".join(f'<item id="p{i}" href="t/p{i}.xhtml" media-type="application/xhtml+xml"/>' for i in range(len(than))) + "</manifest><spine>" + "".join(f'<itemref idref="p{i}"/>' for i in range(len(than))) + "</spine></package>")
        for i, (x, im) in enumerate(than):
            z.writestr(f"OEBPS/t/p{i}.xhtml", f'<html xmlns="http://www.w3.org/1999/xhtml"><head><title>x</title></head><body>{x}</body></html>')
            if im: b = io.BytesIO(); im.save(b, "JPEG"); z.writestr(f"OEBPS/i/{i}.jpg", b.getvalue())
epub("Sách chữ.epub", [(f"<h1>Chương {i}</h1><p>{CHU}</p>", None) for i in range(1, 4)]); epub("Sách toàn ảnh.epub", [(f'<img src="../i/{i}.jpg"/>', trang(i)) for i in range(10)])
ff = lambda *a: subprocess.run(["ffmpeg", "-y", "-v", "error", *map(str, a)], check=True)
ff("-f", "lavfi", "-i", "sine=440:d=4", "-ac", "2", G / "Nhạc.flac"); ff("-f", "lavfi", "-i", "sine=330:d=4", G / "Nhạc.mp3"); ff("-f", "lavfi", "-i", "sine=500:d=3", "-c:a", "libopus", G / "Ghi âm.opus")
(G / "_c.txt").write_text(";FFMETADATA1\n" + "".join(f"[CHAPTER]\nTIMEBASE=1/1\nSTART={i * 3}\nEND={i * 3 + 3}\ntitle=Phần {i + 1}: mở đầu?\n" for i in range(3)), encoding="utf-8"); ff("-f", "lavfi", "-i", "sine=300:d=9", "-i", G / "_c.txt", "-map_metadata", "1", "-c:a", "aac", G / "Sách nói.m4b"); (G / "_c.txt").unlink()
ff("-f", "lavfi", "-i", "testsrc=size=1280x720:rate=30:d=6", "-f", "lavfi", "-i", "sine=440:d=6", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", G / "Phim ngang.mp4"); ff("-f", "lavfi", "-i", "testsrc=size=720x1280:rate=30:d=4", "-c:v", "libx264", "-pix_fmt", "yuv420p", G / "Phim dọc câm.mkv")
(G / "Rỗng.txt").write_bytes(b""); (G / "Lạ.xyz").write_bytes(b"x" * 99); (G / "PDF hỏng.pdf").write_bytes(b"%PDF-1.4 hong"); (G / "Phim hỏng.mp4").write_bytes(b"\0" * 5000); (G / "Danh bạ.vcf").write_text("BEGIN:VCARD\nVERSION:3.0\nFN:Tư\nEND:VCARD\n", encoding="utf-8")
print(len(list(G.iterdir())), "mục")
