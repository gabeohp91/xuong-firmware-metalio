#!/bin/bash
# Phá ngẫu nhiên tệp ảnh dưới ASan. bash chay.sh <thư mục tạm> <python có pillow> [số lần]
R="${1:?thiếu thư mục tạm}"; PY="${2:-python}"; N="${3:-300}"; mkdir -p "$R/o" "$R/m"; R="$(cd "$R" && pwd -W)"
O="$(cd "$(dirname "$0")" && pwd -W)"; cd "$O/../../crosspoint" || exit 1
for d in "/c/Program Files/LLVM"/lib/clang/*/lib/windows; do PATH="$PATH:$d"; done
CC="/c/Program Files/LLVM/bin/clang.exe"; J=.pio/libdeps/kg_sim/JPEGDEC/src; PJ=freeink-sdk/libs/assets/ProgressiveJpeg
F="-O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=function,alignment,shift,signed-integer-overflow -D_CRT_SECURE_NO_WARNINGS -DHAVE_CONFIG_H -DNO_SIMD -Ilib/WebpDec -Ilib/miniz/src -I$J -I$PJ/include -Isrc/kinhgiay"
for f in lib/WebpDec/src/*/*.c lib/miniz/src/miniz_impl.c; do "$CC" $F -c "$f" -o "$R/o/$(basename "$f" .c).o" & done
for f in src/kinhgiay/kg_anh.cpp src/kinhgiay/kg_jpeg.cpp $PJ/src/ProgressiveJpeg.cpp $J/JPEGDEC.cpp "$O/thu_anh.cpp"; do "$CC" $F -std=gnu++20 -c "$f" -o "$R/o/$(basename "$f" .cpp).o" & done
wait; "$CC" $F "$R"/o/*.o -o "$R/thu_anh.exe" || exit 1
"$PY" - "$R/m" <<'P'
import sys, zipfile, io
from pathlib import Path
from PIL import Image
m = Path(sys.argv[1]); z = zipfile.ZipFile(Path.cwd().parents[1] / "1_input/sach_thu/anh_dac_biet.cbz")
for t in z.namelist():
    im = Image.open(io.BytesIO(z.read(t)))
    if t.endswith("gif"): continue
    if im.width > 1500:
        im = im.resize((im.width // 4, im.height // 4)); im.save(m / t, quality=80, progressive=t.startswith("13")) if t.endswith("jpg") else im.save(m / t)
    else: (m / t).write_bytes(z.read(t))
a = Image.open(io.BytesIO(z.read("05.png"))).resize((500, 750)); a.save(m / "alpha.webp", quality=70); a.save(m / "mat_khong.webp", lossless=True)
a.convert("CMYK").save(m / "cmyk2.jpg", quality=60, subsampling=0, restart_marker_blocks=7)
a.convert("RGB").save(m / "422.jpg", subsampling=1, optimize=True); a.convert("RGB").save(m / "rst.jpg", restart_marker_blocks=9, quality=50)
Image.open(io.BytesIO(z.read("01.jpg"))).resize((2300, 3400)).save(m / "luytien_nua.jpg", progressive=True, quality=30)
Image.open(io.BytesIO(z.read("01.jpg"))).resize((4400, 6600)).save(m / "nua_phan_tu.jpg", progressive=True, quality=25)
P
export ASAN_OPTIONS=allocator_may_return_null=1:detect_leaks=0; HONG=0; i=0
for f in "$R"/m/*; do i=$((i+1)); n=$N; case "$f" in *nua*|*07*|*08*) n=$((N/6));; esac; ( "$R/thu_anh.exe" $i $n "$f" > "$R/$(basename "$f").txt" 2>&1; echo "ma $?" >> "$R/$(basename "$f").txt" ) & done; wait
for f in "$R"/*.txt; do if grep -q "^ma 0" "$f"; then sed -n 1p "$f" | sed 's/.*\///'; else HONG=1; echo "HỎNG $f"; grep -m6 "ERROR\|error\|HỎNG\|#[0-4] " "$f"; fi; done; exit $HONG
