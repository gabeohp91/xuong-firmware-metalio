#!/bin/bash
# Chạy hết phép thử kg_pdf trong khoảng một phút. Cách dùng: bash chay_het.sh <thư mục tạm> <python có pymupdf, reportlab, pikepdf, fonttools, pillow, numpy>
# Thoát 0 khi mọi mục ĐẠT. Thư mục tạm nên nằm ngoài dự án (mẫu và bản dựng nặng khoảng 60 MB).
R="${1:?thiếu thư mục tạm}"; PY="${2:-python}"
O="$(cd "$(dirname "$0")" && (pwd -W 2>/dev/null || pwd))"
mkdir -p "$R/mau" "$R/anh" "$R/nk" && R="$(cd "$R" && (pwd -W 2>/dev/null || pwd))"
G="$(cd "$O/../../.." && (pwd -W 2>/dev/null || pwd))/.research/research_giao_dien/phong_chu"
export PYTHONIOENCODING=utf-8 PYTHONUTF8=1 KG_PHONG="$G/BeVietnamPro-Regular.ttf" KG_PHONG_DAM="$G/BeVietnamPro-ExtraBold.ttf"
export ASAN_OPTIONS=allocator_may_return_null=1:detect_leaks=0
for d in "/c/Program Files/LLVM"/lib/clang/*/lib/windows; do PATH="$PATH:$d"; done
HONG=0; bao() { if [ "$1" = 0 ]; then echo "ĐẠT   $2"; else echo "HỎNG  $2"; HONG=1; fi; }
SECONDS=0
sh "$O/dung.sh" "$R" > "$R/nk/dung.txt" 2>&1; bao $? "dựng bằng g++"; grep -E "warning|error" "$R/nk/dung.txt"
T="$R/thu_pdf.exe"; PHA="$T"
if [ -x "/c/Program Files/LLVM/bin/clang.exe" ] && sh "$O/dung.sh" "$R" asan > "$R/nk/dung_asan.txt" 2>&1; then PHA="$R/thu_asan.exe"; echo "      có ASan và UBSan"; else echo "      KHÔNG có ASan, phá tệp chỉ bắt được sập và treo"; fi
"$PY" "$O/tao_mau.py" "$R/mau" > "$R/nk/mau.txt" 2>&1; bao $? "tạo mẫu: $(ls "$R/mau"/*.pdf | wc -l) tệp"
"$PY" -I "$O/so_sanh.py" "$T" "$R/mau" "$R/anh" > "$R/nk/so_sanh.txt" 2>&1
"$PY" -I - "$R/nk/so_sanh.txt" <<'PY'
import re, sys
hong = 0; n = 0; loi = {"khoa_aes_256": "Tệp có mật khẩu", "khoa_rc4": "Tệp có mật khẩu", "khong_phai": "Tệp này không phải PDF", "rong": "Tệp hỏng"}
for l in open(sys.argv[1], encoding="utf-8"):
    t = l.split(".pdf")[0]; n += 1
    if t in loi: ok = loi[t] in l
    else:
        c = re.search(r"trang (\d+)/(\d+) \| từ khớp (\d+)/(\d+)", l); h = [float(x) for x in re.findall(r"\(\d+, [\d.]+, ([\d.]+)\)", l)]
        ok = bool(c) and c[1] == c[2] and (c[4] == "0" or int(c[3]) / int(c[4]) >= (0.85 if "viet_tay" in t else 0.95)) and bool(h) and max(h) <= 0.5 and "HỎNG" not in l
    if not ok: hong += 1; print("     ", l.strip())
sys.exit(1 if hong or n < 25 else 0)
PY
bao $? "so chữ và hình với pymupdf (ảnh ghép ở $R/anh)"
chay() { ( "$@" > "$R/nk/$N.txt" 2>&1; echo "ma $?" >> "$R/nk/$N.txt" ) & }
for f in anh viet_tay fax objstm hai_cot ma_aes_256 xoay tang_dan phang_dau_roi phang_bang phang_anh phang_viet_tay; do N="pha_$f"; chay "$PHA" pha "$R/mau/$f.pdf" 7 500; done
wait; ! grep -L "^ma 0" "$R"/nk/pha_*.txt | grep .; bao $? "phá tệp: 12 mẫu x 500 biến thể"
for f in anh viet_tay fax objstm hai_cot ma_aes_256; do N="het_$f"; chay "$T" het "$R/mau/$f.pdf"; done
wait; ! grep -L "^ma 0" "$R"/nk/het_*.txt | grep .; bao $? "giả hết bộ nhớ ở từng lần cấp phát, 6 mẫu"
for f in "$R"/mau/*.pdf; do echo "$(basename "$f") $("$T" do "$f" 6 2>/dev/null | tail -1)"; done > "$R/nk/do.txt"
"$PY" -I - "$R/nk/do.txt" <<'PY'
import re, sys
s = open(sys.argv[1], encoding="utf-8").read(); hong = 0
for ten, m, toi in (("chữ", r"chu tb.*?dinh ([\d.]+) MB", 6), ("vẽ", r"ve tb.*?dinh ([\d.]+) MB", 6), ("stack chữ", r"chu tb.*?stack (\d+)", 20000), ("stack vẽ", r"ve tb.*?stack (\d+)", 20000)):
    v = max(float(x) for x in re.findall(m, s)); hong |= v > toi; print(f"      đỉnh {ten}: {v:g} (mức cho phép {toi})")
sys.exit(hong)
PY
bao $? "bộ nhớ và stack"
echo "Hết $SECONDS giây"; exit $HONG
