"""Tạo nội dung thẻ nhớ thử cho firmware Kính giấy: truyện, tài liệu, nghe, thẻ nhanh, ảnh, phông, từ điển, giọng đọc.
Mọi thứ đều tự vẽ hoặc tự viết. Dùng: tao_the.py <thư mục đích> [thư mục có t1.png..t8.png]"""
import io, random, shutil, struct, subprocess, sys, zipfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
GOC = Path(__file__).resolve().parents[2]; O_ = Path(__file__).resolve().parent
PH = GOC / "3_output/the_thu_dpreader/tep/fonts"
TR = GOC / ".source/kg_thu/trang_mau"
random.seed(4)
def ph(c, t="SourceSans3-Regular.ttf"): return ImageFont.truetype(str(PH / t), c)
def ve_bia(ten, i, w=800, h=1200):
    im = Image.new("L", (w, h), 235); d = ImageDraw.Draw(im); r = random.Random(ten)
    for k in range(9):
        x, y, c = r.randint(0, w), r.randint(h // 4, h), r.randint(60, 320); d.ellipse((x - c, y - c, x + c, y + c), fill=r.randint(30, 210))
    d.rectangle((0, 0, w, 300), fill=20 if i % 2 else 245); f = ph(96, "Bitter-Regular.ttf"); y = 40
    for tu in [ten[:14], ten[14:28]]: d.text((50, y), tu.strip(), font=f, fill=245 if i % 2 else 10); y += 110
    d.rectangle((0, 0, w - 1, h - 1), outline=0, width=6); return im
def jpg(im, q=82):
    b = io.BytesIO(); im.save(b, "JPEG", quality=q); return b.getvalue()
def trang(bo, n, w):
    im = Image.open(TR / f"t{n % 8 + 1}.png").convert("L"); im = im.resize((w, im.height * w // im.width), Image.LANCZOS)
    d = ImageDraw.Draw(im); d.rectangle((im.width // 2 - 40, im.height - 40, im.width // 2 + 40, im.height), fill=255); d.text((im.width // 2, im.height - 20), str(n + 1), font=ph(30), fill=0, anchor="mm"); return im
def nhieu_khung(w, h=None):  # trang 5 khung: hàng trên một khung, dưới 2x2, để thử đọc theo khung
    h = h or w * 3 // 2; im = Image.new("L", (w, h), 255); d = ImageDraw.Draw(im); m = w // 30; r = w // 40
    o = [(m, m, w - m, h // 3 - r)] + [(m + c * (w - 2 * m + r) // 2, h // 3 + k * (h * 2 // 3 - m) // 2, m + c * (w - 2 * m + r) // 2 + (w - 2 * m - r) // 2, h // 3 + (k + 1) * (h * 2 // 3 - m) // 2 - r) for k in (0, 1) for c in (0, 1)]
    for i, b in enumerate(o): d.rectangle(b, fill=210 - i * 25, outline=0, width=5); d.text(((b[0] + b[2]) // 2, (b[1] + b[3]) // 2), str(i + 1), font=ph(w // 6), fill=0, anchor="mm")
    return im
def cbz(p, ten, so, w=1000, i=0, png=False):
    p.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(p, "w", zipfile.ZIP_STORED) as z:
        z.writestr("ComicInfo.xml", "<ComicInfo/>"); z.writestr("001.jpg", jpg(ve_bia(ten, i)))
        for n in range(1, so):
            im = nhieu_khung(w) if ten == "Làng gốm" and n == 1 else trang(ten, n, w)
            if png and n % 2: b = io.BytesIO(); im.save(b, "PNG"); z.writestr(f"{n+1:03}.png", b.getvalue())
            else: z.writestr(f"{n+1:03}.jpg", jpg(im))
def docx(p):
    w = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'
    def d(t, s="", dam=False): return f'<w:p>{f"<w:pPr><w:pStyle w:val=%s/></w:pPr>" % chr(34).join(["", s, ""]) if s else ""}<w:r>{"<w:rPr><w:b/></w:rPr>" if dam else ""}<w:t xml:space="preserve">{t}</w:t></w:r></w:p>'
    than = d("Biên bản khảo sát bến đò", "Heading1") + "".join(d(f"Mục {i}", "Heading2") + d("Người dân kê cao nền nhà và chừa lối đi phía sau để thoát nước. " * 6) + d("Ghi chú quan trọng.", dam=True) for i in range(1, 9))
    with zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", '<?xml version="1.0"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="application/xml"/></Types>')
        z.writestr("word/document.xml", f'<?xml version="1.0" encoding="UTF-8"?><w:document {w}><w:body>{than}</w:body></w:document>')
def tudien(tm):
    tm.mkdir(parents=True, exist_ok=True)
    muc = {"river": "/ˈrɪvə/ danh từ\nsông: the Red River (sông Hồng)", "water": "/ˈwɔːtə/ danh từ\nnước", "keeper": "/ˈkiːpə/ danh từ\nngười giữ, người trông coi", "library": "/ˈlaɪbrəri/ danh từ\nthư viện", "nước": "danh từ\nchất lỏng không màu, không mùi", "sông": "danh từ\ndòng nước tự nhiên lớn chảy trên mặt đất"}
    dl, idx = b"", b""
    for k in sorted(muc, key=lambda s: s.lower().encode()): v = muc[k].encode(); idx += k.encode() + b"\0" + struct.pack(">II", len(dl), len(v)); dl += v
    (tm / "thu.dict").write_bytes(dl); (tm / "thu.idx").write_bytes(idx); (tm / "thu.ifo").write_text(f"StarDict's dict ifo file\nversion=2.4.2\nbookname=Từ điển thử\nwordcount={len(muc)}\nidxfilesize={len(idx)}\nsametypesequence=m\n", encoding="utf-8")
def giayto(p, mat):
    im = Image.new("L", (1600, 1010), 240); d = ImageDraw.Draw(im); d.rounded_rectangle((10, 10, 1590, 1000), 50, outline=0, width=8); d.text((800, 120), "THẺ MẪU ĐỂ THỬ", font=ph(90), fill=0, anchor="mm")
    if mat == 1: d.rectangle((80, 260, 480, 780), fill=170, outline=0, width=4); [d.text((560, 280 + i * 110), t, font=ph(64), fill=0) for i, t in enumerate(["Họ tên: Nguyễn Văn Mẫu", "Số: 000 000 000 000", "Ngày sinh: 01/01/2000", "Không phải giấy tờ thật"])]
    else: [d.line((100, 300 + i * 90, 1500, 300 + i * 90), fill=60, width=20) for i in range(6)]
    im.save(p, quality=88)
def lam(D):
    D = Path(D); T = D / "Truyen"
    for v in range(1, 5): cbz(T / "Bến đò cũ" / f"{v} Tập {v}.cbz", f"Bến đò cũ {v}", [24, 18, 8, 12][v - 1], [1000, 684, 1500, 900][v - 1], v, png=v == 2)
    ten = ["Phố núi", "Rừng tràm", "Người gác đèn", "Chợ nổi", "Đường ray số 9", "Mùa gió chướng", "Làng gốm", "Trạm cuối", "Sương sớm", "Cánh diều", "Bãi bồi"]
    for i, t in enumerate(ten):
        if i < 2: [cbz(T / t / f"Tập {k}.cbz", f"{t} {k}", 6, 800, i) for k in (1, 2, 10)]
        else: cbz(T / f"{t}.cbz", t, 5, 700, i)
    (T / "Tệp hỏng.cbz").write_bytes(b"PK\x03\x04" + bytes(random.randrange(256) for _ in range(5000)))
    L = D / "TaiLieu"; L.mkdir(parents=True, exist_ok=True)
    shutil.copy(GOC / "1_input/sach_thu/nguoi_giu_thu_vien.epub", L / "Người giữ thư viện.epub"); docx(L / "Biên bản khảo sát.docx")
    doan = "Mùa mưa, nước dâng thêm chừng một mét rưỡi trong ba ngày rồi rút. Người dân kê cao nền nhà và chừa lối đi phía sau để thoát nước. The river keeper said the water would rise again."
    (L / "Nhật ký sông.txt").write_text("\n\n".join(["Chương 1. Con nước"] + [f"{i+1}. {doan}" for i in range(60)] + ["Chương 2. Mùa cạn"] + [doan] * 40), encoding="utf-8")
    (L / "Tệp cũ UTF-16.txt").write_text("Tệp này lưu bằng UTF-16.\n\n" + doan, encoding="utf-16")
    for p in sorted((GOC / ".source/kg_thu/pdf_mau").glob("*.pdf")): shutil.copy(p, L / p.name)
    (L / "Sách hỏng.epub").write_bytes(b"khong phai epub" * 20)
    N = D / "Nghe/SachNoi/Bến sông đêm"; N.mkdir(parents=True, exist_ok=True); W = GOC / "2_process/kg_giong_thu"
    ds = ["01_chao", "08_van_hoc", "09_cau_hoi", "15_dia_danh", "02_ngay_thang"]
    for i, (w, t) in enumerate(zip(ds, ["Con nước lên", "Người lái đò", "Chợ sớm", "Bến sông đêm", "Cây gạo cũ"])):
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-stream_loop", "6", "-i", str(W / f"{w}.wav"), "-ar", "44100", "-ac", "2", "-b:a", "96k", str(N / f"{i+1:02} {t}.mp3")], check=True)
    ve_bia("Bến sông đêm", 1, 600, 600).save(N / "bia.jpg"); shutil.copy(W / "01_chao.wav", D / "Nghe/Nhac/Lời chào.wav")
    K = D / "TheNhanh"; (K / "RiengTu").mkdir(parents=True, exist_ok=True)
    (K / "1 Danh thiếp.txt").write_text("BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Nguyễn Văn Mẫu\r\nTITLE:Kiến trúc sư\r\nORG:Xưởng Thử Nghiệm\r\nTEL:0900000000\r\nEMAIL:mau@example.com\r\nADR:;;12 Đường Mẫu;Hà Nội;;;\r\nEND:VCARD", encoding="utf-8"); (K / "2 Wi-Fi nhà.txt").write_text("WIFI:T:WPA;S:Nha-cua-toi;P:matkhau123;;", encoding="utf-8"); (K / "3 Nhận tiền.txt").write_text("https://example.com/nhan-tien", encoding="utf-8"); (K / "4 Thẻ siêu thị.txt").write_text("vach:8930000012345", encoding="utf-8")
    giayto(K / "RiengTu" / "Căn cước - trước.jpg", 1); giayto(K / "RiengTu" / "Căn cước - sau.jpg", 2)
    A = D / "Anh"; A.mkdir(exist_ok=True); ve_bia("Ảnh của tôi", 0, 1368, 2432).save(A / "Bờ sông.jpg"); ve_bia("Ảnh hai", 1, 900, 900).save(A / "Ảnh vuông.png")
    P = D / "CaiThem/Phong"; P.mkdir(parents=True, exist_ok=True); [shutil.copy(PH / f, P / f) for f in ["Bitter-Regular.ttf", "SourceSerif4-Regular.ttf"]]; (P / "Phông hỏng.ttf").write_bytes(b"\0\1\0\0" + b"x" * 400)
    tudien(D / "CaiThem/TuDien"); G = D / ".may/giong"; G.mkdir(parents=True, exist_ok=True); [shutil.copy(W / "tep_cho_the" / a, G / b) for a, b in [("vtts-vien-nu10-m-v0.11.q8.vtts", "Giọng nữ.vtts"), ("lex_en.bin", "anh.vlex")]]
    them_moi(D)
def vietqr(bin_, tk):  # chuẩn EMVCo như app ngân hàng; viết riêng để đối chiếu với bản C++ trong firmware
    t = lambda m, v: f"{m}{len(v):02}{v}"; s = "000201010211" + t("38", t("00", "A000000727") + t("01", t("00", bin_) + t("01", tk)) + t("02", "QRIBFTTA")) + "53037045802VN6304"; c = 0xFFFF
    for b in s.encode():
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return s + f"{c:04X}"
def them_moi(D):  # phần thêm ở bản 0.5.0
    import segno, io
    (D / "TheNhanh/5 Nhận tiền ngân hàng.txt").write_text(vietqr("970436", "0000000000") + "\n---\nNGUYEN VAN MAU", encoding="utf-8")
    b = io.BytesIO(); segno.make(vietqr("970422", "00000000000"), error="m").save(b, kind="png", scale=14, border=4); q = Image.open(b).convert("RGB"); im = Image.new("RGB", (1080, 2340), (0, 90, 170)); ImageDraw.Draw(im).rounded_rectangle((90, 500, 990, 1750), 50, (255, 255, 255)); im.paste(q.resize((760, 760)), (160, 640)); ImageDraw.Draw(im).text((540, 1500), "NGUYEN VAN MAU", (20, 20, 20), ph(60), anchor="mm"); im.save(D / "Anh/Mã ngân hàng.jpg", quality=80); im.save(D / "TheNhanh/6 Chụp màn hình.jpg", quality=80)
    C = D / "CaiThem/CongCu"; C.mkdir(parents=True, exist_ok=True); [shutil.copy(f, C / f.name) for f in (O_ / "../cong_cu").glob("*.lua")]
    T = D / "Nghe/Phim/Phim thử"; T.mkdir(parents=True, exist_ok=True); subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "lavfi", "-i", "testsrc2=s=1280x720:d=12:r=25", "-f", "lavfi", "-i", "sine=440:d=12", "-c:v", "libx264", "-c:a", "aac", str(T / "x.mp4")], check=True)
    subprocess.run([sys.executable, str(O_ / "../pack/doi_phim.py"), str(T / "x.mp4"), "--ra", str(T)], check=True, stdout=subprocess.DEVNULL); (T / "x.mp4").unlink(); (T / "x.avi").replace(T / "Hình thử.avi")
if __name__ == "__main__":
    if len(sys.argv) > 2: TR.mkdir(exist_ok=True); [shutil.copy(Path(sys.argv[2]) / f"t{i}.png", TR) for i in range(1, 9)]
    lam(sys.argv[1]); print(sum(f.stat().st_size for f in Path(sys.argv[1]).rglob("*") if f.is_file()) // 1024, "KB")
