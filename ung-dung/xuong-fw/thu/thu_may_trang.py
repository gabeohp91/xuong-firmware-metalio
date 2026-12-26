"""Bật máy ảo như trên một máy tính trắng: PATH chỉ có Windows, và mọi thư viện máy ảo nạp vào phải nằm trong gói hoặc của Windows.
Máy của người viết có sẵn bộ dựng nên thiếu thư viện vẫn chạy được; phép thử này bắt đúng chuyện đó.
Dùng: python thu_may_trang.py <tệp chạy: bản portable, hoặc exe đã cài> <thư mục nháp chưa có> [bản portable cũ]
Có bản cũ thì mở bản cũ trước, rồi chép bản mới đè lên cùng thư mục dữ liệu, như người dùng cập nhật."""
import json, os, re, shutil, subprocess, sys, time, urllib.parse, urllib.request
from pathlib import Path
exe0, T = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(); assert not T.exists(), "thư mục nháp đã có"
hong = 0
def ghi(ten, dat, them=""):
    global hong; hong += not dat; print("ĐẠT " if dat else "HỎNG", ten, f" [{them}]" if them else "", flush=True)
W = os.environ["SystemRoot"]; NHA = T / "Xưởng của tôi"; NHA.mkdir(parents=True); LA = T / "LocalAppData"; LA.mkdir(); (T / "may.bin").write_bytes(b"\xff" * (16 << 20))
if (exe0.parent / "kem_theo").is_dir(): exe = exe0      # bản cài: phần đi kèm nằm cạnh tệp chạy
else: exe = NHA / exe0.name; shutil.copy(exe0, exe)
env = {x: os.environ[x] for x in ("SystemRoot", "SystemDrive", "TEMP", "TMP", "USERPROFILE", "APPDATA", "ProgramData", "ProgramFiles", "NUMBER_OF_PROCESSORS", "PROCESSOR_ARCHITECTURE", "OS") if x in os.environ}
env.update(PATH=f"{W}\\System32;{W}", LOCALAPPDATA=str(LA), XUONG_MAY_GIA=str(T / "may.bin"))
def mo(e): return subprocess.Popen([str(e), "--khong-cua-so"], env=env, stdout=subprocess.PIPE, creationflags=0x08000000)
if len(sys.argv) > 3: cu = NHA / "ban_cu.exe"; shutil.copy(sys.argv[3], cu); q = mo(cu); q.stdout.readline(); q.kill(); q.wait()
p = mo(exe)
def ps(lenh): return subprocess.run(["powershell", "-NoProfile", "-Command", "[Console]::OutputEncoding=[Text.Encoding]::UTF8;" + lenh], capture_output=True, text=True, encoding="utf-8", creationflags=0x08000000).stdout
try:
    U = re.search(r"XUONG (\S+)", p.stdout.readline().decode())[1]; ma = re.search(r'name="ma" content="(\w+)"', urllib.request.urlopen(U).read().decode())[1]
    def goi(d, post=False, **t):
        r = urllib.request.Request(f"{U}{d}?{urllib.parse.urlencode(t)}", data=b"" if post else None, headers={"x-xuong": ma})
        return urllib.request.urlopen(r, timeout=30).read()
    fw = [x for x in json.loads(goi("api/thu-vien")) if x["ten"].startswith("Bản tốt")]; ghi("có EDT-OS trong thư viện", bool(fw), ", ".join(x["ten"] for x in fw))
    for x in fw:
        goi("api/ao/mo", True, id=x["id"], kieu="nhanh"); mau = 0
        for _ in range(60):
            time.sleep(.5); mau = len(set(goi("ao/anh", v=-1)[:400000]))
            if mau > 1: break
        ghi(f"{x['ten']}: bấm Bật thì màn máy ảo có hình", mau > 1, f"{mau} mức xám")
        ds = [y for y in ps(f"Get-CimInstance Win32_Process -Filter 'ParentProcessId={p.pid}' | Where-Object Name -eq 'program.exe' | ForEach-Object {{ (Get-Process -Id $_.ProcessId).Modules.FileName }}").splitlines() if y.strip()]
        la = [y for y in ds if not y.lower().startswith((str(T).lower(), W.lower()))]; ghi(f"{x['ten']}: mọi thư viện nằm trong gói hoặc của Windows", len(ds) > 5 and not la, f"{len(ds)} thư viện" + (", ngoài gói: " + "; ".join(la) if la else ""))
        goi("api/ao/tat", True)
finally: p.kill(); p.wait(); time.sleep(1); shutil.rmtree(T, ignore_errors=True)
print("ĐẠT HẾT" if not hong else f"{hong} mục hỏng"); sys.exit(hong > 0)
