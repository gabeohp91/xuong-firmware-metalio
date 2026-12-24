"""Dựng và chạy thử đồng hồ (HalClock.cpp thật) với chip giờ giả."""
import os, subprocess, sys, tempfile
from pathlib import Path
D = Path(__file__).resolve().parent
G = Path(r"C:\msys64\ucrt64\bin")
with tempfile.TemporaryDirectory() as t:
    exe = Path(t) / "thu_gio.exe"
    env = dict(os.environ, PATH=f"{G};{os.environ['PATH']}")
    r = subprocess.run([G / "g++.exe", "-std=c++20", "-DKG_THU_GIO", "-Dlocaltime_r(a,b)=localtime_s(b,a)", "-Dgmtime_r(a,b)=gmtime_s(b,a)", "-I", D, "-I", D.parents[1] / "crosspoint/lib/hal",
                        D / "thu_gio.cpp", D.parents[1] / "crosspoint/lib/hal/HalClock.cpp", "-static", "-o", exe], env=env)
    if r.returncode: sys.exit(r.returncode)
    r = subprocess.run([exe], capture_output=True, text=True, encoding="utf-8"); print(r.stdout); sys.exit(r.returncode)
