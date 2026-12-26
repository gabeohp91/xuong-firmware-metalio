"""Đóng hai tệp vào 3_output: XuongFirmware-<số>-setup.exe (bộ cài) và XuongFirmware-<số>-portable.exe (chạy thẳng, không cài).
Cả hai có ứng dụng, bản EDT-OS mới nhất chạy được trên máy ảo, công cụ và thẻ mẫu, giấy phép.
Dùng: python dong_bo_cai.py      (dựng ứng dụng trước bằng dong_xuong.py; ở đây chỉ kiểm rằng exe không cũ hơn mã nguồn)"""
import json, re, shutil, struct, subprocess, sys, time, zlib
from pathlib import Path
GOC = Path(__file__).resolve().parents[2]; PACK = GOC / ".source/pack"; XF = GOC / ".source/xuong-fw"; GOI = GOC / "2_process/goi_bo_cai"; RA = GOC / "3_output"
GP = Path("C:/msys64/ucrt64/share/licenses"); ISCC = Path.home() / "AppData/Local/Programs/Inno Setup 6/ISCC.exe"; KIEM = Path.home() / ".claude/skills/toi-uu-du-an-rust/scripts/kiem_exe.py"
# Thẻ mẫu: chỉ thứ mở được và do dự án tự làm ra, hoặc có giấy phép cho phát hành lại.
THE = [".may/giong", "CaiThem/CongCu", "CaiThem/Phong/Bitter-Regular.ttf", "CaiThem/Phong/SourceSerif4-Regular.ttf", "Nghe/SachNoi/Bến sông đêm", "Truyen/Bến đò cũ", "Truyen/Bãi bồi.cbz", "Truyen/Chợ nổi.cbz", "Truyen/Làng gốm.cbz", "Truyen/Sương sớm.cbz",
       "TaiLieu/Người giữ thư viện.epub", "TaiLieu/Nhật ký sông.txt", "TaiLieu/Biên bản khảo sát.docx", "TaiLieu/Báo cáo hai cột.pdf", "TheNhanh/1 Danh thiếp.txt", "TheNhanh/2 Wi-Fi nhà.txt", "Anh/Bờ sông.jpg"]

def giay_phep():
    """Giấy phép của ứng dụng, của EDT-OS đi kèm và của mọi thư viện nằm trong tệp chạy."""
    r = subprocess.run(["cargo", "tree", "-p", "xuong-firmware", "--target", "x86_64-pc-windows-msvc", "-e", "normal", "--prefix", "none", "--format", "{p}|{l}|{r}"], cwd=XF, capture_output=True, text=True, encoding="utf-8", check=True).stdout
    tv = sorted({(re.sub(r" \(.*", "", a), b or "xem kho mã", c) for a, b, c in (x.split("|") for x in r.splitlines() if x.count("|") == 2) if not a.startswith("xuong-")})
    fw = GOC / ".source/crosspoint"; doc = lambda p: Path(p).read_text(encoding="utf-8", errors="replace").strip(); ke = "\n\n" + "=" * 72 + "\n"
    return (doc(PACK / "GIAY_PHEP_DAU.txt") + ke + "MIT, mã của tác giả\n\n" + doc(PACK / "LICENSE") + ke + "CrossPoint Reader (EDT-OS dựa trên dự án này)\n\n" + doc(fw / "LICENSE") + ke + "FreeInk SDK\n\n" + doc(fw / "freeink-sdk/LICENSE")
            + ke + "CrossPoint Simulator\n\n" + doc(GOC / ".source/crosspoint-simulator/LICENSE") + ke + "GPL 3.0 (tệp firmware đã dựng, vì có wolfSSL)\n\n" + doc(fw / "licenses/GPL-3.0.txt") + ke + "LGPL 3.0 (epdiy)\n\n" + doc(fw / "licenses/LGPL-3.0.txt") + ke + "LGPL 2.1 (Arduino-ESP32, WebSockets)\n\n" + doc(fw / "licenses/LGPL-2.1.txt")
            + ke + "Các phần khác trong firmware\n\n" + doc(fw / "licenses/borrowed-code.txt") + "\n\n" + doc(fw / "licenses/fonts.txt") + "\n\n" + doc(fw / "licenses/hyphenation.txt") + ke + "Giọng đọc và từ điển phát âm\n\n" + doc(RA / "the_kinh_giay/GIAY_PHEP.txt")
            + ke + "Chip ảo esp-emu (Espressif), Apache 2.0\n\n" + doc(GOC / "1_input/cong_cu/esp-emu-1.6.0/LICENSE") + ke + "SDL2 (sdl2-compat) và SDL3, đi cùng máy ảo\n\n" + doc(GP / "SDL3/LICENSE.txt") + ke + "GNU libiconv, đi cùng máy ảo: LGPL 2.1 trở lên (toàn văn ở trên). Mã nguồn: https://www.gnu.org/software/libiconv/\n\nThư viện chạy của GCC (libgcc, libstdc++): GPL 3.0 kèm ngoại lệ thư viện chạy\n\n" + doc(GP / "libgcc/COPYING.RUNTIME") + ke + "winpthreads, đi cùng máy ảo\n\n" + doc(GP / "libwinpthread/COPYING") + ke + "Thư viện trong ứng dụng\n\n" + "\n".join(f"{a}: {b}  {c}" for a, b, c in tv) + "\n")

def chay_thang(exe, kem, ra):
    """Ghép phần đi kèm vào cuối tệp chạy; cách đọc ở .source/xuong-fw/loi/src/goi.rs."""
    b = b"".join(struct.pack("<H", len(t)) + t + struct.pack("<I", f.stat().st_size) + f.read_bytes() for f in sorted(kem.rglob("*")) if f.is_file() for t in [f.relative_to(kem).as_posix().encode()])
    z = zlib.compress(b, 9); ra.write_bytes(exe.read_bytes() + z + struct.pack("<Q", len(z)) + b"XUONGKEM")

def main():
    ban = re.search(r'(?m)^version = "([\d.]+)"', (XF / "Cargo.toml").read_text(encoding="utf-8"))[1]; exe = XF / "target/dist/release/xuong-firmware.exe"
    if not exe.exists(): sys.exit("Chưa có exe: chạy dong_xuong.py trước")
    if subprocess.run([sys.executable, str(KIEM), str(exe), "--phien_ban", ban, "--nguon", str(XF)]).returncode: sys.exit("exe không qua cổng kiểm")
    if GOI.exists(): shutil.rmtree(GOI)
    (GOI / "kem_theo/the_mau").mkdir(parents=True); shutil.copy(exe, GOI / "Xuong firmware.exe"); shutil.copy(XF / "src-tauri/icons/icon.ico", GOI / "icon.ico")
    so = max(int(d.name) for d in (RA / "ban_tot").iterdir() if d.name.isdigit()); tu, den = RA / f"ban_tot/{so}", GOI / f"kem_theo/ban_tot/{so}"
    for d in ("firmware", "simulator"): shutil.copytree(tu / d, den / d)
    sim = den / "simulator"
    if b"SDL3.dll" in (sim / "SDL2.dll").read_bytes() and not all((sim / x).exists() for x in ("SDL3.dll", "libiconv-2.dll")): sys.exit("máy ảo thiếu SDL3.dll hoặc libiconv-2.dll: máy người dùng sẽ không bật được")
    t = json.loads((tu / "thong_tin.json").read_text(encoding="utf-8")); t["ghi_chu"] = "EDT-OS " + (PACK / "phien_ban.txt").read_text(encoding="utf-8").strip(); (den / "thong_tin.json").write_text(json.dumps(t, ensure_ascii=False, indent=1), encoding="utf-8")
    for x in THE:
        p, q = GOC / "2_process/kg_the" / x, GOI / "kem_theo/the_mau" / x; q.parent.mkdir(parents=True, exist_ok=True); shutil.copytree(p, q) if p.is_dir() else shutil.copy(p, q)
    (GOI / "GIAY_PHEP.txt").write_text(giay_phep(), encoding="utf-8-sig", newline="\r\n")
    for f in ("HUONG_DAN.txt", "DOC_TRUOC.txt"): (GOI / f).write_text((PACK / f).read_text(encoding="utf-8").replace("{BAN}", ban), encoding="utf-8-sig", newline="\r\n")
    cam = re.compile((GOC / ".github/rieng_tu.txt").read_text(encoding="utf-8").strip().encode(), re.I); do = [f.name for f in GOI.rglob("*") if f.is_file() and cam.search(f.read_bytes())]
    if do: sys.exit("còn đường dẫn máy dựng trong: " + ", ".join(do))
    ra = RA / f"XuongFirmware-{ban}-setup.exe"
    for cu in [*RA.glob("XuongFirmware-*-setup.exe"), *RA.glob("XuongFirmware-*-portable.exe")]:
        d = GOC / "_Archive/releases"; d.mkdir(parents=True, exist_ok=True); cu.rename(d / (cu.stem + time.strftime("_%m%d_%H%M%S") + ".exe"))
    r = subprocess.run([str(ISCC), "/Q", f"/DBan={ban}", f"/DGoi={GOI}", f"/DRa={RA}", str(PACK / "bo_cai.iss")], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode or not ra.exists(): sys.exit("Inno Setup báo lỗi:\n" + r.stdout[-1500:] + r.stderr[-1500:])
    for f in ("HUONG_DAN.txt", "DOC_TRUOC.txt", "GIAY_PHEP.txt"): shutil.copy(GOI / f, GOI / "kem_theo" / f)
    thang = RA / f"XuongFirmware-{ban}-portable.exe"; chay_thang(GOI / "Xuong firmware.exe", GOI / "kem_theo", thang); print(f"Chạy thẳng: {thang} ({thang.stat().st_size / 1e6:.1f} MB)")
    shutil.rmtree(GOI); print(f"Bộ cài: {ra} ({ra.stat().st_size / 1e6:.1f} MB), kèm Bản tốt {so}")
if __name__ == "__main__": main()
