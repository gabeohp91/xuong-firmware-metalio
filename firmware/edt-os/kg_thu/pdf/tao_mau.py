"""Tạo bộ PDF mẫu để thử kg_pdf. Dùng: python tao_mau.py <thư mục ra> [--lon]
Cần reportlab, pymupdf, pikepdf, pillow, numpy, fonttools (cài trong venv riêng)."""
import io, os, random, sys, unicodedata, zlib
import pymupdf as fitz, pikepdf, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from reportlab.lib.pagesizes import A4, A5
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas
from reportlab.platypus import (BaseDocTemplate, Frame, PageTemplate, Paragraph, Spacer, Table, TableStyle, PageBreak, Image as RLImage, NextPageTemplate, FrameBreak)
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib import colors

RA = sys.argv[1]
os.makedirs(RA, exist_ok=True)
PH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../.research/research_giao_dien/phong_chu")
pdfmetrics.registerFont(TTFont("Thuong", f"{PH}/BeVietnamPro-Regular.ttf"))
pdfmetrics.registerFont(TTFont("Dam", f"{PH}/BeVietnamPro-ExtraBold.ttf"))
pdfmetrics.registerFont(TTFont("Serif", f"{PH}/Literata.ttf"))
from reportlab.pdfbase.pdfmetrics import registerFontFamily
registerFontFamily("Thuong", normal="Thuong", bold="Dam", italic="Thuong", boldItalic="Dam")
random.seed(7)

CAU = """Người giữ thư viện già thức dậy khi sương còn phủ kín mái ngói.
Ông khẽ đẩy cánh cửa gỗ, nghe tiếng bản lề kẽo kẹt quen thuộc suốt bốn mươi năm.
Những cuốn sách xếp ngay ngắn trên kệ, gáy đã sờn, giấy đã ngả vàng.
Đứa bé hỏi vì sao phải lau từng trang giấy khi chẳng còn ai đọc nữa.
Ông mỉm cười, bảo rằng sách cũng như người, được chăm chút thì mới muốn kể chuyện.
Ngoài hiên, gió mùa đông bắc thổi rì rào qua rặng tre, cuốn theo mùi khói bếp.
Chuyến tàu cuối năm chở những người xa xứ trở về, ai cũng mang một túi quà nhỏ.
Quyển sổ ghi mượn trả dày đặc chữ viết tay, nét mực tím nhoè đi vì ẩm.
Kỹ sư Nguyễn Hữu Phước đo lại độ võng của dầm, kết quả lệch không quá ba phần nghìn.
Họ uống chè xanh, ăn kẹo lạc và bàn về giống lúa chịu mặn ở Đồng bằng sông Cửu Long.""".split("\n")

def doan(n=5):
    return " ".join(random.choice(CAU) for _ in range(n))

ST = ParagraphStyle("t", fontName="Thuong", fontSize=11, leading=16, firstLineIndent=18, spaceAfter=0, alignment=4)
H1 = ParagraphStyle("h1", fontName="Dam", fontSize=22, leading=28, spaceAfter=14, alignment=1)
H2 = ParagraphStyle("h2", fontName="Dam", fontSize=15, leading=20, spaceBefore=10, spaceAfter=6)

def nhieu_trang():
    def trang(c, d):
        c.saveState(); c.setFont("Thuong", 9)
        c.drawCentredString(A5[0] / 2, A5[1] - 24, "Người giữ thư viện"); c.drawCentredString(A5[0] / 2, 20, str(c.getPageNumber())); c.restoreState()
    d = BaseDocTemplate(f"{RA}/nhieu_trang.pdf", pagesize=A5, title="Người giữ thư viện", author="Thử", leftMargin=46, rightMargin=46, topMargin=46, bottomMargin=44)
    d.addPageTemplates(PageTemplate("a", [Frame(d.leftMargin, d.bottomMargin, d.width, d.height, 0, 0, 0, 0)], onPage=trang))
    class Moc(Paragraph):
        def draw(self):
            k = f"m{id(self)}"; self.canv.bookmarkPage(k); self.canv.addOutlineEntry(self.ten, k, self.cap); super().draw()
    def moc(t, s, cap):
        p = Moc(t, s); p.ten = t; p.cap = cap; return p
    x = []
    for i in range(1, 7):
        x.append(moc(f"Chương {i}: Mùa sương thứ {i}", H1, 0))
        for j in range(1, 4):
            x.append(moc(f"{i}.{j} Chuyện kể bên bếp lửa", H2, 1))
            for _ in range(4): x.append(Paragraph(doan(random.randint(3, 7)), ST))
        x.append(PageBreak())
    d.build(x)

def hai_cot():
    d = BaseDocTemplate(f"{RA}/hai_cot.pdf", pagesize=A4, title="Bài báo hai cột", leftMargin=50, rightMargin=50, topMargin=60, bottomMargin=60)
    w = (A4[0] - 100 - 20) / 2
    dau = 90
    d.addPageTemplates([PageTemplate("dau", [Frame(50, A4[1] - 60 - dau, A4[0] - 100, dau, 0, 0, 0, 0), Frame(50, 60, w, A4[1] - 130 - dau, 0, 0, 0, 0), Frame(70 + w, 60, w, A4[1] - 130 - dau, 0, 0, 0, 0)]),
                        PageTemplate("sau", [Frame(50, 60, w, A4[1] - 120, 0, 0, 0, 0), Frame(70 + w, 60, w, A4[1] - 120, 0, 0, 0, 0)])])
    s = ParagraphStyle("c", parent=ST, fontName="Serif", fontSize=9.5, leading=13)
    x = [Paragraph("Ảnh hưởng của độ ẩm tới giấy dó", H1), Paragraph("Nhóm nghiên cứu bảo quản tài liệu", ParagraphStyle("g", parent=ST, alignment=1)), NextPageTemplate("sau"), FrameBreak()]
    for i in range(1, 8):
        x.append(Paragraph(f"{i}. Phần thứ {i}", ParagraphStyle("h", fontName="Dam", fontSize=12, leading=16, spaceBefore=8, spaceAfter=4)))
        for _ in range(3): x.append(Paragraph(doan(6), s))
    d.build(x)

def bang():
    d = BaseDocTemplate(f"{RA}/bang.pdf", pagesize=A4, title="Bảng")
    d.addPageTemplates(PageTemplate("a", [Frame(50, 50, A4[0] - 100, A4[1] - 100)]))
    t = [["Hạng mục", "Đơn vị", "Khối lượng", "Đơn giá"]] + [[n, u, f"{random.randint(1, 900)},5", f"{random.randint(10, 999)}.000"] for n, u in
         [("Bê tông móng", "m³"), ("Cốt thép dầm", "kg"), ("Xây tường gạch", "m²"), ("Trát trong nhà", "m²"), ("Sơn ngoài trời", "m²"), ("Lát nền gỗ", "m²")]]
    x = [Paragraph("Bảng khối lượng", H1), Paragraph(doan(4), ST), Spacer(1, 12),
         Table(t, colWidths=[170, 70, 110, 110], style=TableStyle([("FONT", (0, 0), (-1, -1), "Thuong", 10), ("FONT", (0, 0), (-1, 0), "Dam", 10), ("GRID", (0, 0), (-1, -1), 0.6, colors.black), ("BACKGROUND", (0, 0), (-1, 0), colors.lightgrey), ("ALIGN", (2, 0), (-1, -1), "RIGHT")])),
         Spacer(1, 12), Paragraph(doan(5), ST)]
    d.build(x)

def anh_mau(w=900, h=600):
    y, x = np.mgrid[0:h, 0:w]
    a = np.zeros((h, w, 3), np.uint8)
    a[..., 0] = x * 255 // w; a[..., 1] = y * 255 // h; a[..., 2] = ((x // 40 + y // 40) % 2) * 200
    im = Image.fromarray(a); d = ImageDraw.Draw(im)
    d.ellipse((w // 3, h // 4, w * 2 // 3, h * 3 // 4), fill=(250, 240, 200), outline=(0, 0, 0), width=6)
    d.text((w // 3 + 60, h // 2 - 40), "Ảnh thử", font=ImageFont.truetype(f"{PH}/BeVietnamPro-ExtraBold.ttf", 54), fill=(20, 20, 20))
    return im

def anh():
    im = anh_mau(); im.save(f"{RA}/_a.jpg", quality=85)
    rgba = im.resize((300, 200)).convert("RGBA"); m = Image.new("L", (300, 200), 0); ImageDraw.Draw(m).ellipse((5, 5, 295, 195), fill=255); rgba.putalpha(m.filter(ImageFilter.GaussianBlur(6))); rgba.save(f"{RA}/_b.png")
    im.quantize(16).save(f"{RA}/_c.png"); im.convert("1").save(f"{RA}/_d.png")
    c = canvas.Canvas(f"{RA}/anh.pdf", pagesize=A4)
    c.setFont("Dam", 18); c.drawString(60, 790, "Hình ảnh và nét vẽ")
    c.drawImage(f"{RA}/_a.jpg", 60, 560, 300, 200)
    c.setFillGray(0.7); c.rect(60, 330, 480, 210, fill=1, stroke=0)
    c.drawImage(f"{RA}/_b.png", 70, 335, 300, 200, mask="auto")
    c.drawImage(f"{RA}/_c.png", 380, 640, 160, 106); c.drawImage(f"{RA}/_d.png", 380, 345, 150, 100)
    c.saveState(); c.translate(470, 520); c.rotate(30); c.drawImage(f"{RA}/_a.jpg", -40, -27, 80, 54); c.restoreState()
    c.setFillColorCMYK(0.8, 0.1, 0, 0.2); c.circle(120, 260, 40, fill=1, stroke=1)
    c.setFillColorRGB(0.9, 0.3, 0.1); c.setLineWidth(5); c.setDash(12, 5); c.rect(190, 215, 90, 90, fill=1); c.setDash()
    c.setLineJoin(1); c.setLineCap(1); p = c.beginPath(); p.moveTo(310, 220); p.lineTo(350, 300); p.lineTo(390, 220); p.curveTo(420, 180, 460, 320, 520, 230); c.drawPath(p)
    c.saveState(); p = c.beginPath(); p.circle(160, 120, 60); c.clipPath(p, stroke=0); c.linearGradient(100, 60, 220, 180, (colors.red, colors.yellow, colors.black)); c.restoreState()
    c.saveState(); p = c.beginPath(); p.rect(260, 60, 120, 120); c.clipPath(p, stroke=0); c.radialGradient(320, 120, 60, (colors.white, colors.darkblue)); c.restoreState()
    for i in range(12): c.setLineWidth(0.1 + i * 0.25); c.line(400, 60 + i * 10, 540, 60 + i * 10)
    c.showPage(); c.save()

def trang_chu_anh(w=1654, h=2339, mode="L"):
    im = Image.new("L", (w, h), 255); d = ImageDraw.Draw(im); f = ImageFont.truetype(f"{PH}/Literata.ttf", 40)
    y = 150
    while y < h - 200:
        d.text((150, y), " ".join(random.choice(CAU).split()[:11]), font=f, fill=0); y += 62
    return im

def quet():
    c = canvas.Canvas(f"{RA}/quet.pdf", pagesize=A4)
    for i in range(3):
        trang_chu_anh().save(f"{RA}/_q.jpg", quality=60)
        c.drawImage(f"{RA}/_q.jpg", 0, 0, A4[0], A4[1]); c.showPage()
        os.replace(f"{RA}/_q.jpg", f"{RA}/_q{i}.jpg")
    c.save()

def fax():
    """CCITT: G4, G3 một chiều, G3 hai chiều, lấy dữ liệu nén từ TIFF của Pillow."""
    from PIL import TiffImagePlugin
    im = trang_chu_anh(1728, 2200).convert("1", dither=0)
    pdf = pikepdf.new()
    for ten, nen, k in (("G4", "group4", -1), ("G3", "group3", 0)):
        b = io.BytesIO(); TiffImagePlugin.STRIP_SIZE = 1 << 30; im.save(b, "TIFF", compression=nen); b.seek(0)
        t = Image.open(b); off, cnt = t.tag_v2[273][0], t.tag_v2[279][0]; assert len(t.tag_v2[273]) == 1
        ph = t.tag_v2.get(262); raw = b.getvalue()[off:off + cnt]
        fo = t.tag_v2.get(266, 1)
        if fo == 2: raw = bytes(int(f"{x:08b}"[::-1], 2) for x in raw)
        st = pikepdf.Stream(pdf, raw); st.Type = pikepdf.Name.XObject; st.Subtype = pikepdf.Name.Image; st.Width = 1728; st.Height = 2200; st.BitsPerComponent = 1; st.ColorSpace = pikepdf.Name.DeviceGray
        st.Filter = pikepdf.Name.CCITTFaxDecode; st.DecodeParms = pikepdf.Dictionary(K=k, Columns=1728, Rows=2200, BlackIs1=(ph == 1))
        pg = pdf.add_blank_page(page_size=(595, 842)); pg.Resources = pikepdf.Dictionary(XObject=pikepdf.Dictionary(I=pdf.make_indirect(st))); pg.Contents = pdf.make_stream(b"q 595 0 0 842 0 0 cm /I Do Q")
    pdf.save(f"{RA}/fax.pdf")

def xoay():
    p = pikepdf.open(f"{RA}/nhieu_trang.pdf")
    q = pikepdf.new()
    for i, r in enumerate((0, 90, 180, 270)):
        q.pages.append(p.pages[i]); q.pages[-1].Rotate = r
    q.pages.append(p.pages[4]); q.pages[-1].CropBox = [60, 100, 360, 500]
    q.save(f"{RA}/xoay.pdf")

def bien_the():
    a = f"{RA}/nhieu_trang.pdf"
    with pikepdf.open(a) as p:
        p.save(f"{RA}/objstm.pdf", object_stream_mode=pikepdf.ObjectStreamMode.generate, compress_streams=True)
    with pikepdf.open(a) as p: p.save(f"{RA}/tuyen_tinh.pdf", linearize=True, object_stream_mode=pikepdf.ObjectStreamMode.generate)
    for ten, R, kw in (("rc4_40", 2, dict(aes=False, metadata=False)), ("rc4_128", 3, dict(aes=False, metadata=False)), ("aes_128", 4, dict(aes=True)), ("aes_256", 6, dict(aes=True))):
        with pikepdf.open(a) as p: p.save(f"{RA}/ma_{ten}.pdf", encryption=pikepdf.Encryption(owner="chu", user="", R=R, **kw))
    for ten, R in (("rc4", 3), ("aes_256", 6)):
        with pikepdf.open(a) as p: p.save(f"{RA}/khoa_{ten}.pdf", encryption=pikepdf.Encryption(owner="chu", user="bimat", R=R, aes=R > 3, metadata=R > 3))
    b = open(a, "rb").read(); open(f"{RA}/tang_dan.pdf", "wb").write(b)
    d = fitz.open(f"{RA}/tang_dan.pdf"); d[0].insert_text((60, 560), "Them sau khi luu", fontsize=14); d.saveIncr(); d.close()
    d = fitz.open(f"{RA}/tang_dan.pdf"); d.delete_page(1); d.saveIncr(); d.close()
    i = b.rfind(b"startxref"); open(f"{RA}/mat_xref.pdf", "wb").write(b[:b.rfind(b"xref", 0, i)])
    open(f"{RA}/sai_startxref.pdf", "wb").write(b[:i] + b"startxref\n12345\n%%EOF")
    open(f"{RA}/rac_dau.pdf", "wb").write(b"RAC\r\n" * 60 + b)
    open(f"{RA}/cat_cut.pdf", "wb").write(b[:len(b) * 2 // 3])
    open(f"{RA}/khong_phai.pdf", "wb").write(random.randbytes(5000)); open(f"{RA}/rong.pdf", "wb").close()

def t1_font():
    """Phông Type1 nhỏ dựng từ TTF: có eexec, lenIV, Subrs, seac, hsbw/rlineto/rrcurveto."""
    from fontTools.ttLib import TTFont as F
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    f = F(f"{PH}/BeVietnamPro-Regular.ttf"); gs = f.getGlyphSet(); cm = f.getBestCmap(); tl = 1000 / f["head"].unitsPerEm
    def ma(b, r):
        o = bytearray()
        for x in b: c = x ^ (r >> 8); o.append(c); r = ((c + r) * 52845 + 22719) & 0xFFFF
        return bytes(o)
    def so(v):
        v = int(v)
        if -107 <= v <= 107: return bytes([v + 139])
        if 108 <= v <= 1131: v -= 108; return bytes([(v >> 8) + 247, v & 255])
        if -1131 <= v <= -108: v = -v - 108; return bytes([(v >> 8) + 251, v & 255])
        return b"\xff" + (v & 0xFFFFFFFF).to_bytes(4, "big")
    def glyph(ch):
        n = cm[ord(ch)]; pen = DecomposingRecordingPen(gs); gs[n].draw(pen); w = round(gs[n].width * tl)
        o = so(0) + so(w) + bytes([13]); cur = [0, 0]
        def rel(p): x, y = round(p[0] * tl), round(p[1] * tl); r = (x - cur[0], y - cur[1]); cur[:] = [x, y]; return so(r[0]) + so(r[1])
        for l, a in pen.value:
            if l == "moveTo": o += rel(a[0]) + bytes([21]); vt = a[0]
            elif l == "lineTo": o += rel(a[0]) + bytes([5]); vt = a[0]
            elif l == "qCurveTo":
                pts = list(a); q = []
                for i in range(len(pts) - 1):
                    e = pts[i + 1] if i == len(pts) - 2 else ((pts[i][0] + pts[i + 1][0]) / 2, (pts[i][1] + pts[i + 1][1]) / 2); q.append((pts[i], e))
                for c, e in q:
                    c1 = (vt[0] + 2 / 3 * (c[0] - vt[0]), vt[1] + 2 / 3 * (c[1] - vt[1])); c2 = (e[0] + 2 / 3 * (c[0] - e[0]), e[1] + 2 / 3 * (c[1] - e[1]))
                    o += rel(c1) + rel(c2) + rel(e) + bytes([8]); vt = e
            elif l == "closePath": o += bytes([9])
        return o + bytes([14])
    ten = {"space": " ", "A": "A", "a": "a", "b": "b", "c": "c", "e": "e", "g": "g", "h": "h", "i": "i", "n": "n", "o": "o", "t": "t", "u": "u", "T": "T", "V": "V", "acute": "´", "ecircumflexdotbelow": "ệ", "abrevehookabove": "ẳ", "ohornacute": "ớ", "dcroat": "đ"}
    cs = {k: glyph(v) for k, v in ten.items()}
    cs[".notdef"] = so(0) + so(500) + bytes([13, 14])
    cs["aacute"] = so(0) + so(560) + bytes([13]) + so(0) + so(150) + so(0) + so(97) + so(194) + bytes([12, 6])   # seac: a + acute
    pr = b"dup /Private 8 dict dup begin /RD {string currentfile exch readstring pop} executeonly def /ND {noaccess def} executeonly def /NP {noaccess put} executeonly def /BlueValues [] def /password 5839 def /lenIV 4 def /Subrs 4 array\n"
    for i, s in enumerate((bytes([142, 139, 12, 16, 12, 17, 12, 17, 12, 33, 11]), bytes([139, 140, 12, 16, 11]), bytes([139, 141, 12, 16, 11]), bytes([11]))):
        e = ma(b"\0\0\0\0" + s, 4330); pr += b"dup %d %d RD " % (i, len(e)) + e + b" NP\n"
    pr += b"ND 2 index /CharStrings %d dict dup begin\n" % len(cs)
    for k, v in cs.items(): e = ma(b"\0\0\0\0" + v, 4330); pr += b"/%s %d RD " % (k.encode(), len(e)) + e + b" ND\n"
    pr += b"end end readonly put noaccess put dup /FontName get exch definefont pop mark currentfile closefile\n"
    dau = b"%!PS-AdobeFont-1.0: ThuT1\n11 dict begin /FontInfo 1 dict dup begin end readonly def /FontName /ThuT1 def /PaintType 0 def /FontType 1 def /FontMatrix [0.001 0 0 0.001 0 0] readonly def /Encoding StandardEncoding def /FontBBox {-200 -300 1200 1100} readonly def currentdict end currentfile eexec\n"
    e = ma(b"\0\0\0\0" + pr, 55665); cuoi = b"0" * 64 + b"\ncleartomark\n"
    return dau, e, cuoi, {k: round(gs[cm[ord(v)]].width * tl) for k, v in ten.items()} | {"aacute": 560}

def tu_viet_tay():
    """Trang viết tay: Type1 + Differences tên chữ Việt, Type3, dấu rời, LZW, ASCII85, ASCIIHex, RunLength, form lồng, chữ dựng bằng TJ."""
    D, N, A = pikepdf.Dictionary, pikepdf.Name, pikepdf.Array
    p = pikepdf.new()
    dau, e, cuoi, wd = t1_font()
    ff = pikepdf.Stream(p, dau + e + cuoi); ff.Length1 = len(dau); ff.Length2 = len(e); ff.Length3 = len(cuoi)
    fd = p.make_indirect(D(Type=N.FontDescriptor, FontName=N.ThuT1, Flags=32, FontBBox=[-200, -300, 1200, 1100], ItalicAngle=0, Ascent=900, Descent=-250, CapHeight=700, StemV=80, FontFile=p.make_indirect(ff)))
    t = ["space", "A", "a", "b", "c", "e", "g", "h", "i", "n", "o", "t", "u", "T", "V", "aacute", "ecircumflexdotbelow", "abrevehookabove", "ohornacute", "dcroat"]
    f1 = p.make_indirect(D(Type=N.Font, Subtype=N.Type1, BaseFont=N.ThuT1, FirstChar=1, LastChar=len(t), Widths=[wd[x] for x in t], FontDescriptor=fd, Encoding=D(Type=N.Encoding, Differences=A([1] + [N("/" + x) for x in t]))))
    chu = {"space": " ", "aacute": "á", "ecircumflexdotbelow": "ệ", "abrevehookabove": "ẳ", "ohornacute": "ớ", "dcroat": "đ"}; bm = {chu.get(x, x): i + 1 for i, x in enumerate(t)}
    s1 = lambda s: "<" + "".join(f"{bm[c]:02x}" for c in s) + ">"
    # Type3: ô vuông và tam giác
    g1 = p.make_stream(b"600 0 0 0 500 500 d1 0 0 500 500 re f"); g2 = p.make_stream(b"600 0 d0 0.5 g 0 0 m 250 500 l 500 0 l f")
    f3 = p.make_indirect(D(Type=N.Font, Subtype=N.Type3, FontBBox=[0, 0, 600, 600], FontMatrix=[0.001, 0, 0, 0.001, 0, 0], FirstChar=65, LastChar=66, Widths=[600, 600], CharProcs=D(vuong=g1, tamgiac=g2), Encoding=D(Differences=[65, N.vuong, N.tamgiac]), Resources=D()))
    fh = p.make_indirect(D(Type=N.Font, Subtype=N.Type1, BaseFont=N.Helvetica, Encoding=N.WinAnsiEncoding)); fc = p.make_indirect(D(Type=N.Font, Subtype=N.Type1, BaseFont=N("/Courier-Bold"), Encoding=N.WinAnsiEncoding))
    fu = p.make_indirect(D(Type=N.Font, Subtype=N.TrueType, BaseFont=N.Arial, FirstChar=1, LastChar=4, Widths=[600, 600, 600, 600], Encoding=D(BaseEncoding=N.WinAnsiEncoding, Differences=[1, N.uni1EC7, N.u1EA3, N("/dong"), N.Dcroat])))
    con = p.make_stream(b"0.8 g 0 0 50 50 re f 0 g 10 10 30 30 re f"); con.Type = N.XObject; con.Subtype = N.Form; con.BBox = [0, 0, 50, 45]
    me = p.make_stream(b"q 1 0 0 1 10 10 cm /C Do Q q 0.7 0.7 -0.7 0.7 120 10 cm /C Do Q 0 0 200 90 re S"); me.Type = N.XObject; me.Subtype = N.Form; me.BBox = [0, 0, 200, 90]; me.Resources = D(XObject=D(C=con)); me.Matrix = [1, 0, 0, 1, 5, 5]
    def loc(ten, raw, w, h):
        s = pikepdf.Stream(p, raw); s.Type = N.XObject; s.Subtype = N.Image; s.Width = w; s.Height = h; s.BitsPerComponent = 8; s.ColorSpace = N.DeviceGray; s.Filter = N("/" + ten); return p.make_indirect(s)
    g = np.asarray(anh_mau(120, 80).convert("L")).tobytes()
    import base64
    a85 = base64.a85encode(g) + b"~>"; hx = g.hex().encode() + b">"
    rl = b"".join(bytes([len(g[i:i + 128]) - 1]) + g[i:i + 128] for i in range(0, len(g), 128)) + b"\x80"
    def lzw(b):
        o, nb, ra = 0, 0, bytearray()
        def day(v, k):
            nonlocal o, nb
            o = (o << k) | v; nb += k
            while nb >= 8: ra.append((o >> (nb - 8)) & 255); nb -= 8; o &= (1 << nb) - 1
        k = 9; day(256, k); t = {bytes([i]): i for i in range(256)}; n = 258; w = b""
        for x in b:
            y = w + bytes([x])
            if y in t: w = y; continue
            day(t[w], k); t[y] = n; n += 1
            if n == (1 << k) and k < 12: k += 1
            if n >= 4094: day(256, k); k = 9; t = {bytes([i]): i for i in range(256)}; n = 258
            w = bytes([x])
        day(t[w], k); day(257, k); day(0, 7); return bytes(ra)
    # bảng Lab, Separation, Indexed, chuyển sắc ở trang mẫu khác
    pg = p.add_blank_page(page_size=(595, 842))
    pg.Resources = D(Font=D(F1=f1, F3=f3, H=fh, C=fc, U=fu), XObject=D(M=me, I1=loc("ASCII85Decode", a85, 120, 80), I2=loc("ASCIIHexDecode", hx, 120, 80), I3=loc("RunLengthDecode", rl, 120, 80), I4=loc("LZWDecode", lzw(g), 120, 80)),
        ColorSpace=D(S=A([N.Separation, N.Do, N.DeviceCMYK, D(FunctionType=2, Domain=[0, 1], C0=[0, 0, 0, 0], C1=[0, 1, 1, 0], N=1)])))
    nd = f"""BT /F1 24 Tf 60 780 Td {s1('Tiệt đớn đá TV')} Tj 0 -30 Td [{s1('cho')} -300 {s1('biệt')} -300 {s1('ẳ ớ')}] TJ ET
BT /F3 30 Tf 60 690 Td (ABAB) Tj ET
BT /H 14 Tf 60 650 Td (Caf\\351 na\\357ve \\223quoted\\224 WinAnsi) Tj /C 12 Tf 0 -20 Td (Courier bold 123) Tj /U 14 Tf 0 -20 Td <01020304> Tj ET
q 1 0 0 1 60 500 cm /M Do Q
/S cs 1 scn 300 500 60 60 re f 0.3 scn 370 500 60 60 re f 0 g
q 120 0 0 80 60 380 cm /I1 Do Q q 120 0 0 80 190 380 cm /I2 Do Q q 120 0 0 80 320 380 cm /I3 Do Q q 120 0 0 80 450 380 cm /I4 Do Q
q 100 0 0 50 60 300 cm BI /W 4 /H 2 /BPC 8 /CS /G /F /AHx ID 00408000C0FF8020> EI Q
BT /H 30 Tf 1 Tr 200 310 Td (Vien chu) Tj 2 Tr 0.7 g 0 -34 Td (To va vien) Tj ET 0 g
q BT /H 60 Tf 7 Tr 60 220 Td (CLIP) Tj ET 0.2 g 60 215 100 60 re f 0.7 g 160 215 100 60 re f Q
BT /H 12 Tf 0.9 0.44 -0.44 0.9 400 200 Tm (Chu nghieng xoay) Tj ET
60 100 m 200 100 l 200 180 l 60 180 l h 90 120 m 170 120 l 170 160 l 90 160 l h f*"""
    pg.Contents = p.make_stream(nd.encode())
    p.save(f"{RA}/viet_tay.pdf")

def dau_roi():
    """Chữ Việt ghi bằng ký tự dấu rời (NFD) và ngắt dòng bằng gạch nối."""
    c = canvas.Canvas(f"{RA}/dau_roi.pdf", pagesize=A5); c.setFont("Serif", 12)
    for i, s in enumerate(CAU[:6]): c.drawString(40, 540 - i * 18, unicodedata.normalize("NFD", s)[:200])
    c.setFont("Thuong", 12)
    for i, s in enumerate(("The library keeper woke up before the morn-", "ing fog had lifted from the old tiled roof, con-", "sidering what to read first.")): c.drawString(40, 380 - i * 18, s)
    c.save()

def phang():
    """Bản không nén của vài mẫu: để phép phá chạm được vào nội dung trang, từ điển, phông."""
    for t in ("viet_tay", "anh", "bang", "dau_roi", "xoay"):
        with pikepdf.open(f"{RA}/{t}.pdf") as p: p.save(f"{RA}/phang_{t}.pdf", stream_decode_level=pikepdf.StreamDecodeLevel.generalized, compress_streams=False)

def lon():
    """Tệp ~300 MB: nhiều ảnh nhiễu không nén được, xen trang chữ."""
    c = canvas.Canvas(f"{RA}/lon.pdf", pagesize=A4, pageCompression=1)
    for i in range(3000):
        c.setFont("Thuong", 12); c.drawString(60, 780, f"Trang {i + 1}: " + CAU[i % 10]); c.showPage()
    c.save()
    d = pikepdf.open(f"{RA}/lon.pdf", allow_overwriting_input=True)
    for i in range(0, 3000, 100):
        s = d.make_stream(random.randbytes(10 * 1024 * 1024)); s.Type = pikepdf.Name.XObject; s.Subtype = pikepdf.Name.Image; s.Width = 3344; s.Height = 3135; s.BitsPerComponent = 8; s.ColorSpace = pikepdf.Name.DeviceGray
        pg = d.pages[i]; pg.Resources.XObject = pikepdf.Dictionary(N=s); pg.contents_add(d.make_stream(b"q 300 0 0 300 60 300 cm /N Do Q"))
    d.save(f"{RA}/lon.pdf", compress_streams=False)

for f in (nhieu_trang, hai_cot, bang, anh, quet, fax, xoay, bien_the, tu_viet_tay, dau_roi, phang): f()
if "--lon" in sys.argv: lon()
for t in ("_a.jpg", "_b.png", "_c.png", "_d.png", "_q0.jpg", "_q1.jpg", "_q2.jpg"):   # chỉ dọn tệp tạm do chính script này tạo
    if os.path.exists(f"{RA}/{t}"): os.remove(f"{RA}/{t}")
print(len(os.listdir(RA)), "tệp mẫu")
