"""Đọc sách thành MP3 bằng giọng VieNeu trên máy tính, để Kính giấy nghe như sách nói.
Dùng: sach_noi.py <tệp .txt | .epub | .docx> [--giong "Hải Đăng"] [--ra <thư mục>] [--thu]   (--thu: chỉ đọc 600 chữ đầu)
Mỗi chương một tệp, có đánh số; chạy lại thì bỏ qua chương đã xong."""
import argparse, html, re, subprocess, sys, tempfile, time, zipfile
from pathlib import Path, PurePosixPath
from urllib.parse import unquote
import xml.etree.ElementTree as ET
VN = Path.home() / ".gemini/config/plugins/vieneu-tts/skills/vieneu-tts/scripts/vieneu-tts.cmd"
def sach_html(s):
    s = re.sub(r"(?is)<(script|style|head)\b.*?</\1>", " ", s); s = re.sub(r"(?i)</(p|div|h\d|li|tr)>|<br\s*/?>", "\n", s)
    return "\n".join(x for x in (re.sub(r"\s+", " ", d).strip() for d in html.unescape(re.sub(r"<[^>]+>", "", s)).split("\n")) if x)
def epub(p):
    with zipfile.ZipFile(p) as z:
        opf = ET.fromstring(z.read("META-INF/container.xml")).find(".//{*}rootfile").get("full-path"); g = ET.fromstring(z.read(opf)); m = {i.get("id"): i.get("href") for i in g.iter("{http://www.idpf.org/2007/opf}item")}; r = []
        for i in g.iter("{http://www.idpf.org/2007/opf}itemref"):
            t = z.read(str(PurePosixPath(opf).parent / unquote(m[i.get("idref")]))).decode("utf-8", "replace"); h = re.search(r"(?is)<h[1-3][^>]*>(.*?)</h[1-3]>", t); nd = sach_html(t)
            if len(nd) > 80: r.append((sach_html(h[1]).replace("\n", " ") if h else nd.split("\n")[0][:50], nd))
        return r
def chuong(p):
    e = p.suffix.lower()
    if e == ".epub": return epub(p)
    if e == ".docx":
        with zipfile.ZipFile(p) as z: t = "\n".join("".join(x.text or "" for x in d.iter("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}t")) for d in ET.fromstring(z.read("word/document.xml")).iter("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}p"))
    else: t = p.read_text(encoding="utf-8-sig")
    moc = [m.start() for m in re.finditer(r"(?mi)^\s*(chương|phần|hồi|quyển)\s+[\dIVXLC]+\b.*$", t)]
    if not moc: return [(p.stem, t.strip())]
    moc = ([0] if t[:moc[0]].strip() else []) + moc
    return [(t[a:b].strip().split("\n")[0][:60], t[a:b].strip()) for a, b in zip(moc, moc[1:] + [len(t)])]
def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument("tep"); a.add_argument("--giong", default="Hải Đăng"); a.add_argument("--ra", default=r"D:\Download\SachNoi"); a.add_argument("--thu", action="store_true"); o = a.parse_args(); p = Path(o.tep)
    if not VN.exists(): print("Chưa cài plugin VieNeu TTS trên máy này."); return 1
    ds = chuong(p); sach = lambda s: re.sub(r"\s+", " ", re.sub(r'[\\/:*?"<>|]', "", s)).strip()[:60] or "Chương"
    if o.thu: ds = [("Đọc thử", ds[0][1][:600].rsplit(".", 1)[0] + ".")]
    ra = Path(o.ra) / sach(p.stem); ra.mkdir(parents=True, exist_ok=True); chu = sum(len(t) for _, t in ds); print(f"{p.name}: {len(ds)} chương, {chu:,} chữ cái. Giọng {o.giong}.".replace(",", ".", 1)); luc = time.time(); xong = 0
    for i, (ten, nd) in enumerate(ds, 1):
        f = ra / f"{i:03} {sach(ten)}.mp3"
        if f.exists() and f.stat().st_size > 1000: print("  đã có", f.name); continue
        with tempfile.TemporaryDirectory() as tm:
            t = Path(tm) / "chuong.txt"; t.write_text(nd, encoding="utf-8"); r = subprocess.run([str(VN), "speak", "--text-file", str(t), "--voice", o.giong, "--format", "mp3", "--out-dir", tm, "--filename", "ra"], capture_output=True, text=True, encoding="utf-8", errors="replace"); k = list(Path(tm).glob("ra*.mp3"))
            if r.returncode or not k: print(f"  LỖI ở {ten}: {(r.stderr or r.stdout)[-400:]}"); return 1
            tmp = f.with_suffix(".dang"); subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(k[0]), "-c:a", "libmp3lame", "-b:a", "64k", "-ac", "1", "-ar", "32000", "-f", "mp3", str(tmp)], check=True); tmp.replace(f)
        xong += len(nd); da = time.time() - luc; print(f"  {i}/{len(ds)} {f.name} ({da:.0f} giây" + (f", còn khoảng {(chu - xong) * da / xong / 60:.0f} phút)" if i < len(ds) else ")"), flush=True)
    print(f"Xong. Chép thư mục {ra} vào thư mục Nghe/SachNoi trên thẻ nhớ."); return 0
if __name__ == "__main__": sys.exit(main())
