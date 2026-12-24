"""Sao lưu, nạp và khôi phục firmware trên máy Metalio E-Ink 4 Plus qua cáp USB.

  may.py xem                     đọc chip và hai ngăn firmware (không ghi gì)
  may.py sao-luu                 chép toàn bộ 16 MiB flash của máy ra tệp; đọc hai lượt, phải giống hệt nhau
  may.py cai-dau N               lần đầu: thay firmware của hãng bằng bản tốt N (bắt buộc đã sao lưu chính máy này)
  may.py nap N                   các lần sau: ghi bản tốt N vào ngăn đang trống, bản đang chạy giữ nguyên
  may.py ve-truoc                chọn lại ngăn kia cho lần khởi động tới, dùng khi máy không vào được giao diện
  may.py khoi-phuc <tệp .bin>    ghi trả nguyên bản sao lưu 16 MiB
  may.py nap-anh <tệp .bin>      ghi một ảnh 16 MiB đã qua kiểm định của xưởng (bắt buộc đã sao lưu chính máy này)
  may.py do                      in JSON: máy nào, đang chạy firmware gì, đã có bản sao lưu chưa
  may.py cong                    in JSON: cổng USB của máy, không đụng vào máy

  --cong COM5        chỉ định cổng; bỏ trống thì esptool tự tìm
  --gia flash.bin    thao tác trên tệp flash giả thay cho máy thật (để thử)
  --dong-y           không hỏi lại trước khi ghi
  --bam SHA256       với nap-anh: từ chối nếu tệp khác bản đã kiểm
"""
import argparse
import binascii
import datetime
import hashlib
import json
import re
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

GOC = Path(__file__).resolve().parents[2]
BAN_TOT = GOC / "3_output" / "ban_tot"
SAO_LUU = GOC / "1_input" / "sao_luu_may"
ESPTOOL = Path.home() / ".platformio/penv/Scripts/esptool.exe"

CO_FLASH = 16 * 1024 * 1024
BOOTLOADER, BANG, OTADATA, NGAN, CO_NGAN = 0x2000, 0x8000, 0xE000, (0x10000, 0x7C0000), 0x7B0000
KHOI = 0x1000
KHOI_DOC = 0x100000
KHOI_GHI = 0x40000  # khối 1 MiB hay đứt cổng lúc esptool đối chiếu mã băm (gặp trên máy thật 24/12/2026)
TRANG_THAI = {0: "mới, chờ khởi động thử", 1: "đang chạy thử", 2: "tốt", 3: "hỏng", 4: "bị loại vì chạy thử hỏng",
              0xFFFFFFFF: "chưa đánh dấu"}


def dung_lai(loi):
    print("DỪNG: " + loi)
    sys.exit(1)


def van_tay(mac):
    """Chỉ giữ dấu vân tay để nhận ra đúng máy, không ghi MAC ra tệp."""
    return hashlib.sha256(mac.lower().encode()).hexdigest()[:10]


class MayGia:
    def __init__(self, tep):
        self.tep, self.ma = Path(tep), "gia"
        if self.tep.stat().st_size != CO_FLASH:
            dung_lai("tệp flash giả phải đúng 16 MiB")

    def doc(self, dia_chi, dai, khoi_dong=True):
        with open(self.tep, "rb") as f:
            f.seek(dia_chi)
            return f.read(dai)

    def ghi(self, cac_phan, khoi_dong=True):
        with open(self.tep, "r+b") as f:
            for dia_chi, du_lieu in cac_phan:
                f.seek(dia_chi)
                f.write(du_lieu)


class MayThat:
    def __init__(self, cong):
        self.cong = ["--port", cong] if cong else []
        self.dut = 0
        ra = self.chay("flash-id")
        if "ESP32-S31" not in ra:
            dung_lai("chip đang cắm không phải ESP32-S31, đây không phải Metalio E-Ink 4 Plus\n" + ra)
        if not re.search(r"flash size:\s*16MB", ra, re.I):
            dung_lai("flash không phải 16 MB\n" + ra)
        mac = re.search(r"MAC:\s*([0-9a-f:]{17,})", ra, re.I)
        if not mac:
            dung_lai("không đọc được MAC\n" + ra)
        self.ma = van_tay(mac[1])

    def chay(self, *lenh, hien=False, thu=1):
        lenh = [str(ESPTOOL), *self.cong, *map(str, lenh)]
        kq = subprocess.run(lenh, text=True, encoding="utf-8", errors="replace",
                            **({} if hien else dict(stdout=subprocess.PIPE, stderr=subprocess.STDOUT)))
        if kq.returncode and thu > 1:
            self.dut += 1
            time.sleep(2)
            return self.chay(*lenh[1 + len(self.cong):], hien=hien, thu=thu - 1)
        if kq.returncode:
            dung_lai("esptool lỗi" + ("" if hien else ":\n" + kq.stdout[-1500:]))
        return kq.stdout or ""

    def doc(self, dia_chi, dai, khoi_dong=True):
        """Đọc từng khối 1 MiB: đọc dài một mạch hay đứt cổng USB; khối đứt thì đọc lại, tối đa 4 lần."""
        ra = b""
        with tempfile.TemporaryDirectory() as t:
            tep = Path(t) / "doc.bin"
            while len(ra) < dai:
                n = min(KHOI_DOC, dai - len(ra))
                cuoi = len(ra) + n == dai
                self.chay("--after", "hard-reset" if khoi_dong and cuoi else "no-reset", "read-flash", hex(dia_chi + len(ra)), hex(n),
                          tep, thu=8)
                phan = tep.read_bytes()
                if len(phan) != n:
                    dung_lai(f"khối ở {hex(dia_chi + len(ra))} đọc thiếu")
                ra += phan
                tep.unlink()
                if dai > KHOI_DOC:
                    print(f"  {len(ra) >> 20}/{dai >> 20} MiB", flush=True)
        return ra

    def ghi(self, cac_phan, khoi_dong=True):
        """Ghi từng khối 256 KiB, khối đứt thì ghi lại, tối đa 8 lần. esptool đối chiếu mã băm sau mỗi khối.
        Máy ở nguyên chế độ nạp giữa các khối, nên không bao giờ khởi động vào một ảnh ghi dở."""
        khoi = [(dc + o, dl[o:o + KHOI_GHI]) for dc, dl in cac_phan for o in range(0, len(dl), KHOI_GHI)]
        with tempfile.TemporaryDirectory() as t:
            tep = Path(t) / "ghi.bin"
            for i, (dia_chi, du_lieu) in enumerate(khoi):
                tep.write_bytes(du_lieu)
                # Giữ nguyên thông số flash trong tệp.
                self.chay("--after", "hard-reset" if khoi_dong and i == len(khoi) - 1 else "no-reset", "write-flash", "--flash-mode", "keep",
                          "--flash-freq", "keep", "--flash-size", "keep", hex(dia_chi), tep, thu=8)
                print(f"  đã ghi {i + 1}/{len(khoi)} khối", flush=True)


# ---------------------------------------------------------------- hai ngăn firmware

def crc_seq(seq):
    return binascii.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF


def muc_ota(seq, trang_thai):
    return struct.pack("<I20sII", seq, b"\xff" * 20, trang_thai, crc_seq(seq)).ljust(KHOI, b"\xff")


def doc_ota(du_lieu):
    """[(seq, trạng thái) hoặc None] của hai mục otadata."""
    muc = []
    for i in (0, 1):
        seq, _, tt, crc = struct.unpack_from("<I20sII", du_lieu, i * KHOI)
        muc.append((seq, tt) if seq != 0xFFFFFFFF and crc == crc_seq(seq) else None)
    return muc


def ngan_dang_chon(muc):
    """(chỉ số mục otadata, ngăn sẽ khởi động); giống cách bootloader chọn."""
    tot = [(m[0], i) for i, m in enumerate(muc) if m and m[1] not in (3, 4)]
    if not tot:
        return None, 0
    seq, i = max(tot)
    return i, (seq - 1) % 2


def ghi_chon(muc, ngan):
    """Phần cần ghi để lần tới khởi động thử `ngan`; mục đang dùng không bị đụng tới."""
    dang, _ = ngan_dang_chon(muc)
    seq = (muc[dang][0] if dang is not None else 0) + 1
    while (seq - 1) % 2 != ngan:
        seq += 1
    return (OTADATA + (1 if dang == 0 else 0) * KHOI, muc_ota(seq, 0))


def phien_ban(dau):
    """Số bản trong 512 byte đầu của ảnh firmware; None nếu ngăn trống."""
    if dau[0] != 0xE9 or dau[32:36] != struct.pack("<I", 0xABCD5432):
        return None
    return dau[48:80].split(b"\0")[0].decode("ascii", "replace")


def tep_ban(n):
    thu_muc = BAN_TOT / str(n) / "firmware"
    if not (thu_muc / "firmware.bin").exists():
        dung_lai(f"không có firmware trong {thu_muc}")
    anh = {t: (thu_muc / f"{t}.bin").read_bytes() for t in ("bootloader", "partitions", "boot_app0", "firmware")}
    if phien_ban(anh["firmware"][:512]) is None or len(anh["firmware"]) > CO_NGAN:
        dung_lai("firmware.bin không hợp lệ hoặc quá lớn")
    return anh


def hoi(cau, dong_y):
    if not dong_y and input(cau + " Gõ 'co' để làm: ").strip().lower() not in ("co", "có"):
        dung_lai("chưa ghi gì")


def cung_bang(may, anh):
    bang = anh["partitions"]
    return may.doc(BANG, len(bang)) == bang


# ---------------------------------------------------------------- lệnh

def ghi_chac(may, cac_phan):
    """Ghi xong đọc lại, so từng byte. Đúng hết mới cho máy khởi động; sai thì máy ở nguyên chế độ nạp."""
    may.ghi(cac_phan, khoi_dong=False)
    print("Đọc lại để đối chiếu ...", flush=True)
    for i, (dia_chi, du_lieu) in enumerate(cac_phan):
        if may.doc(dia_chi, len(du_lieu), khoi_dong=i == len(cac_phan) - 1) != du_lieu:
            dung_lai(f"đọc lại vùng {hex(dia_chi)} không khớp; đừng khởi động máy, chạy khoi-phuc")
    print("Đọc lại đúng từng byte.", flush=True)


def xem(may):
    muc = doc_ota(may.doc(OTADATA, 2 * KHOI))
    dang, ngan = ngan_dang_chon(muc)
    for i, dia_chi in enumerate(NGAN):
        ban = phien_ban(may.doc(dia_chi, 512))
        tt = [TRANG_THAI.get(m[1], hex(m[1])) for m in muc if m and (m[0] - 1) % 2 == i]
        print(f"Ngăn {i}: {ban or 'trống hoặc không phải firmware'}  {', '.join(tt)}{'  <- đang chọn' if i == ngan else ''}")


def sao_luu(may):
    ten = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    dich = SAO_LUU / f"{ten}_{may.ma}"
    print("Đọc lượt 1 ...", flush=True)
    a = may.doc(0, CO_FLASH)
    print("Đọc lượt 2 để đối chiếu ...", flush=True)
    b = may.doc(0, CO_FLASH)
    if len(a) != CO_FLASH or a != b:
        dung_lai("hai lượt đọc không giống nhau; đổi cáp hoặc cổng USB rồi làm lại")
    if a.count(0xFF) == CO_FLASH:
        dung_lai("flash đọc ra toàn trống, bản sao lưu này vô dụng")
    dich.mkdir(parents=True)
    (dich / "flash_16MB.bin").write_bytes(a)
    (dich / "thong_tin.json").write_text(json.dumps(
        dict(may=may.ma, luc=ten, sha256=hashlib.sha256(a).hexdigest()), indent=1), encoding="utf-8")
    print(f"Đã sao lưu: {dich / 'flash_16MB.bin'}\nTệp có thể chứa mật khẩu Wi-Fi: đừng gửi cho người khác.")


def ban_sao_cua(may):
    for tt in sorted(SAO_LUU.glob("*/thong_tin.json"), reverse=True):
        d = json.loads(tt.read_text(encoding="utf-8"))
        tep = tt.parent / "flash_16MB.bin"
        if d["may"] == may.ma and tep.exists() and hashlib.sha256(tep.read_bytes()).hexdigest() == d["sha256"]:
            return tep
    return None


def cai_dau(may, n, dong_y, lam_lai=False):
    anh, sao = tep_ban(n), ban_sao_cua(may)
    if not sao:
        dung_lai("chưa có bản sao lưu nguyên vẹn của chính máy này; chạy: may.py sao-luu")
    if cung_bang(may, anh) and not lam_lai:
        dung_lai(f"máy đã theo bố cục này rồi; dùng: may.py nap {n}. Lần cài đầu bị đứt giữa chừng thì: may.py cai-dau {n} --lam-lai")
    hoi(f"Thay firmware hãng bằng bản {n} ({phien_ban(anh['firmware'][:512])}). Bản sao lưu: {sao}.", dong_y)
    ghi_chac(may, [(BOOTLOADER, anh["bootloader"]), (BANG, anh["partitions"]), (0x9000, b"\xff" * 0x5000),
             (OTADATA, anh["boot_app0"]), (NGAN[0], anh["firmware"]), (NGAN[1], b"\xff" * KHOI)])
    print(f"Xong. Muốn trả máy về như cũ: may.py khoi-phuc \"{sao}\"")


def nap(may, n, dong_y):
    anh = tep_ban(n)
    if not cung_bang(may, anh):
        dung_lai("máy chưa theo bố cục hai ngăn này; lần đầu phải dùng: may.py cai-dau " + str(n))
    muc = doc_ota(may.doc(OTADATA, 2 * KHOI))
    _, ngan = ngan_dang_chon(muc)
    kia = 1 - ngan
    cu = phien_ban(may.doc(NGAN[ngan], 512))
    if not cu:
        dung_lai("ngăn đang chọn không có firmware hợp lệ; dùng: may.py khoi-phuc")
    hoi(f"Ghi {phien_ban(anh['firmware'][:512])} vào ngăn {kia}; bản đang chạy {cu} ở ngăn {ngan} giữ nguyên.", dong_y)
    # Firmware ghi xong mới đổi lựa chọn: đứt cáp giữa chừng thì máy vẫn vào bản cũ.
    ghi_chac(may, [(NGAN[kia], anh["firmware"])])
    may.ghi([ghi_chon(muc, kia)])
    print("Xong. Máy sẽ khởi động thử bản mới; nếu nó sập hoặc treo trước khi ổn định thì lần bật sau tự về bản cũ.")


def ve_truoc(may, dong_y):
    muc = doc_ota(may.doc(OTADATA, 2 * KHOI))
    _, ngan = ngan_dang_chon(muc)
    kia = 1 - ngan
    ban = phien_ban(may.doc(NGAN[kia], 512))
    if not ban:
        dung_lai(f"ngăn {kia} không có firmware; dùng: may.py khoi-phuc")
    hoi(f"Chọn ngăn {kia} ({ban}) cho lần khởi động tới.", dong_y)
    may.ghi([ghi_chon(muc, kia)])
    print("Xong.")


def do(may):
    """Đọc bảng phân vùng thật trên máy, nên nhận ra firmware của mọi nhà."""
    d = may.doc(BANG, 0x8000)
    ngan, ota = [], None
    for i in range(0, 0xC00, 32):
        if d[i:i + 2] != b"\xaa\x50":
            break
        loai, phu, dc, co = struct.unpack_from("<BBII", d, i + 2)
        ten = d[i + 12:i + 28].split(b"\0")[0].decode("ascii", "replace")
        if loai == 0:
            ngan.append(dict(ten=ten, phu=phu, dc=dc))
        elif loai == 1 and phu == 0 and BANG <= dc <= 0xE000:
            ota = d[dc - BANG:dc - BANG + 2 * KHOI]
    ota_ngan = [n for n in ngan if 0x10 <= n["phu"] < 0x20]
    muc = doc_ota(ota) if ota else [None, None]
    tot = [m[0] for m in muc if m and m[1] not in (3, 4)]
    for n in ngan:
        dau = may.doc(n["dc"], 512)
        n["phien_ban"] = phien_ban(dau)
        n["du_an"] = dau[80:112].split(b"\0")[0].decode("ascii", "replace") if n["phien_ban"] is not None else None
    chon = ota_ngan[(max(tot) - 1) % len(ota_ngan)] if tot and ota_ngan else next((n for n in ngan if n["phu"] == 0), ota_ngan[0] if ota_ngan else None)
    for n in ngan:
        n["dang_chon"] = n is chon
    sao = ban_sao_cua(may)
    print(json.dumps(dict(may=may.ma, ngan=ngan, sao_luu=str(sao) if sao else None), ensure_ascii=False))


def cong():
    """Máy nào đang cắm, chỉ hỏi Windows nên không làm máy đứng màn. Số sê-ri USB của chip chính là MAC."""
    import serial.tools.list_ports
    ds = [dict(ten=p.device, ma=van_tay(p.serial_number) if re.fullmatch(r"(?:[0-9a-f]{2}:){5}[0-9a-f]{2}", p.serial_number or "", re.I) else None)
          for p in serial.tools.list_ports.comports() if p.vid == 0x303A]
    print(json.dumps(dict(cong=ds, loi=None if ds else loi_usb(liet_ke_usb()))))


def liet_ke_usb():
    try:
        return subprocess.run(["pnputil", "/enum-devices", "/connected", "/class", "USB"], capture_output=True, timeout=10).stdout.decode("ascii", "replace")
    except (OSError, subprocess.TimeoutExpired):
        return ""


def loi_usb(ds):
    """Không có cổng nối tiếp thì tìm xem có dấu hiệu máy vẫn đang cắm không."""
    if re.search(r"VID_303A&PID_4002", ds, re.I):
        return "o_dia"
    return "khong_tra_loi" if re.search(r"VID_0000&PID_000", ds, re.I) else None


def nap_anh(may, tep, bam, dong_y):
    d = Path(tep).read_bytes()
    if len(d) != CO_FLASH:
        dung_lai("ảnh nạp phải đúng 16 MiB; hãy nạp qua Xưởng firmware")
    if bam and hashlib.sha256(d).hexdigest() != bam:
        dung_lai("tệp khác với bản đã kiểm định")
    if d[BOOTLOADER] != 0xE9 or struct.unpack_from("<H", d, BOOTLOADER + 12)[0] != 32 or d[BANG:BANG + 2] != b"\xaa\x50":
        dung_lai("ảnh này không khởi động được trên ESP32-S31")
    sao = ban_sao_cua(may)
    if not sao:
        dung_lai("chưa có bản sao lưu nguyên vẹn của chính máy này; hãy sao lưu trước")
    hoi(f"Ghi đè toàn bộ 16 MiB bằng {tep}. Bản sao lưu: {sao}.", dong_y)
    may.ghi([(0, d)])
    print("Xong. Máy đang khởi động bản mới.")


def khoi_phuc(may, tep, dong_y):
    tep = Path(tep)
    du_lieu = tep.read_bytes()
    tt = tep.parent / "thong_tin.json"
    if len(du_lieu) != CO_FLASH:
        dung_lai("bản sao lưu phải đúng 16 MiB")
    if not tt.exists():
        dung_lai("không thấy thong_tin.json cạnh tệp nên không kiểm được bản sao lưu")
    d = json.loads(tt.read_text(encoding="utf-8"))
    if hashlib.sha256(du_lieu).hexdigest() != d["sha256"]:
        dung_lai("tệp sao lưu đã bị hỏng (sai mã băm)")
    if d["may"] != may.ma:
        dung_lai("bản sao lưu này là của máy khác")
    hoi(f"Ghi đè toàn bộ 16 MiB bằng {tep}.", dong_y)
    ghi_chac(may, [(0, du_lieu)])
    print("Xong. Máy đã về đúng trạng thái lúc sao lưu.")


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("lenh", choices=["xem", "sao-luu", "cai-dau", "nap", "ve-truoc", "khoi-phuc", "nap-anh", "do", "cong"])
    p.add_argument("tham_so", nargs="?")
    p.add_argument("--cong")
    p.add_argument("--gia")
    p.add_argument("--dong-y", action="store_true")
    p.add_argument("--lam-lai", action="store_true")
    p.add_argument("--bam")
    a = p.parse_args()
    if a.lenh in ("cai-dau", "nap", "khoi-phuc", "nap-anh") and not a.tham_so:
        p.error(f"{a.lenh} cần thêm số bản hoặc tệp")
    if a.lenh == "cong":
        return cong()
    may = MayGia(a.gia) if a.gia else MayThat(a.cong)
    if a.lenh == "xem":
        xem(may)
    elif a.lenh == "do":
        do(may)
    elif a.lenh == "nap-anh":
        nap_anh(may, a.tham_so, a.bam, a.dong_y)
    elif a.lenh == "sao-luu":
        sao_luu(may)
    elif a.lenh == "cai-dau":
        cai_dau(may, a.tham_so, a.dong_y, a.lam_lai)
    elif a.lenh == "nap":
        nap(may, a.tham_so, a.dong_y)
    elif a.lenh == "ve-truoc":
        ve_truoc(may, a.dong_y)
    else:
        khoi_phuc(may, a.tham_so, a.dong_y)


if __name__ == "__main__":
    main()
