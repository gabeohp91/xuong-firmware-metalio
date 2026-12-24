"""Soát lỗi cú pháp mọi tệp src/kinhgiay cùng lúc, không liên kết. Dùng: soat_loi.py [tên tệp...]"""
import json, os, subprocess, sys, re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
FW = Path(__file__).resolve().parents[1] / "crosspoint"
os.environ["PATH"] = r"C:\msys64\ucrt64\bin;" + os.environ["PATH"]; os.environ.pop("MSYSTEM", None)
db = json.loads((FW / "compile_commands.json").read_text(encoding="utf-8"))
ds = [d for d in db if "kinhgiay" in d["file"].replace("\\", "/") and d["file"].endswith(".cpp") and (len(sys.argv) < 2 or Path(d["file"]).name in sys.argv[1:])]
def chay(d):
    c = re.sub(r" -o \S+", " -fsyntax-only -Wall -Wno-unused-function -Wno-misleading-indentation", d["command"], count=1).replace(" -c ", " ")
    r = subprocess.run(c, cwd=FW, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return Path(d["file"]).name, r.returncode, r.stderr
hong = 0
with ThreadPoolExecutor(8) as x:
    for t, m, l in x.map(chay, ds):
        loi = [i for i in l.splitlines() if re.search(r"error:|kinhgiay.*warning:", i)]
        hong += m != 0
        if loi: print(f"== {t}"); print("\n".join(i[:330] for i in loi[:14]))
print(f"{len(ds)} tệp, {hong} hỏng")
