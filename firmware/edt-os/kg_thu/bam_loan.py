"""Bấm loạn firmware Kính giấy trên simulator: mỗi hạt giống một máy, thao tác ngẫu nhiên nhưng lặp lại được.
Dùng: bam_loan.py [số máy=10] [số thao tác=350] [hạt đầu=1]     Nhật ký máy hỏng: 2_process/kg_kiem/loan-<hạt>.log"""
import os, random, re, shutil, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from kiem_man import EXE, O_DAY, RA, THE
may, so, dau = (int(x) for x in (sys.argv[1:] + ["10", "350", "1"][len(sys.argv) - 1:]))
def lenh(h):
    r = random.Random(h); t = 1500; ra = []
    diem = [(x, 1110) for x in (103, 262, 421, 580)] + [(71, 138), (613, 138), (342, 608)]   # thanh dưới, nút lùi, nút phải, giữa màn
    for _ in range(so):
        k = r.random(); t += r.choice((60, 120, 200, 200, 350))
        x, y = (r.choice(diem) if r.random() < .35 else (r.randrange(10, 674), r.randrange(10, 1206)))
        if k < .62: ra.append(f"{t}:TAP:{x},{y}")
        elif k < .70: ra.append(f"{t}:TAP:{x},{y},800"); t += 800
        elif k < .80: a, b = r.choice([((560, y), (120, y)), ((120, y), (560, y)), ((x, 1000), (x, 250)), ((x, 40), (x, 700))]); ra.append(f"{t}:SWIPE:{a[0]},{a[1]},{b[0]},{b[1]},150"); t += 200
        else: ra.append(f"{t}:{r.choice(['PREV', 'NEXT', 'NEXT', 'NEXT', 'UP', 'DOWN', 'ENTER', 'HOME', 'PREV:900', 'NEXT:900', 'HOME:900', 'POWER'])}"); t += 100
    return "\n".join(ra + [f"{t + 1500}:QUIT"])
def chay(h):
    luc = time.time()
    with tempfile.TemporaryDirectory(prefix="loan_", dir=RA) as tam:
        the = Path(tam) / "sd"; shutil.copytree(THE, the); kb = Path(tam) / "kb.txt"; kb.write_text(lenh(h), encoding="utf-8")
        e = dict(os.environ, PATH=rf"C:\msys64\ucrt64\bin;{os.environ['PATH']}", CROSSPOINT_SIM_SD=the.as_posix(), CROSSPOINT_SIM_HTTP_PORT=str(18400 + h % 100), CROSSPOINT_SIM_INPUT_SCRIPT="@" + kb.as_posix(), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", CROSSPOINT_SIM_TIME="1798079400", CROSSPOINT_SIM_HTTP_ROUTES=(O_DAY / "mang_gia.json").as_posix())
        try: k = subprocess.run([str(EXE)], cwd=EXE.parent, env=e, timeout=200, stdout=subprocess.PIPE, stderr=subprocess.STDOUT); ma, log = k.returncode, k.stdout.decode("utf-8", "replace")
        except subprocess.TimeoutExpired as x: ma, log = "treo", (x.stdout or b"").decode("utf-8", "replace")
        shutil.copy(kb, RA / f"loan-{h}.txt")
    (RA / f"loan-{h}.log").write_text(log, encoding="utf-8")
    return h, ma, log, time.time() - luc
if __name__ == "__main__":
    RA.mkdir(parents=True, exist_ok=True); hong = 0; man = {}
    with ThreadPoolExecutor(10) as x:
        for h, ma, log, g in x.map(chay, range(dau, dau + may)):
            for m in re.findall(r"\[KG\] ve (\w+)", log): man[m] = man.get(m, 0) + 1
            hong += ma != 0; cuoi = [d for d in log.splitlines() if d.strip()][-3:]
            print(f"{'HỎNG' if ma else 'ĐẠT '} hạt {h}: mã {ma}, {len(re.findall(r'.KG. (?:cham|phim|vuot)', log))} thao tác, {g:.0f}s" + ("\n      " + "\n      ".join(c[:220] for c in cuoi) if ma else ""))
            for e in sorted(set(re.sub(r"^\[\d+\] *", "", d) for d in re.findall(r".*\[ERR\].*", log)))[:5]: print("      ·", e[:180])
    print(f"Đã qua {len(man)} màn:", ", ".join(f"{k} {v}" for k, v in sorted(man.items(), key=lambda q: -q[1]))); sys.exit(hong > 0)
