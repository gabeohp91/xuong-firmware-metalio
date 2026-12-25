"""Đánh giá và làm nhẹ những tệp đang nằm trên thẻ của máy.
  toi_uu.py xet <thư mục thẻ>                        in JSON {"xet": {...}}: từng tệp hợp máy chưa, vì sao
  toi_uu.py nhe <thư mục thẻ> --goc <nơi cất bản gốc> [--tep ds.json] [--xam] [--co] [--tp] [--tam]
  toi_uu.py thu <tệp> [--ra a.png] [--xam] [--co] [--tp]   vẽ hình như trên màn máy: bên trái là bây giờ, bên phải là sau khi làm nhẹ
Làm nhẹ thì thay tệp ngay trên thẻ. Bản gốc được chép về máy tính và so mã băm xong mới thay.
"""
import argparse, base64, io, json, os, shutil, sys, tempfile, zipfile
from pathlib import Path, PurePosixPath

import doi_tep as d

MAN = d.MAN_W * d.MAN_H
BO = {"thenhanh", "ban_goc",                         # thẻ nhanh cần đủ nét để quét mã, lại hay là giấy tờ riêng
      ".may", ".dpreader", ".crosspoint", "system volume information", "$recycle.bin"}
THANG = {".jpg", ".jpeg", ".png", ".webp"}           # máy mở thẳng được
MAY_DOC = {".cbz", ".epub", ".pdf", ".docx", ".txt", ".mp3", ".wav", ".avi", ".ttf", ".otf", ".lua", ".vcf"}
DOI_DUOC = d.ANH | d.TIENG | d.PHIM | d.GOI | set(d.PANDOC) | set(d.OFFICE) | d.KINDLE | {".woff", ".woff2", ".md", ".markdown"}
PHU = {".json", ".jsonl", ".idx", ".ifo", ".dz", ".dict", ".syn", ".bin", ".log", ".ini", ".db"}


def co_vua(w, h, trang=False):
    """Số điểm ảnh sau khi thu về cỡ mặc định."""
    if trang: k = min(1, d.RONG * (2 if w > h * 1.15 else 1) / w, d.CAO / h)
    else: k = min(1, max(d.MAN_W / w, d.MAN_H / h), d.MAN_W * 4 / w, d.MAN_H * 4 / h)
    return w * k * h * k


def dau_anh(g):
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    im = Image.open(g); return im.size, im.format, im.mode


def rai_deu(v, n): return v if len(v) <= n else [v[i * len(v) // n] for i in range(n)]


def xet_goi(f, trang):
    """Truyện, sách: đọc đầu của vài ảnh rải đều trong gói."""
    with zipfile.ZipFile(f) as z:
        v = rai_deu([i for i in z.infolist() if Path(i.filename).suffix.lower() in d.ANH and "__MACOSX" not in i.filename and i.file_size > (0 if trang else 60000)], 10); nang = la = 0; to = (0, 0)
        for i in v:
            try:
                with z.open(i) as g: (w, h), k, _ = dau_anh(g)
            except Exception: la += 1; continue
            la += k not in ("JPEG", "PNG", "WEBP"); nang += w * h > 1.5 * co_vua(w, h, trang); to = max(to, (w, h), key=lambda x: x[0] * x[1])
        return len(v), nang, la, to


def xet_mot(f):
    """(tình trạng, lý do, rộng, cao). tot: để nguyên. nang: làm nhẹ được. doi: máy chưa đọc được nhưng đổi được. la: máy không dùng. hong."""
    e = f.suffix.lower(); so = lambda w, h: f"{w} × {h}"
    if e in d.ANH:
        try: (w, h), k, _ = dau_anh(f)
        except Exception: return ("doi", "dạng ảnh máy chưa mở được", 0, 0) if e in (".heic", ".heif", ".avif", ".jp2") else ("hong", "ảnh hỏng, không mở được", 0, 0)
        if e not in THANG or k not in ("JPEG", "PNG", "WEBP"): return "doi", f"dạng {k} máy chưa mở được", w, h
        lan = w * h / co_vua(w, h)
        if lan > 1.5: return "nang", f"{so(w, h)}, gấp {lan:.0f} lần mức cần" if lan >= 2 else f"{so(w, h)}, lớn hơn mức cần", w, h
        if f.stat().st_size > 1_200_000: return "nang", f"{so(w, h)}, tệp nặng", w, h
        return "tot", so(w, h), w, h
    if e in (".cbz", ".epub"):
        try: n, nang, la, to = xet_goi(f, e == ".cbz")
        except Exception: return "hong", "gói hỏng, không mở được", 0, 0
        if la and e == ".cbz": return "nang", "có trang ở dạng máy chưa mở được", *to
        if n and nang * 2 >= n: return "nang", f"{'trang' if e == '.cbz' else 'hình trong sách'} tới {so(*to)}", *to
        return "tot", "", 0, 0
    if e == ".txt":
        with open(f, "rb") as g: b = g.read(200_000)
        try: b.decode("utf-8"); return "tot", "", 0, 0
        except UnicodeDecodeError as x: return ("tot", "", 0, 0) if x.start > len(b) - 4 else ("doi", "bảng mã cũ, chữ Việt dễ hiện sai", 0, 0)
    if e in MAY_DOC or (e == ".zip" and "Truyen" in f.parts): return "tot", "", 0, 0
    if e in DOI_DUOC: return "doi", f"dạng {e[1:].upper()} máy chưa đọc được", 0, 0
    return "la", f"máy không dùng tệp {e or 'không đuôi'}", 0, 0


def dang_khoa(goc):
    """Mục đã khoá bằng PIN trên máy: không đọc, không nhắc tên, không chép bản gốc ra ngoài."""
    try: j = json.loads((Path(goc) / ".may/khoa/truyen.json").read_text("utf-8")); return [str(x).strip("/").lower() for x in j if isinstance(x, str) and x.strip("/")]
    except FileNotFoundError: return []
    except (OSError, ValueError, TypeError): raise SystemExit("Không đọc được danh sách mục đã khoá trên thẻ nên không xem tiếp")


def cac_tep(goc):
    goc = Path(goc); kh = dang_khoa(goc); kin = lambda f: any((t := f.relative_to(goc).as_posix().lower()) == k or t.startswith(k + "/") for k in kh)
    for p, tm, ts in os.walk(goc):
        tm[:] = sorted((x for x in tm if not x.startswith(".") and x.lower() not in BO and not kin(Path(p) / x)), key=d.theo_so)
        for t in sorted(ts, key=d.theo_so):
            if not t.startswith(".") and Path(t).suffix.lower() not in PHU and not kin(Path(p) / t): yield Path(p) / t


def tra_do_dang(goc):
    """Lần trước bị ngắt giữa chừng: tệp gốc đang mang tên tạm .<tên>.goc thì trả lại tên cũ."""
    for p, tm, ts in os.walk(goc):
        tm[:] = [x for x in tm if not x.startswith(".") and x.lower() not in BO]
        for t in ts:
            f = Path(p) / t
            if t.startswith(".") and t.endswith(".goc") and not (cu := f.with_name(t[1:-4])).exists(): f.rename(cu)
            elif t.startswith(".") and t.endswith(".dang"): f.unlink()


def ma_tep(f):
    """Mã nội dung tệp, đúng công thức của máy (maTep trong kg_the.cpp): máy nhớ chỗ đọc theo mã này."""
    n = f.stat().st_size; h = 2166136261
    with open(f, "rb") as g: b = g.read(4096); g.seek(max(4096, n - 4096)); b += g.read(4096) if n > 4096 else b""
    for x in (n & 0xffffffff).to_bytes(4, "little") + b: h = (h ^ x) * 16777619 & 0xffffffff
    return h or 1


def xet(goc):
    tra_do_dang(goc); v = list(cac_tep(goc)); ra = []; nhin = {}
    for i, f in enumerate(v):
        try: k, y, w, h = xet_mot(f)
        except OSError as e: k, y, w, h = "hong", f"không đọc được ({e.strerror})", 0, 0
        ra.append(dict(tep=f.relative_to(goc).as_posix(), co=f.stat().st_size, k=k, y=y, w=w, h=h))
        if i % 10 == 9: d.noi(chu=f"Đã xem {i + 1}/{len(v)} tệp", phan=(i + 1) / len(v) * .8)
    # ước dung lượng sau khi làm nhẹ: thử thật trên vài ảnh, lấy số byte cho mỗi điểm ảnh
    anh = [x for x in ra if x["k"] == "nang" and Path(x["tep"]).suffix.lower() in d.ANH]; o = argparse.Namespace(xam=16, co="tu", tp="0"); by = px = 0
    for n, x in enumerate(rai_deu(anh, 6)):
        d.noi(chu="Đang ước dung lượng", phan=.8 + n * .03)
        try: b, _ = d.chinh_anh(d.mo_anh(Path(goc) / x["tep"]), o); by += len(b); px += co_vua(x["w"], x["h"])
        except Exception: pass
    for x in anh: x["con"] = min(x["co"], round(co_vua(x["w"], x["h"]) * by / px)) if px else x["co"]
    for x in ra: nhin[x["k"]] = nhin.get(x["k"], 0) + 1
    d.noi(xet=dict(tong=len(ra), dem=nhin, co=sum(x["co"] for x in ra), tep=[x for x in ra if x["k"] != "tot"]))


def goi_nhe(f, ra, o, trang, bao):
    """Viết lại gói: ảnh thu nhỏ, giữ tên và dạng; mọi thứ khác chép nguyên."""
    from PIL import Image
    n = 0
    with zipfile.ZipFile(f) as z, zipfile.ZipFile(ra, "w") as r:
        v = z.infolist(); v.sort(key=lambda i: i.filename != "mimetype")
        for k, i in enumerate(v):
            b = z.read(i); e = Path(i.filename).suffix.lower()
            if e in (".jpg", ".jpeg", ".png") and i.file_size > 20000:
                try:
                    im = d.mo_anh(io.BytesIO(b)); m, x = d.chinh_anh(im, o, trang)
                    if (x == ".png") != (e == ".png"):   # tên và khai báo trong sách ghi dạng nào thì giữ dạng đó
                        q = io.BytesIO(); Image.open(io.BytesIO(m)).convert("L").save(q, "PNG" if e == ".png" else "JPEG", **({} if e == ".png" else dict(quality=86)), optimize=True); m = q.getvalue()
                    if len(m) < len(b): b = m; n += 1
                except Exception: pass
            r.writestr(i, b, zipfile.ZIP_STORED if i.filename == "mimetype" or e in d.ANH else zipfile.ZIP_DEFLATED)
            if k % 8 == 0: bao(k / len(v))
    return n


def cat_goc(f, goc, noi_goc):
    """Chép bản gốc về máy tính, giữ nguyên cây thư mục; so mã băm rồi mới coi là đã cất."""
    g = Path(noi_goc) / f.relative_to(goc); g.parent.mkdir(parents=True, exist_ok=True)
    if g.exists() and d.bam(g) == d.bam(f): return
    if g.exists(): g = g.with_name(f"{g.stem} ({os.urandom(3).hex()}){g.suffix}")
    shutil.copyfile(f, g)
    if d.bam(g) != d.bam(f): g.unlink(); raise d.Loi("không cất được bản gốc nên để nguyên")


def sua_nho(goc, cu, moi, ma_cu, ma_moi):
    """Máy nhớ hình nền, màn chờ, mục gần đây theo đường dẫn, còn chỗ đang đọc theo mã tệp. Tệp thay ruột thì chuyển theo."""
    may = Path(goc) / ".may"; cho = lambda m: may / "doc" / f"{m:08x}"[:2] / f"{m & 0xffffff:06x}.json"
    if ma_cu != ma_moi and cho(ma_cu).is_file() and not cho(ma_moi).exists(): cho(ma_moi).parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(cho(ma_cu), cho(ma_moi))
    for t in ("caidat.json", "caidat_saoluu.json", "ganday.json"):
        p = may / t
        try: j = json.loads(p.read_text("utf-8"))
        except (OSError, ValueError): continue
        co = False
        for o in j if isinstance(j, list) else [j]:
            if not isinstance(o, dict): continue
            for k in ("anhCho", "anhNen", "d"):
                if cu != moi and o.get(k) == cu: o[k] = moi; co = True
            if t == "ganday.json" and o.get("m") == ma_cu != ma_moi: o["m"] = ma_moi; co = True
        if co: tam = p.with_suffix(".tam"); tam.write_text(json.dumps(j, ensure_ascii=False, separators=(",", ":")), "utf-8"); os.replace(tam, p)


def nhe(goc, noi_goc, ds, o):
    goc = Path(goc).resolve(); the = d.The(goc); truoc = sau = xong = giu = 0; tra_do_dang(goc); duoc = {f.relative_to(goc).as_posix() for f in cac_tep(goc)}
    if ds is None: ds = [f.relative_to(goc).as_posix() for t in sorted(duoc, key=d.theo_so) if xet_mot(f := goc / t)[0] in ("nang", "doi")]
    for i, t in enumerate(ds):
        f = (goc / t).resolve(); d.noi(chu=f"{f.name} ({i + 1}/{len(ds)})", phan=i / max(1, len(ds)))
        if t not in duoc or goc not in f.parents or not f.is_file(): d.noi(loi="không còn trên thẻ", tep=t); continue
        def lam():
            nonlocal truoc, sau, xong, giu
            e = f.suffix.lower(); co = f.stat().st_size; k = xet_mot(f)[0]; ma = ma_tep(f)
            with tempfile.TemporaryDirectory(dir=o.tam, ignore_cleanup_errors=True) as tam:
                tam = Path(tam)
                if e in d.ANH: b, x = d.chinh_anh(d.mo_anh(f), o); m = tam / ("anh" + x); m.write_bytes(b)
                elif e in (".cbz", ".epub"):
                    m = tam / ("goi" + e)
                    if e == ".cbz" and k == "nang" and xet_goi(f, True)[2]: m = None
                    else: goi_nhe(f, m, o, e == ".cbz", lambda p: d.noi(chu=f"{f.name} ({i + 1}/{len(ds)})", phan=(i + p) / len(ds)))
                elif e == ".txt": m = tam / "chu.txt"; m.write_text(d.giai_ma(f.read_bytes())[0], "utf-8", newline="\n")
                else: m = None
                if m is None:                        # đổi hẳn sang dạng khác: dùng bộ đổi tệp chung, kết quả nằm đúng thư mục của loại đó
                    cat_goc(f, goc, noi_goc); f.rename(cho := f.with_name(f".{f.name}.goc"))
                    try: shutil.copyfile(cho, tam / f.name); (tam / "lam").mkdir(); d.mot_tep(tam / f.name, f.stem, tam / "lam", the, o)
                    except BaseException: cho.rename(f); raise
                    cho.unlink(); xong += 1; return
                if k == "nang" and m.stat().st_size >= co and e not in d.ANH: giu += 1; return
                cat_goc(f, goc, noi_goc); moi = f.with_suffix(m.suffix if e in d.ANH else f.suffix)
                if moi != f and moi.exists(): moi = moi.with_name(f"{moi.stem} (2){moi.suffix}")
                dang = f.with_name(f".{f.stem[:40]}.dang")
                try:
                    shutil.copyfile(m, dang)
                    if d.bam(dang) != d.bam(m): raise d.Loi("ghi ra thẻ không khớp nên để nguyên bản cũ")
                    os.replace(dang, moi)
                finally: dang.unlink(missing_ok=True)
                if moi != f: f.unlink()
                sua_nho(goc, "/" + f.relative_to(goc).as_posix(), "/" + moi.relative_to(goc).as_posix(), ma, ma if e == ".txt" else ma_tep(moi))
                truoc += co; sau += moi.stat().st_size; xong += 1
        d.thu(lambda _: lam(), f)
    d.noi(loai="Làm nhẹ", ra=[["", 0]], nhe=dict(xong=xong, giu=giu, truoc=truoc, sau=sau, goc=str(noi_goc)))


def nhu_man(im):
    """Hình như máy hiện: vừa bề ngang hoặc bề cao màn, rải về 16 mức."""
    from PIL import Image
    im = im.convert("L"); k = min(d.MAN_W / im.width, d.MAN_H / im.height); im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.BOX if k < 1 else Image.BILINEAR)
    b = Image.new("P", (1, 1)); b.putpalette([i * 17 for i in range(16) for _ in range(3)]); return im.convert("RGB").quantize(palette=b, dither=Image.Dither.FLOYDSTEINBERG).convert("L")


def thu(f, ra, o):
    from PIL import Image
    f = Path(f); trang = f.suffix.lower() in (".cbz", ".epub")
    if trang:
        with zipfile.ZipFile(f) as z: v = sorted((i for i in z.infolist() if Path(i.filename).suffix.lower() in d.ANH and "__MACOSX" not in i.filename), key=lambda i: d.theo_so(i.filename)); b = io.BytesIO(z.read(v[len(v) // 2]))
    else: b = f
    im = d.mo_anh(b); m, _ = d.chinh_anh(im.copy(), o, trang); s = Image.open(io.BytesIO(m)); a, c = nhu_man(im), nhu_man(s)
    n = Image.new("L", (a.width + c.width + 24, max(a.height, c.height)), 255); n.paste(a, (0, 0)); n.paste(c, (a.width + 24, 0)); q = io.BytesIO(); n.save(q, "PNG")
    if ra: Path(ra).write_bytes(q.getvalue())
    d.noi(thu=dict(w=im.width, h=im.height, w2=s.width, h2=s.height, co=None if trang else f.stat().st_size, co2=len(m), anh=base64.b64encode(q.getvalue()).decode()))


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument("viec", choices=["xet", "nhe", "thu"]); p.add_argument("noi")
    p.add_argument("--goc"); p.add_argument("--tep"); p.add_argument("--ra"); p.add_argument("--tam"); p.add_argument("--anh", default="Anh"); p.add_argument("--fps", type=int, default=5); p.add_argument("--giu-doc", action="store_true")
    p.add_argument("--xam", type=int, choices=[16, 8, 4, 2], default=16); p.add_argument("--co", choices=["tu", "1", "1.5", "2"], default="tu"); p.add_argument("--tp", choices=["0", "1"], default="0")
    o = p.parse_args()
    if o.viec == "xet": xet(o.noi)
    elif o.viec == "thu": thu(o.noi, o.ra, o)
    else:
        if not o.goc: p.error("cần --goc")
        nhe(o.noi, o.goc, json.loads(Path(o.tep).read_text("utf-8")) if o.tep else None, o)
    return 0


if __name__ == "__main__": sys.exit(main())
