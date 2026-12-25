"""Thử bản chạy thẳng trên một desktop ẩn: không hiện cửa sổ nào trước mặt người dùng, không đụng máy thật.
Dùng: python thu_chay_thang.py <XuongFirmware-x.y.z-portable.exe> <thư mục nháp chưa có>"""
import ctypes, os, shutil, subprocess, sys, time
from ctypes import wintypes as w
from pathlib import Path
exe0, T = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(); assert not T.exists(), "thư mục nháp đã có"
u, k = ctypes.WinDLL("user32", use_last_error=True), ctypes.WinDLL("kernel32", use_last_error=True); hong = 0
class SI(ctypes.Structure): _fields_ = [("cb", w.DWORD), ("r", w.LPWSTR), ("desk", w.LPWSTR), ("title", w.LPWSTR)] + [(c, w.DWORD) for c in "abcdefgh"] + [("sw", w.WORD), ("cr", w.WORD), ("r2", ctypes.c_void_p), ("i", w.HANDLE), ("o", w.HANDLE), ("e", w.HANDLE)]
class PI(ctypes.Structure): _fields_ = [("p", w.HANDLE), ("t", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]
u.CreateDesktopW.restype = w.HANDLE; u.CreateDesktopW.argtypes = [w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
EP = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM); u.EnumDesktopWindows.argtypes = [w.HANDLE, EP, w.LPARAM]; u.EnumChildWindows.argtypes = [w.HWND, EP, w.LPARAM]; u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
k.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]; k.GetExitCodeProcess.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]; k.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
TEN = f"xuong_thu_{os.getpid()}"; D = u.CreateDesktopW(TEN, None, None, 0, 0x10000000, None); assert D
def ghi(ten, dat, them=""):
    global hong; hong += not dat; print("ĐẠT " if dat else "HỎNG", ten, f" [{them}]" if them else "", flush=True)
def mo(exe, env):
    si, pi = SI(), PI(); si.cb = ctypes.sizeof(si); si.desk = TEN; moi = ctypes.create_unicode_buffer("\0".join(f"{a}={b}" for a, b in sorted(env.items(), key=lambda x: x[0].upper())) + "\0\0")
    assert k.CreateProcessW(str(exe), None, None, None, False, 0x400, moi, str(exe.parent), ctypes.byref(si), ctypes.byref(pi)), ctypes.get_last_error(); return pi
def chu(h): b = ctypes.create_unicode_buffer(2000); u.GetWindowTextW(w.HWND(h), b, 2000); return b.value
def lop(h): b = ctypes.create_unicode_buffer(200); u.GetClassNameW(w.HWND(h), b, 200); return b.value
def cua_so(pid):
    ra = []
    def f(h, _):
        p = w.DWORD(); u.GetWindowThreadProcessId(w.HWND(h), ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(w.HWND(h)): ra.append(h)
        return True
    u.EnumDesktopWindows(D, EP(f), 0); return ra
def con(h):
    ra = []; u.EnumChildWindows(w.HWND(h), EP(lambda c, _: ra.append((lop(c), chu(c))) or True), 0); return ra
def cho(f, s=40):
    t = time.time()
    while time.time() - t < s:
        r = f()
        if r: return r
        time.sleep(.2)
def het(pi, s=15): r = k.WaitForSingleObject(pi.p, s * 1000) == 0; c = w.DWORD(); k.GetExitCodeProcess(pi.p, ctypes.byref(c)); return c.value if r else None
def dong(pi, h): u.PostMessageW(h, 0x10, 0, 0); m = het(pi); m is None and k.TerminateProcess(pi.p, 9); return m

# Máy trắng: chỉ có thư mục của Windows trong PATH, thư mục dữ liệu người dùng rỗng.
goc = os.environ["SystemRoot"]; LA = T / "LocalAppData"; NHA = T / "Xưởng của tôi"; NHA.mkdir(parents=True); LA.mkdir(); (T / "may.bin").write_bytes(b"\xff" * (16 << 20))
env = {x: os.environ[x] for x in ("SystemRoot", "SystemDrive", "TEMP", "TMP", "USERPROFILE", "APPDATA", "ProgramData", "ProgramFiles", "ProgramFiles(x86)", "NUMBER_OF_PROCESSORS", "PROCESSOR_ARCHITECTURE", "OS", "COMPUTERNAME", "USERNAME") if x in os.environ}
env.update(PATH=f"{goc}\\System32;{goc}", LOCALAPPDATA=str(LA), XUONG_MAY_GIA=str(T / "may.bin")); exe = NHA / exe0.name; shutil.copy(exe0, exe); DL = NHA / "Xuong firmware - du lieu"; dau = DL / "2_process/xuong/kem_theo.txt"

t = time.time(); pi = mo(exe, env); h = cho(lambda: [x for x in cua_so(pi.pid) if chu(x).startswith("Xưởng firmware")]); ghi("mở được cửa sổ, đường dẫn có dấu và dấu cách", bool(h), f"{time.time() - t:.1f} giây")
ghi("cửa sổ có trang web bên trong", bool(cho(lambda: h and [c for c in con(h[0]) if "Chrome" in c[0] or "WebView" in c[0]])))
bt = list((DL / "3_output/ban_tot").glob("*/firmware/firmware.bin")); ghi("EDT-OS, máy ảo, thẻ mẫu nằm cạnh tệp chạy", len(bt) == 1 and (bt[0].parents[1] / "simulator/program.exe").exists() and (DL / "2_process/kg_the/CaiThem/CongCu/Sudoku.lua").exists(), ", ".join(str(b.relative_to(DL).parents[1]) for b in bt))
ghi("có hướng dẫn và giấy phép", all((DL / f).stat().st_size > 500 for f in ("HUONG_DAN.txt", "DOC_TRUOC.txt", "GIAY_PHEP.txt") if (DL / f).exists() or ghi(f, False)))
ghi("dữ liệu cửa sổ nằm cùng chỗ", bool(cho(lambda: (DL / "2_process/xuong/cua_so").is_dir() and any((DL / "2_process/xuong/cua_so").iterdir())))); ghi("không để gì ở nơi khác", not (LA / "XuongFirmware").exists())
m = dong(pi, h[0]) if h else None; ghi("đóng cửa sổ thì thoát hẳn", m == 0, f"mã {m}")
luc = dau.stat().st_mtime_ns; (DL / "HUONG_DAN.txt").unlink(); time.sleep(1); t = time.time(); pi = mo(exe, env); h = cho(lambda: [x for x in cua_so(pi.pid) if chu(x).startswith("Xưởng firmware")]); s = time.time() - t; ghi("mở lần sau không bung lại", bool(h) and dau.stat().st_mtime_ns == luc and not (DL / "HUONG_DAN.txt").exists(), f"{s:.1f} giây"); h and dong(pi, h[0])

pi = mo(exe, env | {"WEBVIEW2_BROWSER_EXECUTABLE_FOLDER": str(T / "khong_co")}); h = cho(lambda: [x for x in cua_so(pi.pid) if lop(x) == "#32770"], 20); c = " ".join(x[1] for x in con(h[0])) if h else ""; ghi("thiếu WebView2 thì báo rõ", "WebView2" in c and "Microsoft" in c, c.replace("\n", " ")[:90])
if h: u.PostMessageW(h[0], 0x111, 2, 0)      # nút Cancel: không mở trình duyệt
m = het(pi); ghi("bấm Huỷ thì thoát", m == 1, f"mã {m}"); m is None and k.TerminateProcess(pi.p, 9)

kin = T / "chi_doc"; kin.mkdir(); e2 = kin / exe0.name; shutil.copy(exe0, e2); ai = f"{os.environ['USERDOMAIN']}\\{os.environ['USERNAME']}"
subprocess.run(["icacls", str(kin), "/deny", f"{ai}:(WD,AD)"], capture_output=True, check=True)
try:
    p = subprocess.Popen([str(e2), "--khong-cua-so"], env=env, stdout=subprocess.PIPE, creationflags=0x08000000); d = p.stdout.readline().decode(); ghi("thư mục không ghi được thì cất dữ liệu ở LocalAppData", d.startswith("XUONG http") and bool(list((LA / "XuongFirmware/3_output/ban_tot").glob("*"))) and not (kin / DL.name).exists()); p.kill(); p.wait()
finally: subprocess.run(["icacls", str(kin), "/remove:d", ai], capture_output=True)
u.CloseDesktop(D); time.sleep(1); shutil.rmtree(T, ignore_errors=True); print(f"{'ĐẠT HẾT' if not hong else f'{hong} mục hỏng'}"); sys.exit(hong > 0)
