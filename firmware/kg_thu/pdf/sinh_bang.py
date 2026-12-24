# Sinh kg_pdf_bang.inc: bảng mã Fax, tên glyph, bảng mã chữ, độ rộng 14 phông chuẩn, hằng số băm.
# Chạy: python sinh_bang.py <tệp ra>   (cần fonttools, reportlab)
import sys, math
from fontTools import agl
from reportlab.pdfbase import _fontdata as fd

ra = []
def mang(kieu, ten, ds, moi=16, f=str):
    ra.append(f"static const {kieu} {ten}[{len(ds)}] = {{")
    for i in range(0, len(ds), moi):
        ra.append("  " + ",".join(f(x) for x in ds[i:i + moi]) + ",")
    ra.append("};")

# ---- mã Fax (T.4)
trang = """00110101 000111 0111 1000 1011 1100 1110 1111 10011 10100 00111 01000 001000 000011 110100 110101
101010 101011 0100111 0001100 0001000 0010111 0000011 0000100 0101000 0101011 0010011 0100100 0011000 00000010 00000011
00011010 00011011 00010010 00010011 00010100 00010101 00010110 00010111 00101000 00101001 00101010 00101011 00101100
00101101 00000100 00000101 00001010 00001011 01010010 01010011 01010100 01010101 00100100 00100101 01011000 01011001
01011010 01011011 01001010 01001011 00110010 00110011 00110100""".split()
trang2 = """11011 10010 010111 0110111 00110110 00110111 01100100 01100101 01101000 01100111 011001100 011001101 011010010
011010011 011010100 011010101 011010110 011010111 011011000 011011001 011011010 011011011 010011000 010011001 010011010
011000 010011011""".split()
den = """0000110111 010 11 10 011 0011 0010 00011 000101 000100 0000100 0000101 0000111 00000100 00000111 000011000
0000010111 0000011000 0000001000 00001100111 00001101000 00001101100 00000110111 00000101000 00000010111 00000011000
000011001010 000011001011 000011001100 000011001101 000001101000 000001101001 000001101010 000001101011 000011010010
000011010011 000011010100 000011010101 000011010110 000011010111 000001101100 000001101101 000011011010 000011011011
000001010100 000001010101 000001010110 000001010111 000001100100 000001100101 000001010010 000001010011 000000100100
000000110111 000000111000 000000100111 000000101000 000001011000 000001011001 000000101011 000000101100 000001011010
000001100110 000001100111""".split()
den2 = """0000001111 000011001000 000011001001 000001011011 000000110011 000000110100 000000110101 0000001101100
0000001101101 0000001001010 0000001001011 0000001001100 0000001001101 0000001110010 0000001110011 0000001110100
0000001110101 0000001110110 0000001110111 0000001010010 0000001010011 0000001010100 0000001010101 0000001011010
0000001011011 0000001100100 0000001100101""".split()
chung = """00000001000 00000001100 00000001101 000000010010 000000010011 000000010100 000000010101 000000010110 000000010111
000000011100 000000011101 000000011110 000000011111""".split()
assert len(trang) == len(den) == 64 and len(trang2) == len(den2) == 27 and len(chung) == 13
for ten, a, b in (("FAX_TRANG", trang, trang2), ("FAX_DEN", den, den2)):
    ds = [(c, i) for i, c in enumerate(a)] + [(c, 64 * (i + 1)) for i, c in enumerate(b)] + [(c, 1792 + 64 * i) for i, c in enumerate(chung)]
    for c, _ in ds:
        assert not any(d != c and d.startswith(c) for d, _ in ds), c
    assert len({c for c, _ in ds}) == len(ds)
    ra.append(f"static const struct {{ uint16_t ma, chay; uint8_t dai; }} {ten}[{len(ds)}] = {{")
    for i in range(0, len(ds), 8):
        ra.append("  " + ",".join(f"{{{int(c, 2)},{r},{len(c)}}}" for c, r in ds[i:i + 8]) + ",")
    ra.append("};")

# ---- hằng số băm, S-box AES
def nguyen_to(n):
    p, k = [], 2
    while len(p) < n:
        if all(k % q for q in p): p.append(k)
        k += 1
    return p
def can(n, bac, bit):  # phần lẻ của căn bậc `bac`, `bit` bit
    N = n << (bac * bit)
    lo, hi = 0, 1 << (bit + 12)
    while lo < hi:
        m = (lo + hi + 1) // 2
        if m ** bac <= N: lo = m
        else: hi = m - 1
    return lo & ((1 << bit) - 1)
p80 = nguyen_to(80)
hx = lambda x: f"0x{x:x}"
# SHA-256 dùng 32 bit cao của hằng số SHA-512 (64 hằng đầu, cùng phần lẻ căn bậc ba)
mang("uint64_t", "K512", [can(p, 3, 64) for p in p80], 5, lambda x: hx(x) + "ull")
mang("uint32_t", "K_MD5", [int(abs(math.sin(i + 1)) * 2 ** 32) for i in range(64)], 8, hx)
mang("uint64_t", "H512", [can(p, 2, 64) for p in p80[:8]], 4, lambda x: hx(x) + "ull")
mang("uint64_t", "H384", [can(p, 2, 64) for p in p80[8:16]], 4, lambda x: hx(x) + "ull")
def gmul(a, b):
    r = 0
    while b:
        if b & 1: r ^= a
        a = (a << 1) ^ (0x11b if a & 0x80 else 0); b >>= 1
    return r
sb = []
for x in range(256):
    inv = next((y for y in range(256) if gmul(x, y) == 1), 0)
    s = 0x63
    for i in range(5): s ^= ((inv << i) | (inv >> (8 - i))) & 255
    sb.append(s)
isb = [sb.index(i) for i in range(256)]
mang("uint8_t", "SBOX", sb, 32); mang("uint8_t", "ISBOX", isb, 32)

# ---- tên glyph -> Unicode: xếp theo tên để tìm nhị phân
giu = {}
for t, u in agl.AGL2UV.items():
    if isinstance(u, (tuple, list)): u = u[0] if len(u) == 1 else None
    if u is None or u > 0xFFFF: continue
    if u < 0x250 or 0x2B0 <= u < 0x400 or 0x1E00 <= u < 0x1F00 or 0x2000 <= u < 0x2300 or 0x2500 <= u < 0x2700 or 0xFB00 <= u <= 0xFB04:
        if 'small' in t and u > 0xF000: continue
        giu[t] = u
for t, u in agl.LEGACY_AGL2UV.items():  # bảng đầy đủ: lấy chữ Latin (gồm mọi chữ Việt có dấu), Hy Lạp, Kirin
    u = u[0] if isinstance(u, (tuple, list)) and len(u) == 1 else u
    if isinstance(u, int) and t not in giu and (0x100 <= u < 0x250 or 0x300 <= u < 0x30D or u == 0x323 or 0x391 <= u < 0x3CF or 0x410 <= u < 0x450 or 0x1E00 <= u < 0x1F00): giu[t] = u
them = {"fi": 0xFB01, "fl": 0xFB02, "ff": 0xFB00, "ffi": 0xFB03, "ffl": 0xFB04, "nbspace": 0xA0, "Dbar": 0x110, "dbar": 0x111, "Dcroat": 0x110, "dcroat": 0x111,
        "Euro": 0x20AC, "quotesinglbase": 0x201A, "dong": 0x20AB, "ohorn": 0x1A1, "Ohorn": 0x1A0, "uhorn": 0x1B0, "Uhorn": 0x1AF,
        "hookabovecomb": 0x309, "dotbelowcomb": 0x323, "gravecomb": 0x300, "acutecomb": 0x301, "tildecomb": 0x303, "hookabove": 0x309}
giu.update(them)
ds = sorted(giu.items(), key=lambda x: x[0].encode())
ra.append(f"// {len(ds)} tên")
s = "".join(t + "\0" for t, _ in ds)
ra.append("static const char TEN_GLYPH[] =")
dong = ""
for t, _ in ds:
    dong += t + "\\0"
    if len(dong) > 110: ra.append(f'  "{dong}"'); dong = ""
ra.append(f'  "{dong}";')
vt, o = [], 0
for t, _ in ds: vt.append(o); o += len(t) + 1
mang("uint16_t", "VT_TEN", vt, 24)
mang("uint16_t", "UNI_TEN", [u for _, u in ds], 24)
# Unicode -> chỉ số tên chuẩn, xếp theo Unicode
cs = {t: i for i, (t, _) in enumerate(ds)}
nguoc = sorted((u, cs[t]) for u, t in agl.UV2AGL.items() if t in cs and giu[t] == u)
ra.append(f"static const uint16_t TEN_CHUAN[{len(nguoc)}][2] = {{")
for i in range(0, len(nguoc), 16): ra.append("  " + ",".join(f"{{{u},{i2}}}" for u, i2 in nguoc[i:i + 16]) + ",")
ra.append("};")

# ---- bảng mã
def uni(enc):
    r = []
    for t in fd.encodings[enc]:
        r.append(0 if not t or t == ".notdef" else giu.get(t) or (agl.AGL2UV.get(t) if isinstance(agl.AGL2UV.get(t), int) else 0) or 0)
    return (r + [0] * 256)[:256]
win = uni("WinAnsiEncoding")
for i in range(32, 127): assert win[i] in (i, 0x2019, 0x2018) or i in (39, 96), (i, win[i])
for i in range(0xA0, 0x100): win[i] = i
win[39] = 39; win[96] = 96; win[0xAD] = 0x2D
for i in range(0x7F, 0xA0):
    if not win[i]: win[i] = 0x2022
mac = uni("MacRomanEncoding"); mac[39] = 39; mac[96] = 96; mac[0xCA] = 0x20
std = uni("StandardEncoding")
sym = uni("SymbolEncoding")
def ky(t):  # chữ Symbol không có trong bảng tên chung
    return 0
mang("uint16_t", "MA_WIN", win, 24); mang("uint16_t", "MA_MAC", mac, 24); mang("uint16_t", "MA_STD", std, 24); mang("uint16_t", "MA_SYMBOL", sym, 24)
zd = fd.encodings["ZapfDingbatsEncoding"]
zu = []
for t in list(zd) + [None] * (256 - len(zd)):
    u = agl.toUnicode(t, isZapfDingbats=True) if t and t != ".notdef" else ""
    zu.append(ord(u[0]) if u else 0)
mang("uint16_t", "MA_DINGBATS", zu[:256], 24)

# ---- độ rộng phông chuẩn theo WinAnsi
uni_ten = {}
for t, u in giu.items():
    uni_ten.setdefault(u, []).append(t)
for ten, bien in (("Helvetica", "RONG_HV"), ("Helvetica-Bold", "RONG_HVB"), ("Times-Roman", "RONG_TM"), ("Times-Bold", "RONG_TMB"),
                  ("Times-Italic", "RONG_TMI"), ("Times-BoldItalic", "RONG_TMBI")):
    w = fd.widthsByFontGlyph[ten]
    r = []
    for i in range(256):
        x = [w[t] for t in uni_ten.get(win[i], []) if t in w]
        r.append(x[0] if x else 278 if i < 32 else 500)
    mang("uint16_t", bien, r, 24)
open(sys.argv[1], "w", encoding="utf-8", newline="\n").write("// Tệp sinh bởi kg_thu/pdf/sinh_bang.py, đừng sửa tay.\n" + "\n".join(ra) + "\n")
print("tên glyph:", len(ds), "byte tên:", len(s))
