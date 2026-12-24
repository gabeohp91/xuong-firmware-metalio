"""Cắt gọn phông cho firmware Kính giấy: Latin và tiếng Việt, một độ đậm mỗi tệp. Ghi mảng C vào src/kinhgiay."""
import io, sys
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools import subset

GOC = Path(__file__).resolve().parents[2]
PHONG = GOC / ".research/research_giao_dien/phong_chu"
RA = GOC / ".source/crosspoint/src/kinhgiay/phong_nhung.cpp"
DAY = set(range(0x20, 0x7f)) | set(range(0xa0, 0x180)) | {0x192, 0x1a0, 0x1a1, 0x1af, 0x1b0} | set(range(0x1ea0, 0x1efa)) \
    | {0x2c6, 0x2dc, 0x300, 0x301, 0x303, 0x309, 0x323, 0x2010, 0x2011, 0x2012, 0x2013, 0x2014, 0x2018, 0x2019, 0x201a, 0x201c, 0x201d, 0x201e,
       0x2020, 0x2022, 0x2026, 0x2030, 0x2032, 0x2033, 0x2039, 0x203a, 0x20ab, 0x20ac, 0x2116, 0x2122, 0x2190, 0x2191, 0x2192, 0x2193,
       0x2212, 0x2c8, 0x2cc, 0x2d0, 0x3b8, 0x2248, 0x2260, 0x2264, 0x2265, 0x25a0, 0x25cf, 0x25cb, 0xd7, 0xf7} | set(range(0x250, 0x2a5))   # phiên âm quốc tế cho từ điển
SO = {ord(c) for c in "0123456789:.,%°-−+GBMK phútgiờ"}
DS = [("ss3", "SourceSans3.ttf", {"wght": 300}, SO), ("ss5", "SourceSans3.ttf", {"wght": 500}, DAY), ("ss7", "SourceSans3.ttf", {"wght": 700}, DAY),
      ("lt", "Literata.ttf", {"wght": 400, "opsz": 14}, DAY), ("ltd", "Literata.ttf", {"wght": 700, "opsz": 14}, DAY), ("lti", "Literata-Italic.ttf", {"wght": 400, "opsz": 14}, DAY),
      ("bt", "Bitter.ttf", {"wght": 400}, DAY), ("s4", "SourceSerif4.ttf", {"wght": 400, "opsz": 14}, DAY), ("bv", "BeVietnamPro-Regular.ttf", {}, DAY),
      ("pd", "Phudu.ttf", {"wght": 800}, DAY)]
f = open(RA, "w", encoding="utf-8", newline="\n")
f.write("// Sinh bởi .source/pack/tao_phong.py. Phông giấy phép SIL OFL 1.1.\n#include \"kg_chu.h\"\nnamespace kg {\n")
tong = 0; bang = []
for ten, tep, truc, day in DS:
    p = TTFont(PHONG / tep)
    if "fvar" in p:
        co = {a.axisTag for a in p["fvar"].axes}
        p = instancer.instantiateVariableFont(p, {k: v for k, v in truc.items() if k in co} | {a.axisTag: None for a in p["fvar"].axes if a.axisTag not in truc})
    o = subset.Options(); o.layout_features = []; o.hinting = False; o.drop_tables += ["GPOS", "GSUB", "GDEF", "STAT", "HVAR", "MVAR", "avar", "DSIG", "meta"]
    o.name_IDs = [1, 2]; o.notdef_outline = True
    s = subset.Subsetter(o); s.populate(unicodes=day); s.subset(p)
    b = io.BytesIO(); p.save(b); d = b.getvalue(); tong += len(d)
    thieu = [hex(c) for c in sorted(day) if c not in p.getBestCmap()]
    print(ten, len(d), "thiếu", len(thieu), " ".join(thieu[:14]))
    f.write(f"alignas(4) static const uint8_t {ten}[{len(d)}] = {{" + ",".join(map(str, d)) + "};\n")
    bang.append(f"{{{ten}, sizeof({ten})}}")
f.write("const PhongNhung PHONG_NHUNG[] = {" + ", ".join(bang) + "};\n}\n")
print("tổng", tong)
