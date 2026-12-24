"""Ghép ảnh để xem: ghep.py ra.png tên1 tên2 ... [--cao N]. Tên nằm trong 2_process/kg_kiem hoặc là đường dẫn."""
import sys; from pathlib import Path; from PIL import Image
G = Path(__file__).resolve().parents[2]; a = [x for x in sys.argv[2:] if not x.startswith("--")]; cao = 1000
if "--cao" in sys.argv: cao = int(sys.argv[sys.argv.index("--cao") + 1]); a.remove(str(cao))
ds = []
for t in a:
    p = Path(t) if Path(t).exists() else G / f"2_process/kg_kiem/{t}.png"
    im = Image.open(p).convert("L"); ds.append(im.resize((im.width * cao // im.height, cao), Image.LANCZOS))
o = Image.new("L", (sum(i.width + 10 for i in ds), cao), 120); x = 0
for i in ds: o.paste(i, (x, 0)); x += i.width + 10
o.save(sys.argv[1])
