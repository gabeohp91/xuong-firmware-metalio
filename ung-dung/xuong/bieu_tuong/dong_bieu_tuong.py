"""Vẽ biểu tượng Xưởng firmware 4 Plus: hai SVG, các cỡ PNG và icon.ico. Chạy: python dong_bieu_tuong.py
Máy đọc sách vẽ như một con chip, chữ F là đường mạch, chấm cam ở đúng chỗ phím Home của máy thật.
Khối phím bấm và chấm cam cùng họ với biểu tượng Bàn tạo dáng (chữ D)."""
import shutil, struct, subprocess, tempfile
from pathlib import Path

DAY = Path(__file__).resolve().parent
EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
MAT, SANG, TOI, CAM = "#0F6C9C", "#4CC4F5", "#083B58", "#F29A3B"
CO = [256, 128, 64, 48, 40, 32, 24, 20, 16]


def phim(ruot):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="256" height="256"><defs><clipPath id="k"><rect x="6" y="2" width="56" height="56" rx="4.5"/></clipPath></defs>'
            f'<rect x="2" y="6" width="56" height="56" rx="4.5" fill="#0A0F19" fill-opacity=".18"/><g clip-path="url(#k)"><rect x="6" y="2" width="56" height="56" fill="{SANG}"/>'
            f'<polygon points="6,2 12,5.5 12,52 58.5,52 62,58 6,58" fill="{TOI}"/><rect x="10" y="3.5" width="50.5" height="50.5" rx="2" fill="{MAT}"/></g>{ruot}</svg>')


def lon():
    chan = "".join(f"M17 {y}h5M48.5 {y}h5" for y in (16, 23, 30, 37))
    pad = "".join(f'<circle cx="{x}" cy="{y}" r="2.1" fill="{CAM}" stroke="{MAT}" stroke-width=".6"/>' for x, y in ((31, 36.6), (40, 16.2), (38, 25.8)))
    return phim(f'<path d="{chan}" stroke="#fff" stroke-opacity=".78" stroke-width="2"/><rect x="22" y="8" width="26.5" height="41.5" rx="3.2" fill="#fff"/><rect x="24.6" y="10.6" width="21.3" height="31.2" rx=".8" fill="{MAT}"/>'
                f'<circle cx="27" cy="45.6" r="2.3" fill="{CAM}"/><rect x="34" y="44.5" width="5" height="2.2" rx="1.1" fill="#A9BAC8"/><rect x="40.6" y="44.5" width="5" height="2.2" rx="1.1" fill="#A9BAC8"/>'
                f'<path d="M31 36.6V18.6L33.4 16.2H40M31 25.8H38" fill="none" stroke="#fff" stroke-width="3" stroke-linecap="square"/>{pad}')


def nho():
    """Từ 32 px trở xuống: bỏ chân chip và viền máy, chữ F to, còn chấm cam."""
    return phim(f'<path d="M25 45V12.5H46M25 28H41" fill="none" stroke="#fff" stroke-width="7.5" stroke-linecap="butt" stroke-linejoin="miter"/><circle cx="42" cy="43" r="5.2" fill="{CAM}"/>')


def chup(svg, co, tam):
    t, a = tam / f"{co}.html", tam / f"{co}.png"          # Edge không mở cửa sổ nhỏ hơn cỡ tối thiểu, nên chụp rộng rồi cắt
    t.write_text(f'<body style="margin:0;background:transparent">{svg.replace(chr(34) + "256" + chr(34), chr(34) + str(co) + chr(34)).replace("<svg ", "<svg style=display:block ", 1)}', encoding="utf-8")
    subprocess.run([EDGE, "--headless=new", "--disable-gpu", f"--user-data-dir={tam / 'edge'}", "--default-background-color=00000000", "--force-device-scale-factor=1", f"--window-size={max(co, 600)},{max(co, 600)}", f"--screenshot={a}", t.as_uri()], stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL, check=True)
    from PIL import Image
    Image.open(a).convert("RGBA").crop((0, 0, co, co)).save(a); return a.read_bytes()


if __name__ == "__main__":
    (DAY / "bieu_tuong.svg").write_text(lon(), encoding="utf-8"); (DAY / "bieu_tuong_nho.svg").write_text(nho(), encoding="utf-8")
    tam = Path(tempfile.mkdtemp()); anh = {co: chup(lon() if co > 32 else nho(), co, tam) for co in CO + [1024]}; shutil.rmtree(tam, ignore_errors=True)
    (DAY / "bieu_tuong_1024.png").write_bytes(anh[1024]); (DAY / "bieu_tuong_256.png").write_bytes(anh[256])
    bang, than = b"", b""
    for co in CO:
        bang += struct.pack("<BBBBHHII", co % 256, co % 256, 0, 0, 1, 32, len(anh[co]), 6 + 16 * len(CO) + len(than)); than += anh[co]
    (DAY / "icon.ico").write_bytes(struct.pack("<HHH", 0, 1, len(CO)) + bang + than); print("xong", (DAY / "icon.ico").stat().st_size)
