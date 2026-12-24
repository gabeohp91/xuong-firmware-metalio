#!/bin/sh
# Dựng chương trình thử bằng g++ của ucrt64 (và bản ASan/UBSan bằng clang nếu máy có). Cách dùng: dung.sh <thư mục ra> [asan]
set -e
mkdir -p "$1/o"; O="$(cd "$1" && (pwd -W 2>/dev/null || pwd))"
cd "$(dirname "$0")/../.."   # đứng ở .source để mọi đường dẫn là tương đối, không có dấu cách
K=kg_thu/pdf; CP=crosspoint; FI="$CP/freeink-sdk/libs/font/FreeInkFont"
INC="-I$CP/src/kinhgiay -I$CP/lib/miniz/src -I$FI/third_party/freetype/include -I$FI/include -Icrosspoint-simulator/src"
CO="-DFREEINK_FONT_ENABLE_AUTOHINT=1 -DFREEINK_FONT_ENABLE_CFF=1"
if [ "$2" = asan ]; then
  CC="/c/Program Files/LLVM/bin/clang.exe"; CXX="$CC"
  C="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=function -D_CRT_SECURE_NO_WARNINGS -DKG_PDF_KIEM_NHO"; B=a_
  CPP="-std=gnu++20 -Wno-everything"
else
  export PATH="/c/msys64/ucrt64/bin:$PATH"; CC=gcc; CXX=g++
  C="-O2 -g"; B=g_
  CPP="-std=gnu++2a -fno-exceptions -Wall -Wextra"
fi
bien() { # nguồn, đích, cờ
  if [ ! -f "$2" ] || [ "$1" -nt "$2" ] || { [ "$4" = p ] && { [ "$CP/src/kinhgiay/kg_pdf_noi.h" -nt "$2" ] || [ "$CP/src/kinhgiay/kg_pdf_bang.inc" -nt "$2" ]; }; }; then echo "$1" >> "$O/o/log"; "$CC" $C $CO $INC $3 -c "$1" -o "$2"; fi
}
for f in "$FI"/src/freetype/*.c; do bien "$f" "$O/o/$B$(basename "$f" .c).o" "-w" & done
bien "$CP/lib/miniz/src/miniz_impl.c" "$O/o/${B}miniz.o" "-w" &
for f in "$CP"/src/kinhgiay/kg_pdf*.cpp; do bien "$f" "$O/o/$B$(basename "$f" .cpp).o" "$CPP" p & done
for j in $(jobs -p); do wait $j; done
if [ "$2" = asan ]; then
  "$CXX" $C $INC $CPP "$K/thu_pdf.cpp" "$O"/o/a_*.o -o "$O/thu_asan.exe"
else
  "$CXX" $C $INC -std=gnu++2a -w -DDEM_BO_NHO "$K/thu_pdf.cpp" "$O"/o/g_*.o -static -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free -Wl,--stack,4194304 -o "$O/thu_pdf.exe"
fi
