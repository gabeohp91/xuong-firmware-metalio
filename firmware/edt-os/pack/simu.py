"""Bộ simulator chuẩn cho firmware Metalio E-Ink 4 Plus.

  simu.py mo [--ban N] [--khong-dung]   dựng rồi mở trong vỏ máy của Xưởng firmware; dựng lỗi thì mở bản tốt gần nhất
             [--cua-so]                 mở cửa sổ riêng, chỉ có màn hình, phím bấm bằng bàn phím
  simu.py dung                          chỉ dựng simulator
  simu.py kiem [tên ...] [--chot]       chạy ẩn các kịch bản, soát chữ và ảnh; --chot nhận ảnh mới làm chuẩn
  simu.py firmware                      dựng firmware cho máy thật (không nạp)
  simu.py thu-quay-ve                   dựng một firmware cố ý sập rồi cho chạy trên chip ảo, xem có tự về bản cũ
  simu.py xuong [fw|ao|doi|may|chuan]    mở Xưởng firmware (exe ở gốc dự án): giả lập, kiểm thử, nạp, sao lưu, khôi phục, cứu máy
  simu.py kiem-may-ao [tên ...] [--ban N] cho firmware qua các tình huống hỏng linh kiện, mất điện, thẻ lỗi trên máy ảo
  simu.py luu "ghi chú"                 kiểm đạt thì dựng firmware và cất thành một bản tốt
  simu.py ds                            liệt kê các bản tốt
  simu.py quay-lai N                    đưa mã nguồn về bản tốt N; mã đang dở được cất sang nhánh cuu-ho-*

Mặc định là giao diện Kính giấy. Thêm --cu để làm với giao diện CrossPoint cũ.
"""
import argparse
import concurrent.futures
import contextlib
import datetime
import json
import msvcrt
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

GOC = Path(__file__).resolve().parents[2]
FW = GOC / ".source" / "crosspoint"
SIM = GOC / ".source" / "crosspoint-simulator"
PACK = GOC / ".source" / "pack"
KICH_BAN = PACK / "kich_ban"
ANH_CHUAN = PACK / "anh_chuan"
CHAY_THU = GOC / "2_process" / "chay_thu"
BAN_TOT = GOC / "3_output" / "ban_tot"
SACH = GOC / "1_input" / "sach_thu"
UCRT = Path(r"C:\msys64\ucrt64\bin")
CU = "--cu" in sys.argv                                    # giao diện CrossPoint cũ; mặc định là Kính giấy
if CU:
    sys.argv.remove("--cu")
MOI_SIM, MOI_FW = ("simulator_metalio_eink4_plus", "plus_vi") if CU else ("kg_sim", "kg_may")
THE_SD = GOC / "2_process" / ("the_sd" if CU else "the_kg")     # thẻ ảo khi mở simulator để dùng thử
KG_THU, KG_THE = GOC / ".source" / "kg_thu", GOC / "2_process" / "kg_the"
EXE = FW / ".pio" / "build" / MOI_SIM / "program.exe"
CHIP_AO = GOC / "1_input/cong_cu/esp-emu-1.6.0"
MAY_AO = GOC / ".source" / "bo_mach_ao"
CAU_HINH = ("platformio.local.ini", "gan_ban.py")  # nằm ngoài hai kho git nên cất và trả lại riêng
KHO = {"crosspoint": FW, "crosspoint-simulator": SIM}
SDK = FW / "freeink-sdk"      # kho con của crosspoint: cất trước, và khi quay lại thì đưa về đúng mốc crosspoint ghi


def dung_lai(loi):
    print("LỖI: " + loi)
    sys.exit(1)


def git(kho, *lenh, ok=False):
    kq = subprocess.run(["git", "-C", str(kho), *lenh], capture_output=True, text=True, encoding="utf-8")
    if kq.returncode and not ok:
        dung_lai(f"git {' '.join(lenh)}\n{kq.stderr}")
    return kq.stdout.strip()


# ---------------------------------------------------------------- dựng

@contextlib.contextmanager
def khoa_dung():
    """Hai lượt dựng cùng sinh lại lib/I18n/I18nKeys.h nên phải chờ nhau."""
    (FW / ".pio").mkdir(exist_ok=True)
    with open(FW / ".pio" / "simu.lock", "a+") as f:
        bao = False
        while True:
            try:
                f.seek(0)
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if not bao:
                    print("Đang có lượt dựng khác, chờ ...", flush=True)
                    bao = True
                time.sleep(1)
        try:
            yield
        finally:
            f.seek(0)
            msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, 1)


def pio(moi, so_ban="nhap", **them):
    # idf_tools của Espressif từ chối chạy khi thấy MSYSTEM (Git Bash).
    env = {k: v for k, v in os.environ.items() if k.upper() != "MSYSTEM"}
    if moi in ("simulator_metalio_eink4_plus", "kg_sim"):
        if not (UCRT / "gcc.exe").exists():
            dung_lai(f"thiếu MSYS2 UCRT64 ở {UCRT}")
        env["PATH"] = f"{UCRT};{env['PATH']}"
    env.update(PYTHONUTF8="1", PLATFORMIO_SETTING_ENABLE_TELEMETRY="no", CROSSPOINT_BAN=str(so_ban), **them)
    CHAY_THU.mkdir(parents=True, exist_ok=True)
    nhat_ky = CHAY_THU / f"dung_{moi}.log"
    shutil.copy(PACK / "platformio.local.ini", FW)
    print(f"Đang dựng {moi} ...", flush=True)
    luc = datetime.datetime.now()
    with khoa_dung(), open(nhat_ky, "w", encoding="utf-8") as f:
        ma = subprocess.run([str(GOC / ".venv/Scripts/pio.exe"), "run", "-e", moi, "-j", "10"], cwd=FW, env=env,
                            stdout=f, stderr=subprocess.STDOUT).returncode
    giay = (datetime.datetime.now() - luc).total_seconds()
    print(f"{'Dựng xong' if ma == 0 else 'DỰNG LỖI'} sau {giay:.0f} giây")
    if ma:
        dong = nhat_ky.read_text(encoding="utf-8", errors="replace").splitlines()
        print("\n".join([d for d in dong if re.search(r"error:|undefined reference|CRITICAL|Error \d", d)][:15]))
        print(f"Nhật ký: {nhat_ky}")
    elif moi == MOI_FW:   # Xưởng ghép ảnh 16 MB từ thư mục này, cần đủ bốn tệp
        nguon = max(cac_ban(), default=None)
        if nguon:
            shutil.copy(BAN_TOT / str(nguon) / "firmware/boot_app0.bin", FW / ".pio/build" / moi)
    return ma == 0


# ---------------------------------------------------------------- chạy

def moi_truong(the, cong, them=None):
    env = dict(os.environ, PATH=f"{UCRT};{os.environ['PATH']}", CROSSPOINT_SIM_SD=str(the).replace("\\", "/"),
               CROSSPOINT_SIM_HTTP_PORT=str(cong), CROSSPOINT_SIM_SCREEN_TEXT="1")
    env.update(them or {})
    return env


def nap_sach(the):
    if not CU:                                             # chép bộ sách truyện thử, chỉ thêm tệp chưa có
        if not KG_THE.exists():
            subprocess.run([sys.executable, str(KG_THU / "tao_the.py")], check=True)
        for f in KG_THE.rglob("*"):
            d = the / f.relative_to(KG_THE)
            if f.is_file() and not d.exists():
                d.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(f, d)
        return
    (the / "books").mkdir(parents=True, exist_ok=True)
    for sach in SACH.glob("*.epub"):
        if not (the / "books" / sach.name).exists():
            shutil.copy(sach, the / "books")


def doc_ban_dich(ten):
    dich = {}
    for dong in (FW / "lib/I18n/translations" / f"{ten}.yaml").read_text(encoding="utf-8").splitlines():
        khop = re.match(r'(STR_\w+): "(.*)"', dong)
        if khop:
            dich[khop[1]] = khop[2]
    return dich


def chu_tieng_anh():
    """Câu tiếng Anh đã có bản dịch khác: thấy trên màn hình tức là còn sót."""
    anh, viet = doc_ban_dich("english"), doc_ban_dich("vietnamese")
    con_dung = set(viet.values())
    return {v for k, v in anh.items() if len(v) > 2 and "%" not in v and viet.get(k, v) != v and v not in con_dung}


def chay_kich_ban(tep, exe, ra, so, tieng_anh):
    """Kịch bản: mỗi dòng một lệnh của simulator; SHOT:<tên> lưu ảnh; '#env A=B' đặt biến môi trường."""
    ten, them, lenh, anh = tep.stem, {}, [], []
    for dong in tep.read_text(encoding="utf-8").splitlines():
        dong = dong.strip()
        if dong.startswith("#env "):
            k, v = dong[5:].split("=", 1)
            them[k] = v
        elif dong and not dong.startswith("#"):
            khop = re.match(r"(\d+):SHOT:(\w+)$", dong)
            if khop:
                bmp = ra / f"{ten}-{khop[2]}.bmp"
                anh.append(bmp)
                dong = f"{khop[1]}:SHOT:{bmp.as_posix()}"
            lenh.append(dong)
    with tempfile.TemporaryDirectory(prefix="simu_") as tam:
        the = Path(tam) / "sd"
        nap_sach(the)
        kb = Path(tam) / "kb.txt"
        kb.write_text("\n".join(lenh), encoding="utf-8")
        them.update(CROSSPOINT_SIM_INPUT_SCRIPT=f"@{kb.as_posix()}", SDL_VIDEODRIVER="dummy",
                    CROSSPOINT_SIM_WAIT_TIMEOUT_MS="15000")
        try:
            kq = subprocess.run([str(exe)], cwd=exe.parent, env=moi_truong(the, 18100 + so, them), timeout=150,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            ma, log = kq.returncode, kq.stdout.decode("utf-8", "replace")
        except subprocess.TimeoutExpired as e:
            ma, log = "treo quá 150 giây", (e.stdout or b"").decode("utf-8", "replace")
    (ra / f"{ten}.log").write_text(log, encoding="utf-8")

    from PIL import Image
    loi, nhac, ban_dich = [], [], set(doc_ban_dich("vietnamese").values())
    if ma != 0:
        ly_do = re.findall(r"\[SIM\] (?:TEXT not on screen|WAIT timed out).*", log)
        loi.append(f"dừng bất thường (mã {ma}) {' '.join(ly_do)}")
    loi += [f"chữ tràn mép: {c}" for c in sorted(set(re.findall(r"\[SIM\] CUT: (.*)", log)))]
    man = {c.strip() for d in re.findall(r"\[SIM\] SCREEN:(.*)", log) for c in d.split(" | ")}
    loi += [f"còn tiếng Anh: {c}" for c in sorted(man & tieng_anh)]
    nhac += [f"chữ bị rút gọn: {c}" for c in sorted(man) if re.search(r"(…|\.\.\.)$", c)
             and c not in ban_dich]
    nhac += [f"nhật ký lỗi: {d}" for d in sorted(set(re.findall(r"\[ERR\].*", log)))[:5]]
    ket_qua = []
    for bmp in anh:
        if not bmp.exists():
            loi.append(f"thiếu ảnh {bmp.stem}")
            continue
        png = bmp.with_suffix(".png")
        hinh = Image.open(bmp).convert("L")
        hinh.save(png)
        bmp.unlink()
        ket_qua.append(png)
        chuan = ANH_CHUAN / png.name
        if chuan.exists():
            lech = so_anh(Image.open(chuan).convert("L"), hinh)
            if lech > 0.0005:
                nhac.append(f"khác ảnh chuẩn {lech:.2%}: {png.stem}")
        else:
            nhac.append(f"chưa có ảnh chuẩn: {png.stem}")
    return ten, loi, nhac, ket_qua


def so_anh(a, b):
    from PIL import ImageChops
    if a.size != b.size:
        return 1.0
    dem = ImageChops.difference(a, b).histogram()
    return sum(dem[32:]) / (a.width * a.height)


def bang_anh(anh, ra, cot=6):
    from PIL import Image, ImageDraw
    tep = []
    for trang in range(0, len(anh), cot * 2):
        nhom = anh[trang:trang + cot * 2]
        w, h = 342, 608
        bang = Image.new("L", (cot * (w + 12) + 12, ((len(nhom) + cot - 1) // cot) * (h + 34) + 12), 200)
        ve = ImageDraw.Draw(bang)
        for i, p in enumerate(nhom):
            x, y = 12 + (i % cot) * (w + 12), 12 + (i // cot) * (h + 34)
            ve.text((x, y), p.stem, fill=0, font_size=15)
            with Image.open(p) as hinh:
                hinh.thumbnail((w, h))
                bang.paste(hinh, (x, y + 20))
        tep.append(ra / f"bang_{trang // (cot * 2) + 1}.png")
        bang.save(tep[-1])
    return tep


def kiem_kg(ten, chot):
    """Kịch bản của Kính giấy; khi chốt bản thì bấm loạn thêm mười máy."""
    env = dict(os.environ, PYTHONUTF8="1")
    dat = subprocess.run([sys.executable, str(KG_THU / "kiem_man.py"), *(ten or [])], env=env).returncode == 0
    if dat and chot:
        dat = subprocess.run([sys.executable, str(KG_THU / "bam_loan.py"), "10", "150", str(datetime.date.today().toordinal())], env=env).returncode == 0
    return dat, GOC / "2_process" / "kg_kiem"


def kiem(ten=None, chot=False, exe=EXE):
    if not CU:
        return kiem_kg(ten, chot)
    ra = CHAY_THU / datetime.datetime.now().strftime("kiem_%m%d_%H%M%S")
    ra.mkdir(parents=True)
    tep = [t for t in sorted(KICH_BAN.glob("*.txt")) if not ten or t.stem in ten]
    if not tep:
        dung_lai("không có kịch bản nào khớp")
    tieng_anh, hong, moi_anh = chu_tieng_anh(), 0, []
    with concurrent.futures.ThreadPoolExecutor(6) as ex:
        viec = [ex.submit(chay_kich_ban, t, exe, ra, i, tieng_anh) for i, t in enumerate(tep)]
        for v in viec:
            t, loi, nhac, anh = v.result()
            hong += bool(loi)
            moi_anh += anh
            print(f"{'HỎNG' if loi else 'ĐẠT '}  {t} ({len(anh)} ảnh)")
            for d in loi:
                print("      LỖI  " + d)
            for d in nhac:
                print("      nhắc " + d)
    for b in bang_anh(moi_anh, ra):
        print(f"Bảng ảnh: {b}")
    if chot and not hong:
        ANH_CHUAN.mkdir(exist_ok=True)
        for a in moi_anh:
            shutil.copy(a, ANH_CHUAN)
        print(f"Đã nhận {len(moi_anh)} ảnh làm chuẩn")
    # Giữ 5 lần kiểm gần nhất.
    for cu in sorted(CHAY_THU.glob("kiem_*"))[:-5]:
        shutil.rmtree(cu, ignore_errors=True)
    print(f"KẾT QUẢ: {len(tep) - hong}/{len(tep)} kịch bản đạt")
    return hong == 0, ra


# ---------------------------------------------------------------- thử tự quay về trên chip ESP32-S31 ảo

def ba_tep_dung(dich):
    dich.mkdir(parents=True, exist_ok=True)
    for t in ("firmware.bin", "bootloader.bin", "partitions.bin"):
        shutil.copy(FW / ".pio/build" / MOI_FW / t, dich)
    shutil.copy(next((Path.home() / ".platformio/packages/framework-arduinoespressif32").rglob("boot_app0.bin")), dich)


def chay_chip_ao(ten, anh, mau, giay, ra):
    tep = ra / f"{ten}.bin"
    tep.write_bytes(anh)
    kq = subprocess.run(["node", str(PACK / "chip_ao.mjs"), str(CHIP_AO), str(tep), str(giay),
                         str(ra / f"{ten}.log"), mau], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    tep.unlink()
    if not kq.stdout.strip():
        dung_lai(f"chip ảo không chạy được ({ten})")
    log = (ra / f"{ten}.log").read_text(encoding="utf-8", errors="replace")
    return json.loads(kq.stdout.strip().splitlines()[-1]), log


def thu_quay_ve(so_ban="nhap"):
    ra = CHAY_THU / "chip_ao"
    shutil.rmtree(ra, ignore_errors=True)
    # Bản sập dựng trước để kết thúc thư mục dựng vẫn là bản lành.
    if not pio(MOI_FW, "sap", CROSSPOINT_THU_SAP="1"):
        return False
    ba_tep_dung(ra / "sap")
    if not pio(MOI_FW, so_ban):
        return False
    ba_tep_dung(ra / "lanh")
    dat = thu_chip_ao(ra)
    for t in ("sap", "lanh"):
        shutil.rmtree(ra / t)
    return dat


def thu_chip_ao(ra):
    import may
    lanh, sap = ((ra / t / "firmware.bin").read_bytes() for t in ("lanh", "sap"))
    nat = bytearray(lanh)
    nat[len(nat) // 2] ^= 0xFF

    def anh(ngan1, trang_thai, seq=2):
        f = bytearray(b"\xff" * may.CO_FLASH)
        for dia_chi, du_lieu in ((may.BOOTLOADER, (ra / "lanh/bootloader.bin").read_bytes()),
                                 (may.BANG, (ra / "lanh/partitions.bin").read_bytes()),
                                 (may.OTADATA, may.muc_ota(1, 2) + may.muc_ota(seq, trang_thai)),
                                 (may.NGAN[0], lanh), (may.NGAN[1], ngan1)):
            f[dia_chi:dia_chi + len(du_lieu)] = du_lieu
        return bytes(f)

    cu, moi = r"GUARD: running \S+ from app0", r"GUARD: running \S+ from app1"
    ca = {
        "moi_sap_ngay": (anh(sap, 0), rf"^(?![^]*crash 3 of 3)[^]*{moi}[^]*{cu}", "bản mới sập lúc khởi động -> bootloader loại, về bản cũ"),
        "dang_dung_sap": (anh(sap, 2), rf"{moi}[^]*crash 3 of 3[^]*returning to the previous[^]*{cu}",
                          "bản đã chạy ổn rồi mới sập 3 lần liền -> tự về bản cũ"),
        "tat_som": (anh(sap, 0, 4), rf"^(?:[^]*?{moi}){{6}}(?:(?!{moi})[^])*{cu}",
                    "bản mới chưa vào giao diện đã tắt nguồn -> được thử lại 5 lần, sau đó mới về bản cũ"),
        "tep_hong": (anh(bytes(nat), 0), rf"^(?![^]*{moi})[^]*{cu}", "firmware mới bị hỏng dữ liệu -> bootloader không nhận, về bản cũ"),
        "ban_lanh": (anh(lanh, 0), rf"{moi}[^]*GUARD: firmware confirmed", "bản mới lành -> chạy ổn định và được giữ lại"),
    }
    dat = True
    with concurrent.futures.ThreadPoolExecutor(5) as ex:
        viec = {t: ex.submit(chay_chip_ao, t, a, mau, 90, ra) for t, (a, mau, _) in ca.items()}
        for t, v in viec.items():
            kq, _ = v.result()
            dat &= kq["khop"]
            print(f"{'ĐẠT ' if kq['khop'] else 'HỎNG'}  {ca[t][2]}  (chip khởi động lại {kq['khoiDongLai']} lần"
                  f"{', ' + kq['loi'] if kq['loi'] else ''}, {kq['giayThat']:.0f} giây)", flush=True)
    return dat


# ---------------------------------------------------------------- bản tốt

def fw_may_ao(ban):
    """Thư mục firmware cho máy ảo: bản tốt N, hoặc bản đang làm."""
    d = BAN_TOT / str(ban) / "firmware" if ban else FW / ".pio" / "build" / MOI_FW
    if not (d / "firmware.bin").exists():
        dung_lai(f"Chưa có firmware ở {d}. Chạy: SIMU.cmd firmware")
    return d


def the_may_ao(moi=False):
    """Ảnh thẻ SD FAT32 cho máy ảo, chép từ 2_process/the_sd (có sẵn sách thử)."""
    anh = CHAY_THU / "may_ao" / ("the.img" if CU else "the_kg.img")
    nguon = THE_SD if CU else KG_THE
    if moi or not anh.exists():
        anh.parent.mkdir(parents=True, exist_ok=True)
        if CU:
            THE_SD.mkdir(parents=True, exist_ok=True)
        nap_sach(THE_SD)
        co = sum(f.stat().st_size for f in nguon.rglob("*") if f.is_file()) >> 20
        r = subprocess.run([r"C:\msys64\usr\bin\bash.exe", str(MAY_AO / "the_sd.sh"), nguon.as_posix(), anh.as_posix(), str(max(64, co * 5 // 4 + 32))],
                           env={**os.environ, "PATH": f"{UCRT};C:\\msys64\\usr\\bin;{os.environ['PATH']}"}, capture_output=True, text=True, encoding="utf-8", errors="replace")
        if r.returncode:
            dung_lai("Không tạo được ảnh thẻ SD: " + (r.stdout + r.stderr)[-400:])
    return anh


def ban_sao_may():
    ds = sorted((GOC / "1_input" / "sao_luu_may").glob("*/flash_16MB.bin"))
    return ds[-1] if ds else None


def xuong(phan):
    """Mở Xưởng firmware.exe; đang mở thì cửa sổ đó nhận lệnh. Chưa có tệp exe thì mở bản cũ chạy bằng Node trong trình duyệt."""
    exe = GOC / "Xuong firmware.exe"
    if exe.exists() and not os.environ.get("XUONG_CU"):
        them = ["--chay", *phan.split("=")[1:]] if phan.startswith("chay") else []
        subprocess.Popen([str(exe), *them], cwd=GOC, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        print("Đã mở Xưởng firmware"); return 0
    import shutil as sh, urllib.request, webbrowser
    noi = GOC / "2_process" / "xuong"; noi.mkdir(parents=True, exist_ok=True); tep = noi / "dia_chi.txt"

    def song():
        try:
            u = tep.read_text(encoding="utf-8").strip()
            return u if "Xưởng firmware 4 Plus" in urllib.request.urlopen(u, timeout=2).read(4000).decode("utf-8", "replace") else None
        except (OSError, ValueError):
            return None
    u = song()
    if not u:
        node = sh.which("node") or dung_lai("chưa có Node.js trên máy")
        the = the_may_ao()
        with open(noi / "may_chu.log", "w", encoding="utf-8") as log:
            subprocess.Popen([node, str(GOC / ".source" / "xuong" / "may_chu.mjs"), str(the), sys.executable], stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                             creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
        for _ in range(60):
            time.sleep(0.25); u = song()
            if u:
                break
        else:
            dung_lai(f"ứng dụng không khởi động được, xem {noi / 'may_chu.log'}")
    u += "#" + phan
    print(f"Xưởng firmware 4 Plus: {u}")
    if os.environ.get("XUONG_KHONG_MO"):
        return 0
    for e in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", r"C:\Program Files\Google\Chrome\Application\chrome.exe"):
        if Path(e).exists():
            subprocess.Popen([e, f"--app={u}", "--window-size=1240,960"]); return 0
    webbrowser.open(u); return 0


def kiem_may_ao(ten, ban):
    """Hai lượt song song: firmware của mình qua các tình huống hỏng hóc, và bản sao lưu dpReader làm đối chứng."""
    if subprocess.run(["node", str(MAY_AO / "thu_linh_kien.mjs")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT).returncode:
        dung_lai("bộ linh kiện ảo sai, xem: node .source/bo_mach_ao/thu_linh_kien.mjs")
    ra, the = CHAY_THU / "may_ao" / "ket_qua", the_may_ao(moi=True)
    den = the.with_name(the.stem + "_den.img")                             # cùng thẻ, cài đặt đèn nền ở mức sáng nhất
    shutil.copyfile(the, den)
    caidat = the.with_name("settings.json")
    dich = "/.crosspoint/settings.json" if CU else "/.may/caidat.json"
    caidat.write_text(json.dumps({"sang": 10, "am": 5} if not CU else {"frontlightBrightness": 100, "frontlightWarmth": 50, "frontlightOn": 1, "frontlightRestoreOnWake": 1}))
    r = subprocess.run([r"C:\msys64\usr\bin\bash.exe", "-c", 'export MTOOLS_SKIP_CHECK=1 MTOOLSRC=/dev/null; mmd -D s -i "$1" "::${3%/*}"; mcopy -o -i "$1" "$2" "::$3"', "_", den.as_posix(), caidat.as_posix(), dich],
                       env={**os.environ, "PATH": f"{UCRT};C:\\msys64\\usr\\bin;{os.environ['PATH']}"}, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        dung_lai("Không ghi được cài đặt đèn vào ảnh thẻ: " + (r.stdout + r.stderr)[-400:])
    viec = [(fw_may_ao(ban), [t for t in ten if t != "doi_chung"])] if not ten or set(ten) - {"doi_chung"} else []
    if ban_sao_may() and (not ten or "doi_chung" in ten):
        viec.append((ban_sao_may(), ["doi_chung"]))
    if not CU:
        viec = [v for v in viec if v[1] != ["doi_chung"]]          # đối chứng cần thẻ sách của giao diện cũ: SIMU.cmd --cu kiem-may-ao doi_chung
    ps = [subprocess.Popen(["node", str(MAY_AO / "kiem_may_ao.mjs"), str(f), str(the), str(ra), *t], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, encoding="utf-8",
                           env=os.environ if CU else {**os.environ, "CHAM": "590,1110"}) for f, t in viec]
    for p in ps:
        print(p.communicate()[0].rstrip())
    print(f"Ảnh và nhật ký: {ra}")
    return all(p.returncode == 0 for p in ps)


def cac_ban():
    return sorted((int(p.name) for p in BAN_TOT.glob("*") if p.name.isdigit() and (p / "thong_tin.json").exists()))


def luu(ghi_chu):
    n = max(cac_ban() + [int(t[4:]) for t in git(FW, "tag", "-l", "ban-*").split()], default=0) + 1
    if not pio(MOI_SIM, n):
        dung_lai("simulator không dựng được nên không lưu")
    # Hai nhánh không đụng nhau nên chạy cùng lúc: kịch bản trên simulator, và firmware thật trên chip ảo.
    def nhanh_chip():
        if not thu_quay_ve(n):
            return "firmware chưa qua được phép thử tự quay về nên không lưu"
        return "" if kiem_may_ao([], None) else "chưa đạt hết tình huống trên máy ảo nên không lưu"
    with concurrent.futures.ThreadPoolExecutor(2) as ex:
        a, b = ex.submit(kiem, chot=True), ex.submit(nhanh_chip)
        (dat, ra), loi = a.result(), b.result()
    if not dat:
        dung_lai("chưa đạt hết kịch bản nên không lưu")
    if loi:
        dung_lai(loi)
    dich = BAN_TOT / str(n)
    tam = BAN_TOT / f"_dang_luu_{n}"
    shutil.rmtree(tam, ignore_errors=True)
    (tam / "simulator").mkdir(parents=True)
    (tam / "ma_nguon").mkdir()
    shutil.copy(EXE, tam / "simulator")
    dll = subprocess.run([r"C:\msys64\usr\bin\ldd.exe", str(EXE)], capture_output=True, text=True,
                         env=dict(os.environ, PATH=f"{UCRT};C:\\msys64\\usr\\bin")).stdout
    can = set(re.findall(r"=> /ucrt64/bin/(\S+)", dll))
    if "SDL2.dll" in can and b"SDL3.dll" in (UCRT / "SDL2.dll").read_bytes():
        can |= {"SDL3.dll", "libiconv-2.dll"}      # SDL2 của MSYS2 chỉ là vỏ, lúc chạy mới gọi SDL3 nên ldd không thấy
    for t in sorted(can):
        shutil.copy(UCRT / t, tam / "simulator")
    ba_tep_dung(tam / "firmware")
    for b in ra.glob("bang_*.png"):
        shutil.copy(b, tam)
    goc = json.loads((PACK / "goc_ma_nguon.json").read_text(encoding="utf-8"))
    ma = {}
    for ten, kho in {"freeink-sdk": SDK, **KHO}.items():
        git(kho, "add", "-A")
        if git(kho, "status", "--porcelain"):
            git(kho, "commit", "-q", "-m", f"Ban {n}: {ghi_chu}",
                "-m", "Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>")
        git(kho, "tag", f"ban-{n}")
        ma[ten] = git(kho, "rev-parse", "HEAD")
        va = subprocess.run(["git", "-C", str(kho), "diff", "--binary", "--submodule=short", goc[ten], "HEAD"], capture_output=True)
        (tam / "ma_nguon" / f"{ten}.patch").write_bytes(va.stdout)
    for t in CAU_HINH:
        shutil.copy(PACK / t, tam / "ma_nguon")
    shutil.copy(tam / "ma_nguon" / "crosspoint-simulator.patch", PACK / "va_simulator.patch")
    (tam / "thong_tin.json").write_text(json.dumps(
        dict(ban=n, luc=datetime.datetime.now().isoformat(" ", "minutes"), ghi_chu=ghi_chu, ma_nguon=ma, goc=goc),
        ensure_ascii=False, indent=1), encoding="utf-8")
    tam.rename(dich)
    print(f"Đã lưu bản tốt {n}: {dich}")


def quay_lai(n):
    if n not in cac_ban():
        dung_lai(f"không có bản {n}; xem bằng: simu.py ds")
    luc = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    for ten, kho in KHO.items():
        git(kho, "rev-parse", "--verify", f"ban-{n}")
    for ten, kho in KHO.items():
        if git(kho, "status", "--porcelain"):
            git(kho, "add", "-A")
            cay = git(kho, "write-tree")
            git(kho, "branch", f"cuu-ho-{luc}", git(kho, "commit-tree", cay, "-p", "HEAD", "-m", f"Truoc khi ve ban {n}"))
            print(f"{ten}: mã đang dở cất ở nhánh cuu-ho-{luc}")
        git(kho, "read-tree", "-u", "--reset", f"ban-{n}")
        if ten == "crosspoint":
            moc = git(FW, "rev-parse", f"ban-{n}:freeink-sdk")
            if git(SDK, "rev-parse", "HEAD") != moc or git(SDK, "status", "--porcelain"):
                git(SDK, "add", "-A")
                git(SDK, "branch", f"cuu-ho-{luc}", git(SDK, "commit-tree", git(SDK, "write-tree"), "-p", "HEAD", "-m", f"Truoc khi ve ban {n}"))
                git(SDK, "checkout", "-q", "--force", "--detach", moc)
                print(f"freeink-sdk: đã về mốc của bản {n}, mã trước đó ở nhánh cuu-ho-{luc}")
        if git(kho, "status", "--porcelain"):
            git(kho, "commit", "-q", "-m", f"Quay lai ban {n}")
        print(f"{ten}: đã về bản {n}")
    nguon = BAN_TOT / str(n) / "ma_nguon"
    doi = [t for t in CAU_HINH if (PACK / t).read_bytes() != (nguon / t).read_bytes()]
    if doi:
        cat = GOC / "_Archive" / f"{luc[:4]}-{luc[4:6]}-{luc[6:8]}_truoc_quay_lai_ban_{n}_{luc[9:]}"
        cat.mkdir(parents=True)
        for t in doi:
            shutil.copy(PACK / t, cat)
            shutil.copy(nguon / t, PACK / t)
        print(f"Cấu hình dựng đã về bản {n}; bản trước đó cất ở {cat}")


def mo(ban, khong_dung, cua_so=False):
    if ban is None and (khong_dung or pio(MOI_SIM)) and EXE.exists():
        exe = EXE
    else:
        ban = ban or max(cac_ban(), default=None)
        if ban is None:
            dung_lai("chưa có bản tốt nào để mở thay")
        exe = BAN_TOT / str(ban) / "simulator" / "program.exe"
        if not exe.exists():
            dung_lai(f"không có {exe}")
        print(f"Mở bản tốt {ban}")
    if not CU and not cua_so and b"CROSSPOINT_SIM_BRIDGE" in exe.read_bytes():   # chạy trong vỏ máy của Xưởng firmware, có đủ bảy phím
        return xuong(f"chay={ban}" if ban else "chay")
    nap_sach(THE_SD)
    them = {} if "CROSSPOINT_SIM_WINDOW_SCALE" in os.environ else {"CROSSPOINT_SIM_WINDOW_SCALE": "0.75"}
    return subprocess.run([str(exe)], cwd=exe.parent, env=moi_truong(THE_SD, 8080, them)).returncode


def main():
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="lenh", required=True)
    a = s.add_parser("mo"); a.add_argument("--ban", type=int); a.add_argument("--khong-dung", action="store_true"); a.add_argument("--cua-so", action="store_true")
    s.add_parser("dung"); s.add_parser("firmware"); s.add_parser("ds"); s.add_parser("thu-quay-ve")
    a = s.add_parser("kiem"); a.add_argument("ten", nargs="*"); a.add_argument("--chot", action="store_true")
    a = s.add_parser("xuong"); a.add_argument("phan", nargs="?", default="fw", choices=["fw", "ao", "doi", "may", "chuan"])
    s.add_parser("may-ao")
    a = s.add_parser("kiem-may-ao"); a.add_argument("ten", nargs="*"); a.add_argument("--ban", type=int)
    a = s.add_parser("luu"); a.add_argument("ghi_chu")
    a = s.add_parser("quay-lai"); a.add_argument("ban", type=int)
    t = p.parse_args()
    if t.lenh == "mo":
        sys.exit(mo(t.ban, t.khong_dung, t.cua_so))
    if t.lenh == "dung":
        sys.exit(not pio(MOI_SIM))
    if t.lenh == "firmware":
        sys.exit(not pio(MOI_FW))
    if t.lenh == "kiem":
        sys.exit(not kiem(t.ten, t.chot)[0])
    if t.lenh in ("xuong", "may-ao"):
        sys.exit(xuong(getattr(t, "phan", "ao")))
    if t.lenh == "kiem-may-ao":
        sys.exit(not kiem_may_ao(t.ten, t.ban))
    if t.lenh == "thu-quay-ve":
        sys.exit(not thu_quay_ve())
    if t.lenh == "luu":
        luu(t.ghi_chu)
    if t.lenh == "ds":
        for n in cac_ban():
            tt = json.loads((BAN_TOT / str(n) / "thong_tin.json").read_text(encoding="utf-8"))
            print(f"{n:>3}  {tt['luc']}  {tt['ghi_chu']}")
        print(f"Tổng {len(cac_ban())} bản tốt")
    if t.lenh == "quay-lai":
        quay_lai(t.ban)


if __name__ == "__main__":
    main()
