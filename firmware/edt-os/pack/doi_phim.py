"""Đổi phim MP4, MKV, MOV… thành tệp .avi mà Kính giấy xem được: hình JPEG 5 khung mỗi giây, vừa khít màn, tiếng MP3.
Dùng: doi_phim.py <tệp hoặc thư mục> … [--doc] [--fps 5] [--ra <thư mục>]
Phim ngang được xoay sẵn 90 độ để kín màn, cầm máy nằm ngang mà xem; --doc thì giữ chiều dọc, hình nhỏ hơn.
Phim dài hơn 50 phút được cắt thành nhiều phần, vì mỗi tệp .avi chỉ nên dưới 1 GB."""
import argparse, json, re, subprocess, sys
from pathlib import Path
DUOI = {".mp4", ".mkv", ".mov", ".webm", ".avi", ".m4v", ".ts", ".wmv", ".flv"}
def do(f):
    r = json.loads(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type,width,height:stream_side_data=rotation:format=duration", "-of", "json", str(f)], capture_output=True, text=True, encoding="utf-8", check=True).stdout)
    v = next((s for s in r["streams"] if s["codec_type"] == "video"), None)
    if not v: raise ValueError("tệp không có hình")
    w, h = v["width"], v["height"]
    if any(abs(int(d.get("rotation", 0))) % 180 == 90 for d in v.get("side_data_list", [])): w, h = h, w
    return w, h, float(r["format"].get("duration", 0)), any(s["codec_type"] == "audio" for s in r["streams"])
def doi(f, ra, doc, fps, chay=None, ten=None):
    """chay(lệnh ffmpeg, số giây): để nơi gọi tự chạy và báo tiến độ. Trả về True nếu đã xoay ngang."""
    w, h, dai, tieng = do(f); xoay = w > h * 1.05 and not doc
    loc = [f"fps={fps}"] + (["transpose=1"] if xoay else []) + ["scale=684:1216:force_original_aspect_ratio=decrease:force_divisible_by=4:flags=lanczos", "eq=contrast=1.12:saturation=0", "unsharp=5:5:0.5", "format=yuvj420p"]
    ten = ten or re.sub(r'[\\/:*?"<>|]', "", f.stem)
    lenh = ["ffmpeg", "-y", "-v", "error", "-i", str(f), "-map", "0:v:0"] + (["-map", "0:a:0", "-c:a", "libmp3lame", "-b:a", "64k", "-ac", "1", "-ar", "32000"] if tieng else []) + ["-vf", ",".join(loc), "-c:v", "mjpeg", "-q:v", "6", "-huffman", "default"]
    if dai > 3000: lenh += ["-f", "segment", "-segment_time", "3000", "-reset_timestamps", "1", "-segment_format", "avi", "-segment_start_number", "1", str(ra / f"{ten} %02d.avi")]
    else: lenh.append(str(ra / f"{ten}.avi"))
    if chay: chay(lenh[4:], dai); return xoay
    subprocess.run(lenh, check=True)
    r = sorted(ra.glob(ten.replace("[", "[[]") + "*.avi")); mb = sum(x.stat().st_size for x in r) / 1e6
    print(f"  xong: {len(r)} tệp, {mb:.1f} MB" + (", đã xoay ngang" if xoay else "") + ("" if tieng else ", phim không có tiếng")); return xoay
def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument("tep", nargs="+"); a.add_argument("--doc", action="store_true"); a.add_argument("--fps", type=int, default=5); a.add_argument("--ra", default=r"D:\Download\PhimChoMay"); o = a.parse_args()
    ra = Path(o.ra); ra.mkdir(parents=True, exist_ok=True); loi = 0
    ds = [x for t in o.tep for x in (sorted(y for y in Path(t).iterdir() if y.suffix.lower() in DUOI) if Path(t).is_dir() else [Path(t)])]
    for f in ds:
        print(f.name, flush=True)
        try: doi(f, ra, o.doc, max(1, min(10, o.fps)))
        except (subprocess.CalledProcessError, ValueError, OSError) as e: loi += 1; print("  LỖI:", e)
    print(f"Tệp nằm ở {ra}. Chép vào thư mục Nghe/Phim trên thẻ nhớ, rồi mở mục Nghe."); return 1 if loi else 0
if __name__ == "__main__": sys.exit(main())
