"""So kg_ma với hashlib và ChaCha20 viết theo RFC 8439. Dùng: thu.py <thư mục tạm>"""
import base64, hashlib, hmac, struct, subprocess, sys
from pathlib import Path
O = Path(__file__).resolve().parent; K = O.parents[1] / "crosspoint/src/kinhgiay"; exe = Path(sys.argv[1]) / "thu_ma.exe"
g = r"C:\msys64\ucrt64\bin"
import os
subprocess.run([g + r"\g++.exe", "-O2", "-std=gnu++2a", "-static", "-I", str(K), str(O / "thu_ma.cpp"), str(K / "kg_ma.cpp"), "-o", str(exe)], check=True, env={**os.environ, "PATH": g + ";" + os.environ["PATH"]})
d = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()
def cc(k, n, i):
    q = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574, *struct.unpack("<8I", k), i, *struct.unpack("<3I", n)]; w = q[:]
    rl = lambda x, s: (x << s | x >> (32 - s)) & 0xFFFFFFFF
    def qr(a, b, c, e):
        for x, y, z, s in ((a, b, e, 16), (c, e, b, 12), (a, b, e, 8), (c, e, b, 7)): w[x] = (w[x] + w[y]) & 0xFFFFFFFF; w[z] = rl(w[z] ^ w[x], s)
    for _ in range(10):
        for t in ((0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15), (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)): qr(*t)
    return struct.pack("<16I", *((x + y) & 0xFFFFFFFF for x, y in zip(w, q)))
# tự kiểm bản so bằng số của RFC 8439 mục 2.3.2
assert cc(bytes(range(32)), bytes.fromhex("000000090000004a00000000"), 1).hex().startswith("10f1e7e4d13b5915500fdd1fa32071c4")
hong = 0
for l in d[:-2]:
    p = l.split(" "); n = int(p[0]); s = bytes((i * 7 + (i >> 8)) & 255 for i in range(n))
    hong += p[1:] != [hashlib.md5(s).hexdigest(), hashlib.sha256(s).hexdigest(), hmac.new(s, s, "sha256").hexdigest(), base64.b64encode(s[:200]).decode()] and not print("SAI ở độ dài", n)
hong += d[-2] != "dan " + hashlib.pbkdf2_hmac("sha256", b"123456", b"muoimuoi", 5000).hex() and not print("SAI dẫn khoá")
_, x, nhay = d[-1].split(" "); t = bytes(i & 255 for i in range(1000)); so = bytes.fromhex("000000000000004a00000000")
dau = next((b for b in (0, 1) if bytes(a ^ b_ for a, b_ in zip(t, b"".join(cc(bytes(range(32)), so, b + i) for i in range(16)))).hex() == x), None)
hong += dau is None and not print("SAI ChaCha20"); hong += nhay != "1" and not print("SAI đọc nhảy chỗ")
print("HỎNG" if hong else f"ĐẠT: {len(d) - 2} độ dài băm, dẫn khoá PBKDF2, ChaCha20 (đếm từ {dau}), đọc nhảy chỗ"); sys.exit(hong > 0)
