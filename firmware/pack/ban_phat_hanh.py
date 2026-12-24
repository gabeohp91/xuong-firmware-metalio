"""Làm bản phát hành từ một bản tốt: bỏ đường dẫn máy dựng khỏi firmware và simulator, không đổi mã máy.
Dùng: python ban_phat_hanh.py <số bản gốc>      Ra bản tốt mới (số kế tiếp) cùng mã nguồn, cùng phiên bản."""
import hashlib, json, re, shutil, struct, subprocess, sys, time
from pathlib import Path
GOC = Path(__file__).resolve().parents[2]; BT = GOC / "3_output/ban_tot"

def anh(b):
    """(các đoạn, vị trí byte tổng kiểm, chỗ mã băm) của ảnh firmware ESP; dừng nếu mã kiểm sẵn có không đúng."""
    o, x, ds = 24, 0xEF, []
    for _ in range(b[1]):
        _, n = struct.unpack_from("<II", b, o); ds.append((o + 8, n)); o += 8 + n
    for tu, n in ds:
        for c in b[tu:tu + n]: x ^= c
    o = (o + 16) & ~15
    return x, o
def sach_bin(b):
    b = bytearray(b); x, o = anh(b); assert b[o - 1] == x and b[23] == 1 and hashlib.sha256(b[:o]).digest() == b[o:o + 32], "ảnh gốc sai mã kiểm"
    m = re.sub(rb"(?<=[\\/]Users[\\/])([^\\/\0]{1,40})(?=[\\/])", lambda k: b"x" * len(k[1]), bytes(b)); so = sum(p != q for p, q in zip(b, m)); b = bytearray(m)
    x, o2 = anh(b); assert o2 == o; b[o - 1] = x; b[o:o + 32] = hashlib.sha256(b[:o]).digest(); return bytes(b), so
def sach_exe(b):
    dau = (str(GOC).replace("\\", "/") + "/.source/").encode(); return re.sub(re.escape(dau) + rb"([^\0]*)\0", lambda k: k[1] + b"\0" * (len(dau) + 1), b)

def main():
    goc = int(sys.argv[1]); moi = max(int(d.name) for d in BT.iterdir() if d.name.isdigit()) + 1; tam = BT / f"_dang_{moi}"; shutil.copytree(BT / str(goc), tam)
    f = tam / "firmware/firmware.bin"; cu = f.read_bytes(); b, so = sach_bin(cu); f.write_bytes(b); e = tam / "simulator/program.exe"; ce = e.read_bytes(); me = sach_exe(ce); assert len(me) == len(ce); e.write_bytes(me)
    for g in tam.rglob("*"):
        if g.is_file() and g.suffix in (".bin", ".exe", ".dll") and re.search((GOC / ".github/rieng_tu.txt").read_text(encoding="utf-8").strip().encode(), g.read_bytes(), re.I): shutil.rmtree(tam); sys.exit(f"{g.name} vẫn còn đường dẫn máy")
    t = json.loads((tam / "thong_tin.json").read_text(encoding="utf-8")); t.update(ban=moi, luc=time.strftime("%Y-%m-%d %H:%M"), ghi_chu=f"{(GOC / '.source/pack/phien_ban.txt').read_text(encoding='utf-8').strip()}: bản phát hành của bản {goc}, bỏ đường dẫn máy dựng", tu_ban=goc)
    (tam / "thong_tin.json").write_text(json.dumps(t, ensure_ascii=False, indent=1), encoding="utf-8"); tam.rename(BT / str(moi))
    for k in ("crosspoint/freeink-sdk", "crosspoint", "crosspoint-simulator"): subprocess.run(["git", "tag", f"ban-{moi}", f"ban-{goc}^{{commit}}"], cwd=GOC / ".source" / k, check=True)
    print(f"Bản tốt {moi}: firmware khác bản {goc} ở {so} byte chữ và phần mã kiểm; mã máy giữ nguyên")
if __name__ == "__main__": main()
