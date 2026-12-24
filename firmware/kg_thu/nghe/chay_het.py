# Dựng và chạy hết phép thử phần nghe (giải mã MP3, WAV và giọng đọc) trên máy tính, khoảng một phút.
# Dùng: python chay_het.py [--nhap <thư mục nháp>] [--giong <tệp .vtts>] [--tu-dien <lex_en.bin>] [--wav <thư mục WAV ra>]
import argparse, concurrent.futures as cf, json, os, shutil, struct, subprocess, sys, tempfile, time
import numpy as np
DAY = os.path.dirname(os.path.abspath(__file__))
GOC = os.path.normpath(os.path.join(DAY, '..', '..', '..'))
MA = os.path.join(GOC, '.source', 'crosspoint')
MAY = os.path.join(GOC, '2_process', 'kg_giong_thu')
a = argparse.ArgumentParser()
a.add_argument('--nhap'); a.add_argument('--giong', default=os.path.join(MAY, 'tep_cho_the', 'vtts-vien-nu10-m-v0.11.q8.vtts'))
a.add_argument('--tu-dien', default=os.path.join(MAY, 'tep_cho_the', 'lex_en.bin')); a.add_argument('--wav', default=MAY)
a = a.parse_args()
tu_tao = not a.nhap
NHAP = a.nhap or tempfile.mkdtemp(prefix='kg_nghe_'); os.makedirs(NHAP, exist_ok=True)
GCC = 'C:/msys64/ucrt64/bin'
MT = dict(os.environ, PATH=GCC + os.pathsep + os.environ['PATH'], PYTHONIOENCODING='utf-8')
sys.stdout.reconfigure(encoding='utf-8')
bat = time.time(); hong = 0
def dat(ten, ok, them=''):
    global hong
    hong += not ok; print(('ĐẠT  ' if ok else 'HỎNG ') + ten + (f'  {them}' if them != '' else ''), flush=True)
def chay(*l, **k): return subprocess.run([str(x) for x in l], capture_output=True, env=MT, **k)
SR, VT, MM = os.path.join(MA, 'src', 'kinhgiay'), os.path.join(MA, 'lib', 'Vtts', 'src'), os.path.join(MA, 'lib', 'MiniMp3', 'src')
UB = ['-fsanitize=undefined', '-fsanitize-trap=undefined']; CPP = ['-std=gnu++2a', '-fno-exceptions', '-Wall', '-Wextra', '-Werror', '-Wno-missing-field-initializers']
viec = [(os.path.join(VT, f), ['-std=gnu17', '-fno-math-errno', '-Wall', '-Werror', '-Wno-unused-function', '-I' + VT] + UB) for f in os.listdir(VT) if f.endswith('.c')]
viec += [(os.path.join(MM, 'minimp3.c'), ['-std=gnu17']), (os.path.join(DAY, 'chan_bo_nho.c'), [])]
viec += [(os.path.join(SR, f), CPP + UB + ['-I' + SR, '-I' + VT, '-I' + MM]) for f in ('kg_nghe_ma.cpp', 'kg_giong.cpp')]
viec += [(os.path.join(DAY, f), CPP + UB + ['-I' + SR]) for f in ('thu_ma.cpp', 'thu_giong.cpp')]
def dich(v):
    f, co = v; r = chay(GCC + ('/g++' if f.endswith('.cpp') else '/gcc'), '-O2', *co, '-c', f, '-o', os.path.join(NHAP, os.path.basename(f) + '.o'))
    return f, r.returncode, r.stderr.decode('utf-8', 'replace')
with cf.ThreadPoolExecutor(8) as x: kq = list(x.map(dich, viec))
for f, r, e in kq:
    if r: print(e)
dat('dịch', all(r == 0 for _, r, _ in kq), f'{len(kq)} tệp, không cảnh báo')
if hong: sys.exit(1)
o = lambda *n: [os.path.join(NHAP, x + '.o') for x in n]
CHUNG = o('chan_bo_nho.c') + ['-Wl,--wrap=malloc,--wrap=free', '-static']
r1 = chay(GCC + '/g++', *o('thu_ma.cpp', 'kg_nghe_ma.cpp', 'minimp3.c'), *CHUNG, '-o', os.path.join(NHAP, 'thu_ma.exe'))
r2 = chay(GCC + '/g++', *o('thu_giong.cpp', 'kg_giong.cpp', *[f for f in os.listdir(VT) if f.endswith('.c')]), *CHUNG, '-o', os.path.join(NHAP, 'thu_giong.exe'))
if r1.returncode or r2.returncode: print(r1.stderr.decode(), r2.stderr.decode()); sys.exit(1)
GI = os.path.join(NHAP, 'thu_giong.exe')
def nen(*l): return subprocess.Popen([str(x) for x in l], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=MT)
ma = nen(sys.executable, os.path.join(DAY, 'thu_ma.py'), os.path.join(NHAP, 'thu_ma.exe'), os.path.join(NHAP, 'ma'))
co_giong, co_td = os.path.exists(a.giong), os.path.exists(a.tu_dien)
if co_giong:
    pha = {'300 tệp giọng hỏng': nen(GI, 'phaGiong', a.giong, 300, 21), '2000 chuỗi chữ lạ': nen(GI, 'phaChu', a.giong, 2000, 22)}
    if co_td: pha['240 từ điển hỏng'] = nen(GI, 'phaTuDien', a.giong, a.tu_dien, 240, 23)
# viết lại câu, tách câu: so với kết quả mong đợi (tệp mau_chu.txt: "C|vào|ra" và "T|vào|câu 1|câu 2...")
sai = []; so = 0
for d in open(os.path.join(DAY, 'mau_chu.txt'), encoding='utf-8').read().splitlines():
    if not d or d[0] == '#': continue
    k, vao, *ra = d.split('|'); so += 1
    q = os.path.join(NHAP, 'v.txt'); open(q, 'w', encoding='utf-8', newline='\n').write(vao.replace('\\n', '\n') if k == 'T' else vao)
    r = chay(GI, *(['tach', q] if k == 'T' else ['chuan', q, 0])).stdout.decode('utf-8').splitlines()
    if r != ra: sai.append((vao, r))
dat('viết lại câu và tách câu', not sai, f'{so - len(sai)}/{so} mẫu' + (f' {sai}' if sai else ''))
def tieng(p, thu_muc):
    f = open(p, 'rb').read(); x = np.frombuffer(f[44:], '<i2').astype(float) / 32768
    dinh = np.abs(x).max(); on = 20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-9)
    k = x[:len(x) // 441 * 441].reshape(-1, 441); rms = 20 * np.log10(np.sqrt((k ** 2).mean(1)) + 1e-9)
    return dict(giay=len(x) / 22050, dinh=dinh, db=on, nen=np.percentile(rms, 3), cat=int((np.abs(x) >= .9999).sum()), nhay=np.abs(np.diff(x)).max())
def doc(tep_cau, thu_muc, td):
    os.makedirs(thu_muc, exist_ok=True)
    r = chay(GI, 'noi', a.giong, td, tep_cau, thu_muc); L = [x.split('\t') for x in r.stdout.decode('utf-8').splitlines()]
    if r.returncode: dat('đọc ' + tep_cau, False, r.stdout.decode('utf-8', 'replace')); return
    cau = dict(x.split('|')[0::2] for x in open(tep_cau, encoding='utf-8').read().splitlines() if x)
    tc = {x.split('|')[0]: float(x.split('|')[1]) for x in open(tep_cau, encoding='utf-8').read().splitlines() if x}
    rtf = []
    for t in L:
        if len(t) != 7: continue
        m = tieng(os.path.join(thu_muc, t[0] + '.wav'), thu_muc); rtf.append(float(t[4]) / m['giay'])
        tu = len(cau[t[0]].split()); nhip = tu * 1.0 / m['giay'] / tc[t[0]]
        ok = t[1] == '1' and 1 < nhip < 7 and .1 < m['dinh'] < 1 and -26 < m['db'] < -10 and m['cat'] == 0 and m['nhay'] < .8
        dat('đọc ' + t[0], ok, f"{m['giay']:.1f} giây, đỉnh {m['dinh']:.2f}, {m['db']:.1f} dBFS, nền {m['nen']:.0f} dB, {nhip:.1f} từ/giây")
    c = {t[0]: t[1:] for t in L if len(t) != 7}
    dat('dừng giữa chừng', c['dung'] == ['0', '2']); dat('câu rỗng', c['rong'] == ['1']); dat('chặn mở hai lần', c['hai'][0] == '0', c['hai'][1]); dat('đóng trả hết bộ nhớ', c['dong'] == ['0', '0'])
    n = [t for t in L if len(t) == 7]
    print(f'     PSRAM khi mở giọng: {int(n[0][6]) / 1024:.0f} KB; máy tính này đọc bằng {np.mean(rtf):.3f} thời gian thực, khúc đầu sau {np.mean([float(t[5]) for t in n]) * 1000:.0f} ms')
if co_giong:
    doc(os.path.join(DAY, 'cau_doc.txt'), a.wav, '-')
    if co_td: doc(os.path.join(DAY, 'cau_doc_anh.txt'), a.wav, a.tu_dien)
    for t, p in pha.items():
        s = p.communicate()[0].decode('utf-8', 'replace').strip(); dat(t, p.returncode == 0, s or f'mã thoát {p.returncode & 0xffffffff:#x}')
else: print('BỎ QUA giọng đọc: không thấy ' + a.giong)
s = ma.communicate()[0].decode('utf-8', 'replace'); print(s); dat('giải mã MP3, WAV', ma.returncode == 0)
if tu_tao: shutil.rmtree(NHAP, ignore_errors=True)
print(f'KẾT QUẢ: {"ĐẠT HẾT" if not hong else f"{hong} phép HỎNG"} sau {time.time() - bat:.0f} giây'); sys.exit(hong > 0)
