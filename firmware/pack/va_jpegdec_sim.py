"""Cho JPEGDEC trong simulator đi đúng lối C 32 bit của ESP32. Lối 64 bit của thư viện hỏng trên Windows."""
Import("env")  # noqa: F821
from pathlib import Path
p = Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV") / "JPEGDEC/src/JPEGDEC.h"  # noqa: F821
if p.exists():
    s = p.read_text(encoding="utf-8", errors="replace")
    m = s.replace(" || defined (__x86_64__)", "")
    if m != s:
        p.write_text(m, encoding="utf-8")
        print("JPEGDEC: dung loi 32 bit nhu ESP32")
