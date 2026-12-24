"""So kết quả của thu_pdf với pymupdf. Dùng: python -I so_sanh.py <thu_pdf.exe> <thư mục pdf> <thư mục ra> [số trang mỗi tệp] [mẫu tên]
Chữ: tỉ lệ khớp thứ tự từ (difflib) và tỉ lệ khớp tập từ. Hình: sai khác trung bình (0..255) sau khi làm mờ nhẹ, và % điểm lệch quá 64.
Mỗi trang ghi một ảnh ghép <tên>_<trang>.png: trái là của ta, phải là pymupdf."""
import sys, os, json, subprocess, collections, difflib, fnmatch, re, unicodedata
import pymupdf, numpy as np
from concurrent.futures import ProcessPoolExecutor
from PIL import Image, ImageFilter
exe, vao, ra = sys.argv[1:4]; ntr = int(sys.argv[4]) if len(sys.argv) > 4 else 3; loc = sys.argv[5] if len(sys.argv) > 5 else "*"
os.makedirs(ra, exist_ok=True)
pymupdf.TOOLS.mupdf_display_errors(False)
def tu(s): return re.findall(r"\w+", unicodedata.normalize("NFC", s.replace("\xad", "")))
def mot(t):
    try: return mot_(t)
    except Exception as e: return [f"{t:26} so sánh lỗi: {type(e).__name__} {str(e)[:80]}"]
def mot_(t):
    f = f"{vao}/{t}"; kq = []
    try:
        d = pymupdf.open(f); khoa = d.needs_pass
    except Exception as e: d = None
    try: n0 = len(d) if d is not None else 0
    except Exception: d = None
    r = subprocess.run([exe, "mucluc", f], capture_output=True, timeout=120)
    o = r.stdout.decode("utf-8", "replace")
    if d is None or khoa or r.returncode: return [f"{t:26} pymupdf={'khoá' if d and khoa else 'hỏng' if d is None else 'mở được ' + str(len(d))} | ta: mã {r.returncode} {o.splitlines()[0] if o else ''}"]
    n = len(d); nt = int(re.search(r"so trang: (\d+)", o)[1])
    tong = [0, 0, 0.0, 0]; hinh = []
    for i in range(min(n, nt, ntr)):
        r = subprocess.run([exe, "chu", f, str(i)], capture_output=True, timeout=120)
        a = " ".join(json.loads(l).get("chu", "") for l in r.stdout.decode("utf-8", "replace").replace("\r", "").split("\n") if l and '"ANH"' not in l).replace("\x01", "").replace("\x02", "")
        b = d[i].get_text("text", flags=pymupdf.TEXT_DEHYPHENATE | pymupdf.TEXT_PRESERVE_WHITESPACE)
        A, B = tu(a), tu(b); ca, cb = collections.Counter(A), collections.Counter(B); chung = sum((ca & cb).values())
        tong[0] += chung; tong[1] += max(len(B), len(A)); tong[2] += difflib.SequenceMatcher(None, A, B, autojunk=False).ratio() if (A or B) and len(A) + len(B) < 12000 else 1; tong[3] += 1
        g = f"{ra}/{t[:-4]}_{i}"
        r = subprocess.run([exe, "ve", f, str(i), g + ".pgm"], capture_output=True, timeout=300)
        if r.returncode: hinh.append((i, "HỎNG " + r.stdout.decode("utf-8", "replace").strip())); continue
        x = Image.open(g + ".pgm").convert("L"); x.load(); os.remove(g + ".pgm")
        p = d[i]; z = x.width / p.rect.width
        q = p.get_pixmap(matrix=pymupdf.Matrix(z, x.height / p.rect.height), colorspace=pymupdf.csGRAY); y = Image.frombytes("L", (q.width, q.height), q.samples)
        if y.size != x.size: y = y.resize(x.size) if abs(y.width - x.width) + abs(y.height - x.height) > 3 else y.crop((0, 0) + x.size)
        m = lambda v: np.asarray(v.filter(ImageFilter.GaussianBlur(1)), float)
        e = np.abs(m(x) - m(y)); hinh.append((i, round(float(e.mean()), 2), round(float((e > 64).mean() * 100), 2)))
        k = Image.new("L", (x.width * 2 + 8, x.height), 128); k.paste(x, (0, 0)); k.paste(y, (x.width + 8, 0)); k.save(g + ".png")
    return [f"{t:26} trang {nt}/{n} | từ khớp {tong[0]}/{tong[1]} ({100 * tong[0] / max(1, tong[1]):.1f}%), thứ tự {100 * tong[2] / max(1, tong[3]):.1f}% | hình {hinh}"]
if __name__ == '__main__':
    ds = sorted(t for t in os.listdir(vao) if t.lower().endswith(".pdf") and fnmatch.fnmatch(t, loc))
    with ProcessPoolExecutor(16) as ex:
        for k in ex.map(mot, ds):
            for l in k: print(l, flush=True)
