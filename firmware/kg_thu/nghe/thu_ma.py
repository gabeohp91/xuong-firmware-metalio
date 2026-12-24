# Phép thử giải mã MP3, WAV: tạo mẫu bằng ffmpeg, so PCM, thử nhảy, thử tệp hỏng.
# Dùng: python thu_ma.py <thu_ma.exe> <thư mục nháp>
import json, os, struct, subprocess, sys, zlib
import numpy as np
EXE, NHAP = sys.argv[1], sys.argv[2]
MAU = os.path.join(NHAP, 'mau'); os.makedirs(MAU, exist_ok=True)
hong = 0
def dat(ten, ok, them=''):
    global hong
    hong += not ok
    print(('ĐẠT  ' if ok else 'HỎNG ') + ten + ('  ' + str(them) if them != '' else ''))
def chay(*a): return subprocess.run([EXE, *map(str, a)], capture_output=True, timeout=300)
def ff(*a): subprocess.run(['ffmpeg', '-y', '-v', 'error', '-nostdin', *map(str, a)], check=True)
def nguon(tan, kenh, giay):  # tiếng quét tần, nhiễu, có nhịp: mỗi chỗ một khác để phép thử nhảy có nghĩa
    t = np.arange(int(tan * giay)) / tan; r = np.random.default_rng(7)
    a = .35 * np.sin(2 * np.pi * (200 * t + 60 * t * t)) * (.6 + .4 * np.sin(5 * t)) + .08 * r.normal(size=t.size)
    b = .3 * np.sin(2 * np.pi * (900 * t - 9 * t * t)) + .05 * r.normal(size=t.size)
    x = np.stack([a, b], 1)[:, :kenh]
    p = os.path.join(MAU, f'goc_{tan}_{kenh}_{giay}.wav')
    if not os.path.exists(p):
        d = (np.clip(x, -.99, .99) * 32767).astype('<i2').tobytes()
        with open(p, 'wb') as f:
            f.write(b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, kenh, tan, tan * kenh * 2, kenh * 2, 16) + b'data' + struct.pack('<I', len(d)) + d)
    return p
def png():
    def k(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    r = np.random.default_rng(1).integers(0, 256, (200, 601), dtype=np.uint8); r[:, 0] = 0
    p = os.path.join(MAU, 'bia.png')
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + k(b'IHDR', struct.pack('>IIBBBBB', 200, 200, 8, 2, 0, 0, 0)) + k(b'IDAT', zlib.compress(r.tobytes())) + k(b'IEND', b''))
    return p
THE = ['-metadata', 'title=Đường về quê ngoại', '-metadata', 'artist=Nguyễn Thị Ánh', '-metadata', 'album=Tuyển tập số 1']
MONG = '1|Đường về quê ngoại|Nguyễn Thị Ánh|Tuyển tập số 1'
mau = [  # tên, tần số, kênh, giây, tham số
    ('cbr_44_st', 44100, 2, 20, ['-b:a', '128k']), ('cbr_44_mono', 44100, 1, 20, ['-b:a', '64k']),
    ('cbr_48_st', 48000, 2, 20, ['-b:a', '192k']), ('cbr_22_mono', 22050, 1, 20, ['-b:a', '48k']),
    ('cbr_16_mono', 16000, 1, 20, ['-b:a', '32k']),
    ('vbr_44_st', 44100, 2, 20, ['-q:a', '4']), ('vbr_48_mono', 48000, 1, 20, ['-q:a', '5']), ('vbr_22_st', 22050, 2, 20, ['-q:a', '6']),
    ('abr_44_st', 44100, 2, 20, ['-abr', '1', '-b:a', '112k']),
    ('cbr_khong_xing', 44100, 2, 20, ['-b:a', '128k', '-write_xing', '0']), ('vbr_khong_xing', 44100, 2, 20, ['-q:a', '4', '-write_xing', '0']),
    ('cbr_320', 44100, 2, 20, ['-b:a', '320k']),
]
bia = png()
for ten, tan, kenh, giay, ts in mau:
    g, p = nguon(tan, kenh, giay), os.path.join(MAU, ten + '.mp3')
    ff('-i', g, '-c:a', 'libmp3lame', *ts, p)
the = {}
g = nguon(44100, 2, 20)
for ten, ts in [('id3v23_bia', ['-id3v2_version', '3']), ('id3v24_bia', ['-id3v2_version', '4'])]:
    p = the[ten] = os.path.join(MAU, ten + '.mp3')
    ff('-i', g, '-i', bia, '-map', '0:a', '-map', '1:v', '-c:a', 'libmp3lame', '-b:a', '128k', '-c:v', 'copy', '-disposition:v', 'attached_pic', *THE, *ts, p)
    mau.append((ten, 44100, 2, 20, None))
def so_pcm(ten, p, kenh):
    raw, ref = os.path.join(NHAP, 'a.raw'), os.path.join(NHAP, 'b.raw')
    r = chay('giai', p, raw)
    if r.returncode: dat(ten, False, r.stdout.decode('utf-8', 'replace') + f' mã {r.returncode}'); return None
    j = json.loads(r.stdout)
    ff('-i', p, '-map', '0:a', '-f', 's16le', '-c:a', 'pcm_s16le', ref)
    a, b = (np.fromfile(x, '<i2').reshape(-1, kenh).astype(int) for x in (raw, ref))
    n = min(len(a), len(b)); d = np.abs(a[:n] - b[:n])
    j.update(ff=len(b), lech=int(d.max()) if n else -1)
    return j
nhanh = []
for ten, tan, kenh, giay, ts in mau:
    p = os.path.join(MAU, ten + '.mp3'); j = so_pcm(ten, p, kenh)
    if not j: continue
    ok = j['tan'] == tan and j['kenh'] == kenh and j['lech'] <= 2 and abs(j['khung'] - j['ff']) <= 0 and abs(j['dai'] - giay * 1000) < 700
    dat('giải ' + ten, ok, f"lệch tối đa {j['lech']} LSB, {j['khung']}/{j['ff']} khung, dài {j['dai']} ms, mở đọc {j['moDoc']} byte")
    nhanh.append(giay / j['giay'])
    r = chay('nhay', p, 0, 1, 1500, 7321, 15000, 19000, 3000)
    d = [json.loads(x) for x in r.stdout.decode().splitlines()] if r.returncode == 0 else []
    khung = 1152 if tan > 24000 else 576
    ok = len(d) == 7 and all(abs(x['lech']) <= khung and x['sai'] < 1.5 for x in d)
    dat('nhảy ' + ten, ok, 'lệch chỗ ' + ','.join(str(x['lech']) for x in d) + ' mẫu; sai ' + str(max((x['sai'] for x in d), default=-1)))
for ten, p in the.items():
    r = chay('the', p).stdout.decode().strip(); dat('thẻ ' + ten, r == MONG, r)
# ID3v1 (latin/utf-8), ID3v2.2 tự tạo, UTF-16
am = open(os.path.join(MAU, 'cbr_khong_xing.mp3'), 'rb').read()
if am[:3] == b'ID3':
    am = am[10 + ((am[6] << 21) | (am[7] << 14) | (am[8] << 7) | am[9]):]
def ghi(t, b): q = os.path.join(MAU, t); open(q, 'wb').write(b); return q
v1 = b'TAG' + 'Bài ca'.encode().ljust(30, b'\0') + 'Hoàng Việt'.encode().ljust(30, b'\0') + b'Album'.ljust(30, b'\0') + b'2020' + b'\0' * 30 + b'\x05'
r = chay('the', ghi('id3v1.mp3', am + v1)).stdout.decode().strip(); dat('thẻ ID3v1', r == '1|Bài ca|Hoàng Việt|Album', r)
def syn(n): return bytes([(n >> 21) & 127, (n >> 14) & 127, (n >> 7) & 127, n & 127])
def k22(i, s): d = b'\x01' + b'\xff\xfe' + s.encode('utf-16-le'); return i + len(d).to_bytes(3, 'big') + d
t = k22(b'TT2', 'Mưa đêm') + k22(b'TP1', 'Lê Thương') + k22(b'TAL', 'Đĩa 2')
r = chay('the', ghi('id3v22.mp3', b'ID3\x02\0\0' + syn(len(t)) + t + am)).stdout.decode().strip(); dat('thẻ ID3v2.2 UTF-16', r == '1|Mưa đêm|Lê Thương|Đĩa 2', r)
def un(b):
    o = bytearray()
    for i, x in enumerate(b):
        o.append(x)
        if x == 255 and (i + 1 == len(b) or b[i + 1] == 0 or b[i + 1] >= 0xE0): o.append(0)
    return bytes(o)
def k23(i, s): d = b'\x01\xff\xfe' + s.encode('utf-16-le'); return i + len(d).to_bytes(4, 'big') + b'\0\0' + d
t = un(k23(b'TIT2', 'Mưa đêm') + k23(b'TPE1', 'Lê Thương'))
r = chay('the', ghi('id3v23_go.mp3', b'ID3\x03\0\x80' + syn(len(t)) + t + am)).stdout.decode().strip(); dat('thẻ ID3v2.3 chèn byte', r == '1|Mưa đêm|Lê Thương|', r)
def k24(i, s): d = un(b'\x01\xff\xfe' + s.encode('utf-16-le')); return i + syn(len(d)) + b'\0\x02' + d
t = k24(b'TIT2', 'Mưa đêm') + k24(b'TPE1', 'Lê Thương')
r = chay('the', ghi('id3v24_go.mp3', b'ID3\x04\0\x80' + syn(len(t)) + t + am)).stdout.decode().strip(); dat('thẻ ID3v2.4 chèn byte', r == '1|Mưa đêm|Lê Thương|', r)
# VBRI: khung đầu câm mang bảng, dựng từ tệp VBR không Xing
vb = open(os.path.join(MAU, 'vbr_khong_xing.mp3'), 'rb').read()
if vb[:3] == b'ID3': vb = vb[10 + ((vb[6] << 21) | (vb[7] << 14) | (vb[8] << 7) | vb[9]):]
BR = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320]
o, dai = 0, []
while o + 4 <= len(vb) and vb[o] == 255 and vb[o + 1] >> 5 == 7:
    n = 144000 * BR[vb[o + 2] >> 4] // 44100 + ((vb[o + 2] >> 1) & 1); dai.append(n); o += n
buoc = 8; muc = [sum(dai[i:i + buoc]) for i in range(0, len(dai), buoc)]
dau = b'\xff\xfb\x90\x64' + b'\0' * 32 + b'VBRI' + struct.pack('>HHHIIHHHH', 1, 0, 75, o + 417, len(dai), len(muc), 1, 2, buoc) + b''.join(struct.pack('>H', x) for x in muc)
q = ghi('vbri.mp3', dau.ljust(417, b'\0') + vb[:o]); j = so_pcm('vbri', q, 2)
if j: dat('giải VBRI', abs(j['dai'] - len(dai) * 1152 / 44.1) < 60, f"dài {j['dai']} ms, thật {len(dai) * 1152 / 44.1:.0f}")
r = chay('nhay', q, 1500, 15000); d = [json.loads(x) for x in r.stdout.decode().splitlines()]
dat('nhảy VBRI', len(d) == 2 and all(abs(x['lech']) <= 1152 and x['sai'] < 1.5 for x in d), d)
# tệp dài: 3 giờ, CBR có Info, CBR trần, VBR có Xing
DAI = [('dai_cbr', ['-b:a', '32k']), ('dai_cbr_tran', ['-b:a', '32k', '-write_xing', '0']), ('dai_vbr', ['-q:a', '9'])]
nguon(16000, 1, 20)
lam = [subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-nostdin', '-stream_loop', '539', '-i', nguon(16000, 1, 20), '-t', '10800', '-c:a', 'libmp3lame', '-compression_level', '9', *ts, os.path.join(MAU, ten + '.mp3')]) for ten, ts in DAI]
for x in lam: x.wait()
for ten, ts in DAI:
    p = os.path.join(MAU, ten + '.mp3')
    r = chay('mo', p, 0, 3600000, 9000000); L = [json.loads(x) for x in r.stdout.decode().splitlines()] if r.returncode == 0 else []
    ok = len(L) == 4 and abs(L[0]['dai'] - 10800000) < 2000 and L[0]['doc'] < 200000 and all(x['doc'] < 400000 and x['ms'] < 100 for x in L)
    dat('tệp 3 giờ ' + ten, ok, L if not ok else f"mở đọc {L[0]['doc']} byte trong {L[0]['lan']} lần; nhảy xa đọc ≤ {max(x['doc'] for x in L[1:])} byte")
# WAV
for ten, tan, kenh, ts in [('wav_st', 44100, 2, []), ('wav_mono', 22050, 1, [])]:
    p = os.path.join(MAU, ten + '.wav'); ff('-i', nguon(tan, kenh, 20), *THE, '-c:a', 'pcm_s16le', p)
    j = so_pcm(ten, p, kenh); dat('giải ' + ten, bool(j) and j['lech'] == 0 and j['khung'] == j['ff'] and j['dai'] == 20000, j)
    r = chay('nhay', p, 0, 1500, 15000); d = [json.loads(x) for x in r.stdout.decode().splitlines()]
    dat('nhảy ' + ten, len(d) == 3 and all(x['lech'] == 0 and x['sai'] == 0 for x in d))
p = os.path.join(MAU, 'wav24.wav'); ff('-i', nguon(44100, 2, 20), '-c:a', 'pcm_s24le', p); r = chay('giai', p, os.path.join(NHAP, 'a.raw'))
dat('WAV 24 bit bị từ chối gọn', r.returncode == 1 and b'LOI' in r.stdout, r.stdout.decode().strip())
# tệp hỏng: mẫu ngắn cho nhanh
def ngan(ten, *a): p = os.path.join(MAU, ten); ff('-t', 3, *a, p); return p
bo = [ngan('p_cbr.mp3', '-i', g, '-b:a', '128k', '-write_xing', '0', '-id3v2_version', 0), ngan('p_vbr.mp3', '-i', g, '-q:a', '5'), ngan('p_the.mp3', '-i', the['id3v23_bia'], '-map', '0', '-c', 'copy', *THE),
      ngan('p.wav', '-i', nguon(22050, 1, 20), '-c:a', 'pcm_s16le'), os.path.join(MAU, 'id3v24_go.mp3'), q]
for i, p in enumerate(bo):
    r = chay('pha', p, 300, i + 1)
    ok = r.returncode == 0; j = json.loads(r.stdout) if ok else {}
    dat('300 biến thể hỏng ' + os.path.basename(p), ok and j['lauNhat'] < 2, j or f'mã thoát {r.returncode & 0xffffffff:#x}')
for ten, b in [('rong', b''), ('mot', b'\xff'), ('khong', b'\0' * 50000), ('ff', b'\xff' * 50000), ('id3_to', b'ID3\x04\0\0\x7f\x7f\x7f\x7f' + b'\0' * 100)]:
    r = chay('giai', ghi(ten + '.mp3', b), os.path.join(NHAP, 'a.raw')); dat('tệp lạ ' + ten, r.returncode == 1 and b'LOI' in r.stdout, r.stdout.decode().strip())
print(f'Nhanh nhất/chậm nhất so thời gian thực trên máy tính: {max(nhanh):.0f}x / {min(nhanh):.0f}x')
print('KẾT QUẢ GIẢI MÃ:', 'ĐẠT' if not hong else f'{hong} phép HỎNG'); sys.exit(hong > 0)
