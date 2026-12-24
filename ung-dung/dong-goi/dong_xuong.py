"""Dựng bản giao của Xưởng firmware rồi đặt vào thư mục gốc dự án.
  python .source/pack/dong_xuong.py            dựng, kiểm, thay tệp ở gốc
  python .source/pack/dong_xuong.py --chi-dung dựng và kiểm, không thay
Số phiên bản: [workspace.package] version trong .source/xuong-fw/Cargo.toml."""
import datetime, hashlib, os, re, shutil, subprocess, sys
from pathlib import Path

GOC = Path(__file__).resolve().parents[2]
MA = GOC / ".source/xuong-fw"
SKILL = Path.home() / ".claude/skills/toi-uu-du-an-rust/scripts"
DICH = GOC / "Xuong firmware.exe"


def main():
    ban = re.search(r'\[workspace\.package\]\s*version = "([^"]+)"', (MA / "Cargo.toml").read_text("utf-8")).group(1)
    if f"## {ban} " not in (MA / "CHANGELOG.md").read_text("utf-8"):
        sys.exit(f"CHANGELOG.md chưa có mục cho {ban}")
    kho = Path(os.environ.get("CARGO_HOME", Path.home() / ".cargo"))
    doi = [(Path.home(), "~"), (GOC, "."), (kho / "registry/src", "crates"), (kho / "git/checkouts", "git")]
    mt = dict(os.environ, STATIC_VCRUNTIME="true", CARGO_ENCODED_RUSTFLAGS="\x1f".join(f"--remap-path-prefix={a}={b}" for a, b in doi))
    lenh = ["cargo", "build", "--release", "-p", "xuong-firmware", "--target-dir", "target/dist"]
    cho = SKILL / "cho_ram.py"
    if cho.exists() and "--thang" not in sys.argv:
        lenh = [sys.executable, str(cho), "--", *lenh]
    subprocess.run(lenh, cwd=MA, env=mt, check=True)
    exe = MA / "target/dist/release/xuong-firmware.exe"
    if (SKILL / "kiem_exe.py").exists():
        subprocess.run([sys.executable, str(SKILL / "kiem_exe.py"), str(exe), "--phien_ban", ban, "--nguon", str(MA)], check=True)
    if "--chi-dung" in sys.argv:
        print("Đã dựng:", exe); return
    if DICH.exists():
        cu = GOC / "_Archive/releases"; cu.mkdir(parents=True, exist_ok=True)
        dich_cu = cu / f"Xuong_firmware_{datetime.datetime.now():%Y%m%d_%H%M%S}.exe"
        try: DICH.rename(dich_cu)
        except PermissionError: sys.exit("Xưởng firmware đang mở, đóng lại rồi chạy lại lệnh này")
        if hashlib.sha256(dich_cu.read_bytes()).digest() == hashlib.sha256(exe.read_bytes()).digest(): dich_cu.unlink()
    shutil.copy2(exe, DICH)
    print(f"Xưởng firmware {ban}: {DICH} ({DICH.stat().st_size / 1e6:.1f} MB)")


main()
