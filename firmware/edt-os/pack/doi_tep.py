"""Đổi mọi loại tệp sang dạng Kính giấy đọc được, rồi đặt vào đúng thư mục của thẻ nhớ.
  doi_tep.py --o-the             in JSON các ổ tháo rời là thẻ của máy đọc sách
  doi_tep.py <tệp hoặc thư mục> … --ra <thư mục thẻ> [--giu-doc] [--fps 5] [--anh Anh|TheNhanh] [--xam 16|8|4|2] [--co tu|1|1.5|2] [--tp 0|1] [--tam <thư mục nháp>]
  xam: số mức xám. co: độ phân giải so với màn 684 × 1216. tp: 1 là tự chỉnh sáng tối cho hợp giấy điện tử.
In mỗi dòng một JSON: {"chu", "phan"} khi đang làm; {"ra": [[đường, cỡ]], "loai", "nhac"} cho từng món xong; {"loi"} khi hỏng.
Tệp gốc chỉ đọc. Trên thẻ chỉ thêm tệp mới: trùng tên mà khác nội dung thì thêm số vào cuối tên.
"""
import argparse, hashlib, html, json, os, re, shutil, subprocess, sys, tempfile, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path, PurePosixPath
from urllib.parse import unquote
import xml.etree.ElementTree as ET

import doi_phim

ANH = set(".jpg .jpeg .png .webp .gif .bmp .tif .tiff .heic .heif .avif .jp2 .jfif".split())
TIENG = set(".mp3 .wav .m4a .m4b .aac .flac .ogg .oga .opus .wma .aiff .aif .amr .ac3 .mka .ape .wv".split())
PHIM = doi_phim.DUOI | set(".mpg .mpeg .3gp .vob .m2ts .ogv".split())
GOI = set(".cbz .cbr .cb7 .cbt .zip .rar .7z .tar".split())
PANDOC = {".odt": "odt", ".rtf": "rtf", ".html": "html", ".htm": "html", ".xhtml": "html", ".fb2": "fb2", ".csv": "csv", ".tsv": "tsv", ".tex": "latex", ".ipynb": "ipynb", ".org": "org", ".rst": "rst"}
OFFICE = {".doc": "word", ".docm": "word", ".dot": "word", ".ppt": "ppt", ".pptx": "ppt", ".pps": "ppt", ".ppsx": "ppt", ".xls": "excel", ".xlsx": "excel", ".xlsm": "excel", ".xlsb": "excel"}
KINDLE = {".mobi", ".azw", ".azw3", ".prc"}
CAO, RONG = 1824, 1368          # trang truyện: gấp rưỡi chiều cao màn, đủ để phóng to mà lật vẫn nhanh
MAN_W, MAN_H = 684, 1216
EM = 0x08000000 if os.name == "nt" else 0   # không bật cửa sổ đen
BAY_ZIP = shutil.which("7z") or r"C:\Program Files\7-Zip\7z.exe"


class Loi(Exception):
    """Lỗi có câu giải thích cho người dùng."""


def noi(**k):
    print(json.dumps(k, ensure_ascii=False), flush=True)


def chay(*lenh, **k):
    r = subprocess.run([str(x) for x in lenh], capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=EM, **k)
    if r.returncode:
        ca = (r.stderr + "\n" + r.stdout).strip(); e = Loi(ca.splitlines()[-1][:300] if ca else f"{Path(str(lenh[0])).stem} dừng với mã {r.returncode}"); e.ca = ca; raise e
    return r.stdout


def theo_so(s):
    return [(0, int(x), "") if x.isdigit() else (1, 0, x.lower()) for x in re.split(r"(\d+)", str(s)) if x]


def sach_ten(s):
    s = re.sub(r"\s+", " ", re.sub(r'[\x00-\x1f<>:"/\\|?*]', " ", s)).strip(" .")
    while len(s.encode()) > 150: s = s[:-1]
    return s.strip(" .") or "Không tên"


class The:
    """Thư mục thẻ nhớ đích; ghi ra tệp tạm rồi mới đổi tên."""
    def __init__(self, goc):
        self.goc = Path(goc); self.goc.mkdir(parents=True, exist_ok=True)

    def dat(self, tep, thu_muc, ten):
        tep = Path(tep); co = tep.stat().st_size
        if not co: raise Loi("đổi ra tệp rỗng")
        if co >= 4 << 30: raise Loi("tệp đổi ra từ 4 GB trở lên, thẻ FAT32 không chứa được")
        if shutil.disk_usage(self.goc).free < co + (8 << 20): raise Loi("nơi nhận đã đầy")
        d = self.goc / thu_muc; d.mkdir(parents=True, exist_ok=True)
        than, duoi = sach_ten(Path(ten).stem) if Path(ten).suffix else sach_ten(ten), tep.suffix.lower()
        for i in range(1, 1000):
            f = d / (than + (f" ({i})" if i > 1 else "") + duoi)
            if not f.exists(): break
            if f.stat().st_size == co and bam(f) == bam(tep): return [f.relative_to(self.goc).as_posix(), co]
        tam = f.with_name(f".{f.stem[:40]}.dang")
        try: shutil.copyfile(tep, tam); os.replace(tam, f)
        finally: tam.unlink(missing_ok=True)
        return [f.relative_to(self.goc).as_posix(), co]


def bam(f):
    with open(f, "rb") as g: return hashlib.file_digest(g, "sha256").digest()


# ---------------------------------------------------------------- ảnh và truyện tranh

def mo_anh(nguon):
    """Mở ảnh, xoay theo máy chụp, đặt lên nền trắng, đổi sang xám."""
    from PIL import Image, ImageOps
    try:
        import pillow_heif; pillow_heif.register_heif_opener()
    except ImportError: pass
    Image.MAX_IMAGE_PIXELS = 400_000_000
    im = ImageOps.exif_transpose(Image.open(nguon))
    if im.mode in ("RGBA", "LA", "PA") or "transparency" in im.info:
        im = im.convert("RGBA"); nen = Image.new("RGBA", im.size, "white"); nen.alpha_composite(im); im = nen
    return im.convert("L")


def chinh_anh(im, o, trang=False):
    """Đưa ảnh xám về cỡ và số mức xám hợp với máy, trả về (dữ liệu, đuôi tệp). trang: trang truyện, xếp trọn trong màn; ảnh lẻ thì phủ kín màn."""
    import io, math
    from PIL import Image, ImageFilter, ImageStat
    xam, co, tp = int(getattr(o, "xam", 16)), getattr(o, "co", "tu"), str(getattr(o, "tp", "0")) == "1"
    he = float(co) if co != "tu" else 1; w, h = im.size
    if trang:
        r, c = (RONG, CAO) if co == "tu" else (MAN_W * he, MAN_H * he)
        if w > h * 1.15: r *= 2                      # trang đôi giữ to hơn để còn phóng
        k = min(1, r / w, c / h)
    else: k = min(1, max(MAN_W * he / w, MAN_H * he / h), MAN_W * he * 4 / w, MAN_H * he * 4 / h)
    if k < 1: im = im.resize((max(1, round(w * k)), max(1, round(h * k))), Image.LANCZOS)
    if tp:
        # kéo giãn có chừng: nền phẳng màu giữa vẫn phải là màu giữa, không bị đẩy thành đen hay trắng
        hs = im.histogram(); n = sum(hs) * .005; lo = hi = 0; d = 0
        for lo in range(256):
            d += hs[lo]
            if d > n: break
        d = 0
        for hi in range(255, -1, -1):
            d += hs[hi]
            if d > n: break
        lo, hi = min(lo, 40), max(hi, 200); im = im.point([max(0, min(255, round((v - lo) * 255 / (hi - lo)))) for v in range(256)]); tb = ImageStat.Stat(im).mean[0] / 255
        if 0 < tb < .4: g = max(.55, math.log(.4) / math.log(tb)); im = im.point([round(255 * (v / 255) ** g) for v in range(256)])
        im = im.filter(ImageFilter.UnsharpMask(1, 60, 2))
    b = io.BytesIO()
    if xam >= 16: im.save(b, "JPEG", quality=86, optimize=True); return b.getvalue(), ".jpg"   # để đủ 256 mức, máy tự rải về 16 mức đúng cỡ đang hiện
    if xam == 2: im.convert("1").save(b, "PNG", optimize=True); return b.getvalue(), ".png"
    bang = Image.new("P", (1, 1)); bang.putpalette([round(i * 255 / (xam - 1)) for i in range(xam) for _ in range(3)])
    im.convert("RGB").quantize(palette=bang, dither=Image.Dither.FLOYDSTEINBERG).save(b, "PNG", optimize=True, bits=4 if xam > 4 else 2); return b.getvalue(), ".png"


def cat_dai(im):
    """Truyện cuộn dọc: cắt thành từng trang vừa màn, ưu tiên cắt ở dải trống giữa hai khung."""
    import numpy as np
    w, h = im.size
    if h < w * 2.6: return [im]
    a = np.asarray(im, dtype=np.int16); lech = a.max(1) - a.min(1); trang, y, cao = [], 0, int(w * 16 / 9)
    while h - y > cao * 1.25:
        tu, den = y + int(cao * .62), min(h - 1, y + int(cao * 1.12)); v = lech[tu:den]
        trong = np.flatnonzero(v <= 14)
        c = tu + int(trong[np.argmin(np.abs(trong - (cao - (tu - y))))]) if len(trong) else y + cao
        trang.append(im.crop((0, y, w, c))); y = c
    trang.append(im.crop((0, y, w, h)))
    return [t for t in trang if t.size[1] > 8 and (lambda e: e[1] - e[0] > 14)(t.getextrema())] or [im]


def trang_xam(f, o=None):
    """Một ảnh nguồn thành một hay nhiều trang xám."""
    return [chinh_anh(t, o, True) for t in cat_dai(mo_anh(f))]


def dong_cbz(ds, tam, ten, the, thu_muc, nhan, o=None):
    ds = sorted(ds, key=theo_so); f = tam / "truyen.cbz"; n = hong = 0
    with zipfile.ZipFile(f, "w", zipfile.ZIP_STORED) as z, ThreadPoolExecutor(4) as p:
        def lam(x):
            try: return trang_xam(x, o)
            except Exception: return None
        for i in range(0, len(ds), 16):              # từng mẻ, để truyện dài không ngốn RAM
            for k, r in enumerate(p.map(lam, ds[i:i + 16])):
                if r is None: hong += 1; continue
                for b, e in r: n += 1; z.writestr(f"{n:04}{e}", b)
                noi(chu=f"{nhan}: trang {i + k + 1}/{len(ds)}", phan=(i + k + 1) / len(ds))
    if not n: raise Loi("không mở được ảnh nào")
    r = the.dat(f, thu_muc, ten + ".cbz"); f.unlink()
    noi(loai="Truyện tranh", ra=[r], nhac=f"{n} trang" + (f", bỏ {hong} ảnh hỏng" if hong else ""))


def cac_anh(d):
    return [f for f in Path(d).rglob("*") if f.is_file() and f.suffix.lower() in ANH and not f.name.startswith(".") and "__MACOSX" not in f.parts]


def truyen(d, ten, tam, the, o=None):
    """Thư mục ảnh thành truyện; mỗi thư mục con là một tập."""
    tap = {}
    for f in cac_anh(d): tap.setdefault(f.parent, []).append(f)
    if len(tap) == 1: return dong_cbz(next(iter(tap.values())), tam, ten, the, "Truyen", ten, o)
    for t in sorted(tap, key=lambda x: theo_so(x.relative_to(d))):
        r = " ".join(t.relative_to(d).parts) or ten; dong_cbz(tap[t], tam, r, the, f"Truyen/{sach_ten(ten)}", r, o)


def mac_dinh(o): return (int(o.xam), o.co, str(o.tp)) == (16, "tu", "0")


def cbz_dung_ngay(f):
    """CBZ mà máy mở thẳng được: ảnh JPEG hoặc PNG, không quá to, không phải dải cuộn."""
    from PIL import Image
    try:
        with zipfile.ZipFile(f) as z:
            v = [i for i in z.infolist() if Path(i.filename).suffix.lower() in ANH]
            if not v or any(i.flag_bits & 1 or i.compress_type not in (0, 8) for i in z.infolist()): return False
            for i in v:
                with z.open(i) as g: im = Image.open(g); w, h = im.size
                if im.format not in ("JPEG", "PNG") or max(w / 1400, h / 2000) > 1 or h > w * 2.6: return False
        return True
    except Exception: return False


def goi_nen(f, ten, tam, the, o):
    if f.suffix.lower() == ".cbz" and mac_dinh(o) and cbz_dung_ngay(f):
        return noi(loai="Truyện tranh", ra=[the.dat(f, "Truyen", ten + ".cbz")], nhac="máy đọc thẳng được, giữ nguyên")
    d = tam / "mo"; d.mkdir(); noi(chu=f"{ten}: đang mở gói", phan=0)
    if not Path(BAY_ZIP).exists(): raise Loi("máy tính chưa có 7-Zip để mở gói này")
    try: chay(BAY_ZIP, "x", "-y", "-p", "-bd", f"-o{d}", f)
    except Loi as e: raise Loi("gói có mật khẩu" if re.search("password|encrypted", e.ca, re.I) else "gói nén bị hỏng hoặc không mở được")
    con = list(d.iterdir())
    goc = con[0] if len(con) == 1 and con[0].is_dir() else d
    if f.suffix.lower().startswith(".cb") and cac_anh(goc): return truyen(goc, ten, tam, the, o)
    thu_muc(goc, ten, tam, the, o)


# ---------------------------------------------------------------- chữ

TCVN3 = (lambda v: {**dict(zip(v[1::2], v[::2])), "\xad": "ư"})("à µ á ¸ ả ¶ ã · ạ ¹ ă ¨ ằ » ắ ¾ ẳ ¼ ẵ ½ ặ Æ â © ầ Ç ấ Ê ẩ È ẫ É ậ Ë đ ® è Ì é Ð ẻ Î ẽ Ï ẹ Ñ ê ª ề Ò ế Õ ể Ó ễ Ô ệ Ö ì × í Ý ỉ Ø ĩ Ü ị Þ ò ß ó ã ỏ á õ â ọ ä ô « ồ å ố è ổ æ ỗ ç ộ é ơ ¬ ờ ê ớ í ở ë ỡ ì ợ î ù ï ú ó ủ ñ ũ ò ụ ô ừ õ ứ ø ử ö ữ ÷ ự ù ỳ ú ý ý ỷ û ỹ ü ỵ þ Đ § Ă ¡ Â ¢ Ê £ Ô ¤ Ơ ¥ Ư ¦".split())
DAU_VNI = {"ù": "\u0301", "ø": "\u0300", "û": "\u0309", "õ": "\u0303", "ï": "\u0323", "â": "\u0302", "ê": "\u0306", "á": "\u0302\u0301", "à": "\u0302\u0300", "å": "\u0302\u0309", "ã": "\u0302\u0303", "ä": "\u0302\u0323", "é": "\u0306\u0301", "è": "\u0306\u0300", "ú": "\u0306\u0309", "ü": "\u0306\u0303", "ë": "\u0306\u0323"}
VNI_LE = {"ñ": "đ", "Ñ": "Đ", "ô": "ơ", "Ô": "Ơ", "ö": "ư", "Ö": "Ư", "í": "í", "ì": "ì", "æ": "ỉ", "ó": "ĩ", "ò": "ị", "î": "ỵ", "Í": "Í", "Ì": "Ì", "Æ": "Ỉ", "Ó": "Ĩ", "Ò": "Ị", "Î": "Ỵ"}
HAY = re.compile(r"\b(và|của|là|không|có|được|một|người|những|trong|cho|với|đã|này|để|khi|như|các)\b", re.I)


def vni(s):
    import unicodedata
    s = re.sub(r"([aeouyôöAEOUYÔÖ])([ùøûõïâêáàåãäéèúüëÙØÛÕÏÂÊÁÀÅÃÄÉÈÚÜË])", lambda m: VNI_LE.get(m[1], m[1]) + DAU_VNI[m[2].lower()], s)
    return unicodedata.normalize("NFC", re.sub("[" + "".join(VNI_LE) + "]", lambda m: VNI_LE[m[0]], s))


def giai_ma(b):
    """Đọc chữ của tệp văn bản mọi bảng mã hay gặp ở Việt Nam. Trả về (chữ, tên bảng mã nếu phải đổi)."""
    import unicodedata
    for bom, ma in ((b"\xef\xbb\xbf", "utf-8-sig"), (b"\xff\xfe", "utf-16"), (b"\xfe\xff", "utf-16")):
        if b.startswith(bom): return b.decode(ma, "replace"), None if ma == "utf-8-sig" else "UTF-16"
    try:
        s = b.decode("utf-8")
        if "\0" not in s: return s, None
    except UnicodeDecodeError: pass
    if b[1::2].count(0) > len(b) * .3: return b.decode("utf-16-le", "replace"), "UTF-16"
    l1 = b.decode("latin-1")
    ung = [(unicodedata.normalize("NFC", b.decode("cp1258", "replace")), "Windows-1258"), (l1.translate(str.maketrans(TCVN3)), "TCVN3"), (vni(b.decode("cp1252", "replace")), "VNI"), (b.decode("cp1252", "replace"), "Windows-1252")]
    return max(ung, key=lambda u: len(HAY.findall(u[0])))


def chu(f, ten, tam, the):
    s, ma = giai_ma(f.read_bytes()); s = s.replace("\r\n", "\n").replace("\r", "\n")
    if not s.strip(): raise Loi("tệp không có chữ")
    g = tam / ("chu" + (".md" if f.suffix.lower() in (".md", ".markdown") else ".txt")); g.write_text(s, encoding="utf-8", newline="\n")
    noi(loai="Tài liệu", ra=[the.dat(g, "TaiLieu", ten + g.suffix)], nhac=f"đổi bảng mã {ma} sang Unicode" if ma else None)


def pandoc(f, tu, ten, tam, the):
    if not shutil.which("pandoc"): raise Loi("máy tính chưa có Pandoc để đổi loại tài liệu này")
    if f.suffix.lower() in (".html", ".htm", ".csv", ".tsv", ".tex"):
        s, _ = giai_ma(f.read_bytes()); g = tam / f"vao{f.suffix}"
        g.write_text(re.sub(r"(?i)charset=[\w-]+", "charset=utf-8", s), encoding="utf-8"); f, goc = g, f.parent
    else: goc = f.parent
    ra = tam / "sach.epub"
    # Chặn đường ra mạng: trang web lưu về hay trỏ tới ảnh ở máy chủ khác.
    chan = {**os.environ, "http_proxy": "http://127.0.0.1:9", "https_proxy": "http://127.0.0.1:9"}
    chay("pandoc", "-f", tu, "-t", "epub3", "--split-level=2", "--metadata", f"title={ten}", "--metadata", "lang=vi", f"--resource-path={goc}", "-o", ra, f, env=chan)
    noi(loai="Tài liệu", ra=[the.dat(ra, "TaiLieu", ten + ".epub")], nhac="đổi sang EPUB")


VAN_PHONG = {
    "word": "$a=New-Object -ComObject Word.Application; $a.Visible=$false; $a.DisplayAlerts=0; $a.AutomationSecurity=3; try{ $d=$a.Documents.Open($v,$false,$true,$false); $d.SaveAs2($r,16); $d.Close(0) } finally { $a.Quit([ref]0) }",
    "excel": "$a=New-Object -ComObject Excel.Application; $a.Visible=$false; $a.DisplayAlerts=$false; $a.AutomationSecurity=3; try{ $d=$a.Workbooks.Open($v,0,$true); foreach($s in $d.Worksheets){ try{ $s.PageSetup.Zoom=$false; $s.PageSetup.FitToPagesWide=1; $s.PageSetup.FitToPagesTall=$false }catch{} }; $d.ExportAsFixedFormat(0,$r); $d.Close($false) } finally { $a.Quit() }",
    # PowerPoint chỉ có một tiến trình chung: người dùng đang mở thì không được tắt.
    "ppt": "$co=[bool](Get-Process POWERPNT -ErrorAction Ignore); $a=New-Object -ComObject PowerPoint.Application; $m=$a.AutomationSecurity; $a.AutomationSecurity=3; try{ $d=$a.Presentations.Open($v,-1,0,0); $d.SaveAs($r,32); $d.Close() } finally { $a.AutomationSecurity=$m; if(-not $co){ $a.Quit() } }",
}


def van_phong(f, kieu, ten, tam, the):
    ra = tam / ("vp.docx" if kieu == "word" else "vp.pdf"); noi(chu=f"{ten}: đang mở bằng Office", phan=0)
    lenh = f"$ErrorActionPreference='Stop'; $v=$env:DOI_VAO; $r=$env:DOI_RA; {VAN_PHONG[kieu]}"
    try: chay("powershell.exe", "-NoProfile", "-NonInteractive", "-Command", lenh, env={**os.environ, "DOI_VAO": str(f.resolve()), "DOI_RA": str(ra.resolve())}, timeout=240)
    except subprocess.TimeoutExpired: raise Loi("Office mở tệp này quá lâu")
    except Loi: raise Loi("Office không mở được tệp này, có thể vì có mật khẩu hoặc máy chưa cài Office")
    noi(loai="Tài liệu", ra=[the.dat(ra, "TaiLieu", ten + ra.suffix)], nhac="đổi sang " + ra.suffix[1:].upper())


def pdf(f, ten, tam, the, o=None):
    try: so = int(re.search(r"Pages:\s+(\d+)", chay("pdfinfo", f))[1])
    except (Loi, TypeError) as e: raise Loi("PDF có mật khẩu" if "assword" in getattr(e, "ca", "") else "PDF bị hỏng hoặc không mở được")
    n = min(so, 40); ky = len(re.sub(r"\s", "", chay("pdftotext", "-l", n, "-enc", "UTF-8", f, "-")))
    if ky / n >= 25: return noi(loai="Tài liệu", ra=[the.dat(f, "TaiLieu", ten + ".pdf")], nhac="máy đọc thẳng được, giữ nguyên")
    d = tam / "trang"; d.mkdir()
    def lam(i): chay("pdftoppm", "-jpeg", "-gray", "-scale-to-x", -1, "-scale-to-y", CAO, "-f", i, "-l", min(so, i + 7), f, d / "t")
    with ThreadPoolExecutor(3) as p:
        for k, _ in enumerate(p.map(lam, range(1, so + 1, 8))): noi(chu=f"{ten}: tách trang {min(so, k * 8 + 8)}/{so}", phan=min(1, (k * 8 + 8) / so) / 2)
    noi(chu="PDF này toàn ảnh nên đổi thành truyện tranh"); dong_cbz(cac_anh(d), tam, ten, the, "Truyen", ten, o); shutil.rmtree(d)


def epub(f, ten, tam, the, o=None):
    try:
        with zipfile.ZipFile(f) as z:
            if "META-INF/encryption.xml" in z.namelist() and re.search(rb"xmlenc#(aes|kw|rsa)", z.read("META-INF/encryption.xml")): raise Loi("sách có khoá bản quyền nên không đổi được")
            opf = ET.fromstring(z.read("META-INF/container.xml")).find(".//{*}rootfile").get("full-path"); g = ET.fromstring(z.read(opf)); o = "{http://www.idpf.org/2007/opf}"
            muc = {i.get("id"): i.get("href") for i in g.iter(o + "item")}; goc = PurePosixPath(opf).parent; so_chu, hinh, co = 0, [], set(z.namelist())
            for i in g.iter(o + "itemref"):
                p = goc / unquote(muc.get(i.get("idref"), "")); t = z.read(str(p)).decode("utf-8", "replace") if str(p) in co else ""
                so_chu += len(re.sub(r"\s", "", html.unescape(re.sub(r"(?is)<(style|script|head)\b.*?</\1>|<[^>]+>", "", t))))
                for m in re.finditer(r'(?i)<(?:img|image)\b[^>]*?(?:src|href)\s*=\s*["\']([^"\']+)', t):
                    q = os.path.normpath(str(p.parent / unquote(html.unescape(m[1])))).replace("\\", "/")
                    if q in co and q not in hinh: hinh.append(q)
            if len(hinh) >= 8 and so_chu < 40 * len(hinh):
                d = tam / "hinh"; d.mkdir()
                for k, q in enumerate(hinh): (d / f"{k:05}{PurePosixPath(q).suffix.lower() or '.jpg'}").write_bytes(z.read(q))
                return dong_cbz(cac_anh(d), tam, ten, the, "Truyen", ten, o)
    except (zipfile.BadZipFile, KeyError, AttributeError, ET.ParseError): raise Loi("EPUB bị hỏng")
    noi(loai="Tài liệu", ra=[the.dat(f, "TaiLieu", ten + ".epub")], nhac="máy đọc thẳng được, giữ nguyên")


def kindle(f, ten, tam, the):
    import logging; logging.disable(); from contextlib import redirect_stdout
    try:
        from loguru import logger; logger.remove()
        import mobi
        with redirect_stdout(sys.stderr): d, g = mobi.extract(str(f))
    except Exception as e: raise Loi("sách Kindle có khoá bản quyền nên không đổi được" if re.search("drm|encrypt", str(e), re.I) else "không mở được sách Kindle này")
    try: g = Path(g); {".epub": epub, ".pdf": pdf}.get(g.suffix.lower(), lambda *a: pandoc(g, "html", *a[1:]))(g, ten, tam, the)
    finally: shutil.rmtree(d, ignore_errors=True)


# ---------------------------------------------------------------- tiếng và phim

def ffmpeg(lenh, dai, nhan):
    """Chạy ffmpeg và báo phần đã xong."""
    p = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-nostdin", "-progress", "pipe:1", *map(str, lenh)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8", errors="replace", creationflags=EM)
    cuoi = -1
    for s in p.stdout:
        m = re.match(r"out_time_us=(\d+)", s)
        if m and dai and (q := min(1, int(m[1]) / 1e6 / dai)) - cuoi >= .01: cuoi = q; noi(chu=nhan, phan=q)
    e = p.stderr.read()
    if p.wait(): raise Loi((e.strip().splitlines() or ["ffmpeg dừng giữa chừng"])[-1][:300])


def tieng(f, ten, tam, the, thu_muc="Nghe/Nhac"):
    r = json.loads(chay("ffprobe", "-v", "error", "-show_entries", "stream=codec_type,codec_name,channels,sample_rate:format=duration,bit_rate", "-show_chapters", "-of", "json", f))
    a = next((s for s in r.get("streams", []) if s["codec_type"] == "audio"), None)
    if not a: raise Loi("tệp không có tiếng")
    dai, ch = float(r["format"].get("duration", 0)), r.get("chapters", [])
    if a["codec_name"] == "mp3" and f.suffix.lower() == ".mp3" and int(r["format"].get("bit_rate", 0)) <= 330_000 and len(ch) < 2:
        return noi(loai="Nghe", ra=[the.dat(f, thu_muc, ten + ".mp3")], nhac="máy nghe thẳng được, giữ nguyên")
    ma = ["-map", "0:a:0", "-map_metadata", "0", "-map_chapters", "-1", "-c:a", "libmp3lame", "-ar", "44100"] + (["-ac", "1", "-b:a", "64k"] if int(a.get("channels", 2)) == 1 or len(ch) > 1 else ["-ac", "2", "-b:a", "128k"])
    if len(ch) < 2:
        g = tam / "tieng.mp3"; ffmpeg(["-i", f, *ma, g], dai, f"{ten}: đang đổi sang MP3"); k = the.dat(g, thu_muc, ten + ".mp3"); g.unlink()
        return noi(loai="Nghe", ra=[k], nhac="đổi sang MP3")
    ra = []                                          # sách nói có chương: mỗi chương một tệp trong một thư mục
    for i, c in enumerate(ch, 1):
        tu, den = float(c["start_time"]), float(c["end_time"]); g = tam / "chuong.mp3"; noi(chu=f"{ten}: chương {i}/{len(ch)}", phan=(i - 1) / len(ch))
        chay("ffmpeg", "-y", "-v", "error", "-nostdin", "-ss", tu, "-t", den - tu, "-i", f, *ma, g)
        ra.append(the.dat(g, f"Nghe/SachNoi/{sach_ten(ten)}", f"{i:03} {c.get('tags', {}).get('title') or 'Chương ' + str(i)}.mp3")); g.unlink()
    noi(loai="Nghe", ra=ra, nhac=f"sách nói {len(ch)} chương")


def phim(f, ten, tam, the, o, thu_muc="Nghe/Phim"):
    d = tam / "phim"; d.mkdir(exist_ok=True)
    try: xoay = doi_phim.doi(f, d, o.giu_doc, o.fps, chay=lambda l, dai: ffmpeg(l, dai, f"{ten}: đang đổi phim"), ten="phim")
    except (ValueError, StopIteration, subprocess.CalledProcessError) as e: raise Loi(str(e) if isinstance(e, ValueError) else "không đọc được phim này")
    v = sorted(d.glob("*.avi"), key=theo_so); ra = [the.dat(x, thu_muc if len(v) == 1 else f"{thu_muc}/{sach_ten(ten)}", ten + (f" {i:02}" if len(v) > 1 else "") + ".avi") for i, x in enumerate(v, 1)]
    shutil.rmtree(d); noi(loai="Phim", ra=ra, nhac="xem ngang máy" if xoay else None)


# ---------------------------------------------------------------- chọn cách đổi

def mot_tep(f, ten, tam, the, o, thu_muc=None):
    e = f.suffix.lower()
    if e in PHIM: return phim(f, ten, tam, the, o, f"Nghe/Phim/{thu_muc}" if thu_muc else "Nghe/Phim")
    if e in TIENG: return tieng(f, ten, tam, the, f"Nghe/Nhac/{thu_muc}" if thu_muc else "Nghe/Nhac")
    if e in ANH:
        # thẻ nhanh thường là mã QR: giữ to và đủ mức xám cho dễ quét
        b, d = chinh_anh(mo_anh(f), argparse.Namespace(xam=16, co="2", tp="0") if o.anh == "TheNhanh" else o); g = tam / ("anh" + d); g.write_bytes(b)
        return noi(loai="Thẻ nhanh" if o.anh == "TheNhanh" else "Ảnh", ra=[the.dat(g, o.anh, ten + d)], nhac=None)
    if e in GOI: return goi_nen(f, ten, tam, the, o)
    if e == ".pdf": return pdf(f, ten, tam, the, o)
    if e == ".epub": return epub(f, ten, tam, the, o)
    if e in KINDLE: return kindle(f, ten, tam, the)
    if e in (".txt", ".md", ".markdown", ".log", ".srt", ".nfo", ".json", ".xml", ".text"): return chu(f, ten, tam, the)
    if e in PANDOC: return pandoc(f, PANDOC[e], ten, tam, the)
    if e in OFFICE: return van_phong(f, OFFICE[e], ten, tam, the)
    if e == ".docx": return noi(loai="Tài liệu", ra=[the.dat(f, "TaiLieu", ten + e)], nhac="máy đọc thẳng được, giữ nguyên")
    if e in (".ttf", ".otf"): return noi(loai="Phông chữ", ra=[the.dat(f, "CaiThem/Phong", ten + e)], nhac=None)
    if e in (".woff", ".woff2"):
        from fontTools.ttLib import TTFont
        p = TTFont(f); p.flavor = None; g = tam / ("phong.otf" if "CFF " in p else "phong.ttf"); p.save(g)
        return noi(loai="Phông chữ", ra=[the.dat(g, "CaiThem/Phong", ten + g.suffix)], nhac="đổi sang " + g.suffix[1:].upper())
    if e == ".lua": return noi(loai="Công cụ", ra=[the.dat(f, "CaiThem/CongCu", ten + e)], nhac=None)
    if e == ".vcf": return noi(loai="Thẻ nhanh", ra=[the.dat(f, "TheNhanh", ten + e)], nhac="máy vẽ thành mã QR")
    raise Loi(f"chưa hỗ trợ tệp {e or 'không có đuôi'}")


def thu_muc(d, ten, tam, the, o):
    """Thư mục hoặc gói đã mở: đoán theo thứ chiếm phần lớn bên trong."""
    tat = [f for f in sorted(Path(d).rglob("*"), key=lambda x: theo_so(x.relative_to(d))) if f.is_file() and not f.name.startswith(".") and "__MACOSX" not in f.parts and f.name.lower() not in ("thumbs.db", "desktop.ini", "comicinfo.xml")]
    if not tat: raise Loi("không có tệp nào bên trong")
    ifo = [f for f in tat if f.suffix.lower() == ".ifo"]
    if ifo:
        for g in ifo: noi(loai="Từ điển", ra=[the.dat(f, f"CaiThem/TuDien/{sach_ten(g.stem)}", f.name) for f in tat if f.parent == g.parent and f.name.startswith(g.stem + ".")], nhac=None)
        return
    anh = [f for f in tat if f.suffix.lower() in ANH]
    if len(anh) >= 3 and len(anh) >= .7 * len(tat): return truyen(d, ten, tam, the, o)
    nghe = [f for f in tat if f.suffix.lower() in TIENG | PHIM]; loi = 0
    for i, f in enumerate(tat, 1):
        if nghe and f in anh: continue               # ảnh bìa đi kèm đĩa nhạc
        with tempfile.TemporaryDirectory(dir=tam) as t: loi += not thu(mot_tep, f, f.stem, Path(t), the, o, sach_ten(ten) if f in nghe and len(nghe) > 1 else None)
    if loi == len(tat): raise Loi("không đổi được tệp nào bên trong")


def thu(ham, f, *a):
    try: ham(f, *a); return True
    except Loi as e: noi(loi=str(e), tep=Path(f).name)
    except Exception as e: noi(loi=f"không đổi được ({type(e).__name__}: {str(e)[:160]})", tep=Path(f).name)
    return False


def o_the():
    """Ổ tháo rời có dấu vết của máy đọc sách, hoặc thẻ còn trống; không bao giờ chọn ổ cố định."""
    import ctypes, string
    k = ctypes.windll.kernel32; k.SetErrorMode(1); r = []; mat = k.GetLogicalDrives()
    for i, c in enumerate(string.ascii_uppercase):
        g = Path(f"{c}:/")
        if not mat >> i & 1 or k.GetDriveTypeW(f"{c}:\\") != 2: continue
        try: con = {x.name.lower() for x in g.iterdir()} - {"system volume information", "$recycle.bin"}; d = shutil.disk_usage(g)
        except OSError: continue
        if not con or con & {".may", ".dpreader", "truyen", "tailieu", "books", ".crosspoint"}: r.append(dict(goc=f"{c}:/", ten=f"{c}:", trong=d.free, tong=d.total))
    return r


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    if sys.argv[1:] == ["--o-the"]: return print(json.dumps(o_the()))
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument("tep", nargs="+"); p.add_argument("--ra", required=True); p.add_argument("--giu-doc", action="store_true"); p.add_argument("--fps", type=int, default=5, choices=range(1, 11)); p.add_argument("--anh", choices=["Anh", "TheNhanh"], default="Anh"); p.add_argument("--tam")
    p.add_argument("--xam", type=int, choices=[16, 8, 4, 2], default=16); p.add_argument("--co", choices=["tu", "1", "1.5", "2"], default="tu"); p.add_argument("--tp", choices=["0", "1"], default="0")
    o = p.parse_args(); the = The(o.ra); dat = True
    for t in map(Path, o.tep):
        with tempfile.TemporaryDirectory(dir=o.tam, ignore_cleanup_errors=True) as tam:
            dat &= thu(thu_muc if t.is_dir() else mot_tep, t, sach_ten(t.name if t.is_dir() else t.stem), Path(tam), the, o)
    return 0 if dat else 1


if __name__ == "__main__": sys.exit(main())
