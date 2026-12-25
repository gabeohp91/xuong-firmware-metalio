"""Chạy ẩn firmware Kính giấy theo kịch bản trong kich_ban/*.txt, nhiều kịch bản cùng lúc, mỗi cái một bản sao thẻ.
Lệnh mỗi dòng (# là ghi chú; thêm ! ở cuối tên lệnh để không chờ vẽ lại):
  giu <chữ>          giữ tay vào chữ đang hiện
  bam <chữ>          chạm vào chữ đang hiện     cham x,y[,ms]      vuot x1,y1,x2,y2[,ms]
  go <phím>          bấm từng phím trên bàn phím màn hình (chữ, số, dấu; telex gõ thô), _ là dấu cách
  phim <PHÍM[:ms]>   HOME PREV NEXT UP DOWN ENTER(AI) SLEEP(nguồn)
  man <tên>          chờ tới khi vẽ xong màn <tên>    cho <regex>   chờ một dòng nhật ký
  thay <chữ>         chữ này phải đang hiện     khong <chữ>        chữ này không được hiện
  chup <tên>         chụp ảnh                   nghi <ms>          log <regex>  nhật ký phải có
  #env A=B           biến môi trường            #the <tệp>=<nội dung>   ghi thêm vào thẻ     #chep <tệp trong dự án>=<tệp trên thẻ>      #bo <tệp>  bỏ khỏi thẻ      #dau <tên>  màn đầu tiên khi bật máy, mặc định là nha
  #gui <tệp trong kg_the hoặc kg_thu>|<loại>|<bộ>   gửi qua trang Nhận tệp ngay khi trang mở (nhật ký: gui <mã> <tệp>)
  #tep <regex đường dẫn>   sau khi chạy, thẻ phải có tệp khớp     #ktep <regex>   không được có
Dùng: kiem_man.py [--dung] [tên ...]"""
import json, os, re, shutil, subprocess, sys, tempfile, threading, time, urllib.error, urllib.parse, urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
GOC = Path(__file__).resolve().parents[2]; O_DAY = Path(__file__).parent
EXE = GOC / ".source/crosspoint/.pio/build/kg_sim/program.exe"; THE = GOC / "2_process/kg_the"; RA = GOC / "2_process/kg_kiem"
LOP = [["qwertyuiop", "asdfghjkl", "zxcvbnm"], ["1234567890", "@#%&*-+()", "!\"':;/?"], ["_=<>[]{}\\|", "~^`$€£¥°•", "…“”–«»"]]
def go_phim(c, lop):  # trả về (chuỗi chạm, lớp mới); toạ độ theo ManGo trong kg_go.cpp
    ra = []
    if c == "_": return [(368, 1136)], lop
    if c == ".": return [(491, 1136)], lop
    if c == ",": return [(245, 1136)], lop
    k = c.lower()
    for l in ([lop] + [x for x in (0, 1, 2) if x != lop]):
        for r, h in enumerate(LOP[l]):
            if k in h:
                if l != lop:
                    if lop == 0 or l == 0: ra.append((68, 1136))
                    if l == 2 or (lop == 2 and l == 1): ra.append((58, 1014))
                if c != k: ra.append((58, 1014))
                n = len(h); ra.append(((684 - n * 61 - (n - 1) * 6) // 2 + h.index(k) * 67 + 30, 714 + r * 122 + 56)); return ra, l
    raise SystemExit(f"không có phím {c}")
def gui_tep(cong, ds, kq):
    goc = f"http://127.0.0.1:{cong}"
    for _ in range(400):
        try: urllib.request.urlopen(goc + "/", timeout=2).read(); break
        except OSError: time.sleep(.2)
    else: kq.append("gui: trang không mở"); return
    for d in ds:
        t, l, b = (d.split("|") + ["", ""])[:3]; f = next(x for x in (THE / t, O_DAY / t) if x.exists()); nd = f.read_bytes(); g = "----kgthu"
        than = (f'--{g}\r\nContent-Disposition: form-data; name="tep"; filename="{f.name}"\r\nContent-Type: application/octet-stream\r\n\r\n').encode() + nd + f"\r\n--{g}--\r\n".encode()
        q = urllib.request.Request(goc + "/tai?" + urllib.parse.urlencode({"co": len(nd), "l": l, "b": b}), than, {"Content-Type": f"multipart/form-data; boundary={g}"})
        try: r = urllib.request.urlopen(q, timeout=40); kq.append(f"gui {r.status} {f.name} {r.read().decode()}")
        except urllib.error.HTTPError as e: kq.append(f"gui {e.code} {f.name} {e.read().decode()}")
        except OSError as e: kq.append(f"gui hong {f.name} {e}")
def doc(p):
    env, them, bo, tep, ktep, lenh, soat, gui = {}, [], [], [], [], ["0:WAIT:KG.*ve nha"], [], []
    moc = 0
    for d in p.read_text(encoding="utf-8").splitlines():
        d = d.strip()
        if d.startswith("#env "): k, v = d[5:].split("=", 1); env[k] = v.replace("{O_DAY}", O_DAY.as_posix()); continue
        if d.startswith("#the "): them.append(d[5:].split("=", 1)); continue
        if d.startswith("#chep "): a, b = d[6:].split("=", 1); them.append([b, GOC / a]); continue
        if d.startswith("#dau "): lenh[0] = f"0:WAIT:KG.* ve {d[5:]}\\b"; continue
        if d.startswith("#bo "): bo.append(d[4:]); continue
        if d.startswith("#tep "): tep.append(d[5:]); continue
        if d.startswith("#gui "): gui.append(d[5:]); continue
        if d.startswith("#ktep "): ktep.append(d[6:]); continue
        if not d or d.startswith("#"): continue
        l, _, g = d.partition(" "); cho = not l.endswith("!"); l = l.rstrip("!"); g = g.strip()
        def them_(x, cham=True):
            nonlocal moc
            moc += 220; lenh.append(f"{moc}:{x}")
            if cham and cho: lenh.append(f"{moc}:WAIT:KG.* ve "); moc = 0
        if l == "bam": them_("TEXT:" + g)
        elif l == "giu": them_("HOLD:" + g); moc += 500
        elif l == "cham": them_("TAP:" + g)
        elif l == "vuot": them_("SWIPE:" + g)
        elif l == "phim": them_(g)
        elif l == "go":
            lop = 0
            for c in g:
                cs, lop = go_phim(c, lop)
                for x, y in cs: them_(f"TAP:{x},{y}")
            if lop: them_("TAP:68,1136")
        elif l == "man": lenh.append(f"{moc}:WAIT:KG.* ve {g}\\b"); moc = 0
        elif l == "cho": lenh.append(f"{moc}:WAIT:{g}"); moc = 0
        elif l == "nghi": moc += int(g)
        elif l == "chup": moc += 200; lenh.append(f"{moc}:SHOT:{(RA / f'{p.stem}-{g}.bmp').as_posix()}")
        elif l in ("thay", "khong", "log"): soat.append((l, g, len(lenh)))
        else: raise SystemExit(f"{p.name}: lệnh lạ {l}")
        if l in ("thay", "khong"): moc += 60; lenh.append(f"{moc}:SHOT:{(RA / f'_{p.stem}-{len(soat)}.bmp').as_posix()}")
    lenh.append(f"{moc + 400}:QUIT"); return env, them, bo, tep, ktep, lenh, soat, gui
def chay(a):
    i, p = a; env, them, bo, tep, ktep, lenh, soat, gui = doc(p); loi, kg = [], []; luc = time.time()
    with tempfile.TemporaryDirectory(prefix="kg_", dir=RA) as tam:
        the = Path(tam) / "sd"; shutil.copytree(THE, the)
        for b in bo:
            q = the / b; shutil.rmtree(q) if q.is_dir() else q.unlink()
        for t, n in them: q = the / t; q.parent.mkdir(parents=True, exist_ok=True); (shutil.copy(n, q) if isinstance(n, Path) else q.write_text(n.replace("\\n", "\n"), encoding="utf-8"))
        kb = Path(tam) / "kb.txt"; kb.write_text("\n".join(lenh), encoding="utf-8")
        e = dict(os.environ, PATH=rf"C:\msys64\ucrt64\bin;{os.environ['PATH']}", CROSSPOINT_SIM_SD=the.as_posix(), CROSSPOINT_SIM_HTTP_PORT=str(18300 + i), CROSSPOINT_SIM_SCREEN_TEXT="1", CROSSPOINT_SIM_INPUT_SCRIPT="@" + kb.as_posix(), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", CROSSPOINT_SIM_WAIT_TIMEOUT_MS="25000", CROSSPOINT_SIM_TIME="1798079400", CROSSPOINT_SIM_HTTP_ROUTES=(O_DAY / "mang_gia.json").as_posix()); e.update(env)
        if gui: threading.Thread(target=gui_tep, args=(18300 + i, gui, kg), daemon=True).start()
        try: k = subprocess.run([str(EXE)], cwd=EXE.parent, env=e, timeout=240, stdout=subprocess.PIPE, stderr=subprocess.STDOUT); ma, log = k.returncode, k.stdout.decode("utf-8", "replace")
        except subprocess.TimeoutExpired as x: ma, log = "treo", (x.stdout or b"").decode("utf-8", "replace")
        ds = [f.relative_to(the).as_posix() for f in the.rglob("*") if f.is_file()]
        for r in tep: loi += [] if any(re.search(r, f) for f in ds) else [f"thẻ thiếu tệp {r}"]
        for r in ktep: loi += [f"thẻ còn tệp {f}" for f in ds if re.search(r, f)]
        log += "".join("\n" + x for x in kg)
        nk = the / ".may/nhatky/may.txt"
        if nk.exists(): log += "\n--- nhatky\n" + nk.read_text(encoding="utf-8")
    (RA / f"{p.stem}.log").write_text(log, encoding="utf-8")
    if ma != 0: loi.append(f"dừng bất thường (mã {ma}) " + " ".join(re.findall(r"\[SIM\] (?:TEXT not on screen|WAIT timed out).*", log)[:2]))
    # chữ trên màn tại mỗi lần chụp soát: dòng SCREEN cuối cùng trước khi ghi ảnh ấy
    man, tai = "", {}
    for d in log.splitlines():
        if "[SIM] SCREEN:" in d: man = d.split("SCREEN:", 1)[1]
        k = re.search(r"_" + re.escape(p.stem) + r"-(\d+)\.bmp", d)
        if k: tai[int(k[1])] = man
    for n, (l, g, _) in enumerate(soat, 1):
        if l == "log": loi += [] if re.search(g, log) else [f"nhật ký không có: {g}"]
        elif n not in tai: loi.append(f"không tới được bước soát '{g}'")
        elif (g in tai[n]) != (l == "thay"): loi.append(f"{'không thấy' if l == 'thay' else 'vẫn thấy'} '{g}' trên màn: {tai[n][:160]}")
    from PIL import Image
    for b in RA.glob(f"_{p.stem}-*.bmp"): b.unlink()
    for b in RA.glob(f"{p.stem}-*.bmp"): Image.open(b).convert("L").save(b.with_suffix(".png")); b.unlink()
    if "trang dung san lech" in log: loi.append("trang dựng sẵn khác trang vẽ thẳng")
    nhac = sorted(set(re.sub(r"^\[\d+\] *", "", d) for d in re.findall(r".*\[ERR\].*", log)))[:6]
    return p.stem, loi, nhac, time.time() - luc
if __name__ == "__main__":
    ts = [a for a in sys.argv[1:] if not a.startswith("--")]; RA.mkdir(parents=True, exist_ok=True)
    if "--dung" in sys.argv:
        sys.path.insert(0, str(GOC / ".source/pack")); import simu
        if not simu.pio("kg_sim"): sys.exit(1)
    ds = [p for p in sorted((O_DAY / "kich_ban").glob("*.txt")) if not ts or any(p.stem.startswith(t) for t in ts)]
    hong = 0
    for p in ds:
        for b in RA.glob(f"{p.stem}-*.png"): b.unlink()
    with ThreadPoolExecutor(int(os.environ.get("KG_LUONG", "10"))) as x:
        for v in as_completed([x.submit(chay, a) for a in enumerate(ds)]):  # in ngay khi xong từng kịch bản
            t, loi, nhac, g = v.result()
            hong += bool(loi); print(f"{'LỖI ' if loi else 'ĐẠT '} {t} ({g:.0f}s)"); [print("      ✗", l) for l in loi]; [print("      ·", n[:200]) for n in nhac]; sys.stdout.flush()
    print(f"{len(ds) - hong}/{len(ds)} kịch bản đạt"); sys.exit(hong > 0)
