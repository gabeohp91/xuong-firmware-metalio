//! Phần Đổi tệp: nhận tệp thả vào, gọi doi_tep.py hoặc sach_noi.py của dự án, giữ hàng việc và tiến độ.
//! Kèm phần Đánh giá và Làm nhẹ những tệp đã nằm trên thẻ (toi_uu.py): cũng là việc trong hàng, `kieu` là "xet" hoặc "nhe".
//! Các bộ đổi vẫn là Python vì dựa vào nhiều thư viện (đọc PDF, HEIC, MOBI, giọng đọc); máy không có dự án thì phần này báo rõ là thiếu.
use crate::kem;
use crate::xuong::{Kq, bay_gio, khoa, loi};
use serde_json::{Value, json};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read};
use std::os::windows::process::CommandExt;
use std::path::{Component, Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::{Arc, Mutex};

const EM: u32 = 0x0800_0000;
const UU_TIEN_THAP: u32 = 0x4000;

struct Viec { id: u64, ten: String, co: u64, noi: String, goc: PathBuf, doc: Option<PathBuf>, trang: &'static str, chu: String, phan: f64, muc: Vec<Value>, loi: Vec<Value>, luc: i64, lenh: Vec<String>, pid: Option<u32>, kieu: &'static str, kq: Value, cat: Option<PathBuf> }
#[derive(Default)]
struct Hang { viec: Vec<Viec>, so: u64, chay: usize, the: Option<(PathBuf, String, u64, u64)>, luc_the: i64 }
struct Trong { h: Mutex<Hang>, tam: PathBuf, pack: PathBuf, py: PathBuf, thu_muc: PathBuf }
pub struct Doi(Arc<Trong>);

const CHAY: [&str; 3] = ["gui", "cho", "dang"];
/// Tên một nấc thư mục do trang gửi lên: bỏ ký tự cấm và mọi cách leo ra ngoài.
fn nac(s: &str) -> String {
    let s: String = s.chars().map(|c| if (c as u32) < 32 || "<>:\"/\\|?*".contains(c) { '_' } else { c }).collect();
    let s: String = s.trim_start_matches('.').trim_end_matches(['.', ' ']).chars().take(140).collect();
    if s.is_empty() { "_".into() } else { s }
}
fn giet(pid: u32) { let _ = Command::new("taskkill").args(["/PID", &pid.to_string(), "/T", "/F"]).creation_flags(EM).stdout(Stdio::null()).stderr(Stdio::null()).spawn(); }
pub fn mo_thu_muc(d: &Path) { let _ = Command::new("explorer.exe").arg(d).spawn(); }

impl Trong {
    fn chay_hang(self: &Arc<Self>) {
        loop {
            let (id, lenh) = {
                let mut h = khoa(&self.h);
                if h.chay >= 2 { return; }
                // Danh sách xếp mới nhất lên đầu, nên việc vào trước nằm cuối.
                let Some(v) = h.viec.iter_mut().rev().find(|v| v.trang == "cho") else { return };
                v.trang = "dang"; v.chu = "Đang bắt đầu".into();
                let r = (v.id, v.lenh.clone());
                h.chay += 1;
                r
            };
            let s = self.clone();
            std::thread::spawn(move || {
                let cuoi = s.chay_mot(id, &lenh);
                {
                    let mut h = khoa(&s.h);
                    h.chay -= 1;
                    if let Some(v) = h.viec.iter_mut().find(|v| v.id == id) {
                        v.pid = None;
                        if v.trang == "dang" {
                            if let Err(e) = cuoi && v.loi.is_empty() { v.loi.push(json!({ "loi": e })); }
                            v.trang = if v.muc.is_empty() && v.kq.is_null() { "hong" } else { "xong" };
                            v.phan = 1.;
                        }
                    }
                }
                s.don_tam(id);
                s.chay_hang();
            });
        }
    }
    fn don_tam(&self, id: u64) { for _ in 0..5 { if std::fs::remove_dir_all(self.tam.join(id.to_string())).is_ok() || !self.tam.join(id.to_string()).exists() { return; } std::thread::sleep(std::time::Duration::from_millis(200)); } }
    fn chay_mot(&self, id: u64, lenh: &[String]) -> Result<(), String> {
        const DUNG: &str = "Chương trình đổi tệp dừng giữa chừng";
        let mut p = Command::new(&self.py).arg("-B").args(lenh).env("PYTHONUTF8", "1").env("PYTHONUNBUFFERED", "1").creation_flags(EM | UU_TIEN_THAP)
            .stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().map_err(|e| format!("Không mở được bộ đổi tệp: {e}"))?;
        let huy = { let mut h = khoa(&self.h); let v = h.viec.iter_mut().find(|v| v.id == id); v.is_none_or(|v| { v.pid = Some(p.id()); v.trang == "huy" }) };
        if huy { giet(p.id()); }
        let (ra, mut hong) = (p.stdout.take(), p.stderr.take());
        let doc_hong = std::thread::spawn(move || { let mut b = vec![]; if let Some(h) = &mut hong { let _ = h.read_to_end(&mut b); } String::from_utf8_lossy(&b).trim().lines().last().unwrap_or("").to_string() });
        let mut ra = BufReader::new(ra.ok_or(DUNG)?);
        let mut b = vec![];
        while ra.read_until(b'\n', &mut b).is_ok_and(|n| n > 0) {
            let s = String::from_utf8_lossy(&b).trim().to_string();
            b.clear();
            if let Some(v) = khoa(&self.h).viec.iter_mut().find(|v| v.id == id) { if v.doc.is_some() { nhan_doc(v, &s); } else { nhan_json(v, &s); } }
        }
        let ma = p.wait().map_err(|e| e.to_string())?;
        let hong = doc_hong.join().unwrap_or_default();
        if ma.success() { Ok(()) } else { Err(if hong.is_empty() { DUNG.into() } else { hong.chars().take(600).collect() }) }
    }
}
fn nhan_json(v: &mut Viec, s: &str) {
    let Ok(j) = serde_json::from_str::<Value>(s) else { return };
    if j["xet"].is_object() { v.kq = j["xet"].clone(); return; }
    if j["nhe"].is_object() { v.kq = j["nhe"].clone(); }
    if j["loi"].is_string() { v.loi.push(json!({ "loi": j["loi"], "tep": j["tep"] })); }
    else if j["ra"].is_array() { v.muc.push(json!({ "loai": j["loai"], "ra": j["ra"], "nhac": j["nhac"] })); }
    else { if let Some(c) = j["chu"].as_str() { v.chu = c.into(); } if let Some(p) = j["phan"].as_f64() { v.phan = p; } }
}
/// Dòng của sach_noi.py: `3/12 Tên/003.mp3 (4,2 MB, còn 5 phút)`.
fn nhan_doc(v: &mut Viec, s: &str) {
    let chuong = || -> Option<(f64, f64, &str, &str)> { let (a, r) = s.split_once('/')?; let (b, r) = r.split_once(' ')?; let i = r.rfind(".mp3 (")?; Some((a.parse().ok()?, b.parse().ok()?, &r[..i + 4], r[i + 6..].strip_suffix(')')?)) };
    if let Some((a, b, tep, y)) = chuong() {
        v.phan = a / b;
        v.chu = format!("Chương {a}/{b}{}", y.find("còn ").map(|i| format!(", {}", y[i..].split(')').next().unwrap_or(""))).unwrap_or_default());
        let mut ra = v.muc.first().and_then(|m| m["ra"].as_array().cloned()).unwrap_or_default();
        ra.push(json!([format!("Nghe/SachNoi/{tep}"), 0]));
        v.muc = vec![json!({ "loai": "Nghe", "nhac": format!("{} chương", ra.len()), "ra": ra })];
    } else if s.starts_with("LỖI") || s.starts_with("Chưa cài") { v.loi.push(json!({ "loi": s.trim_start_matches("LỖI ở ") })); }
    else if s.contains("chữ cái") { v.chu = "Đang đọc chương đầu".into(); }
}

pub type Tham = HashMap<String, String>;
fn so(u: &Tham, k: &str) -> u64 { u.get(k).and_then(|x| x.parse().ok()).unwrap_or(0) }

/// Ba lựa chọn cho ảnh: số mức xám, độ nét, tăng tương phản. Giá trị lạ thì về mặc định.
fn muc_anh(u: &Tham) -> Vec<String> {
    [("xam", ["16", "8", "4", "2"].as_slice()), ("co", &["tu", "1", "1.5", "2"]), ("tp", &["0", "1"])].iter()
        .flat_map(|(k, v)| [format!("--{k}"), u.get(*k).filter(|x| v.contains(&x.as_str())).map_or(v[0], String::as_str).to_string()]).collect()
}
/// Đường dẫn trong thẻ do trang gửi lên: chỉ gồm tên thường, không leo ra ngoài.
fn trong_the(t: &str) -> bool { !t.is_empty() && Path::new(t).components().all(|c| matches!(c, Component::Normal(_))) && !t.contains(':') }

impl Doi {
    pub fn moi(goc: &Path, lam: &Path) -> Self {
        let tam = lam.join("doi_tep");
        let _ = std::fs::remove_dir_all(&tam);
        let tai = if Path::new(r"D:\Download").is_dir() { PathBuf::from(r"D:\Download") } else { PathBuf::from(std::env::var_os("USERPROFILE").unwrap_or_default()).join("Downloads") };
        Self(Arc::new(Trong { h: Default::default(), tam, pack: goc.join(r".source\pack"), py: std::env::var_os("XUONG_PY").map_or_else(|| goc.join(r".venv\Scripts\python.exe"), Into::into), thu_muc: std::env::var_os("XUONG_THU_MUC_DOI").map_or_else(|| tai.join("ChoMayDocSach"), Into::into) }))
    }
    /// Vì sao chưa đổi được tệp; None là dùng được.
    pub fn thieu(&self) -> Option<&'static str> { (!self.0.py.exists() || !self.0.pack.join("doi_tep.py").exists()).then_some("Phần đổi tệp cần bộ công cụ trong thư mục dự án, máy này chưa có") }
    fn do_the(&self) { let t = kem::o_the(); let mut h = khoa(&self.0.h); h.the = t; h.luc_the = bay_gio(); }
    fn noi_nhan(&self, noi: &str, the_nhanh: &Path) -> Kq<PathBuf> {
        match noi {
            "ao" => Ok(the_nhanh.into()),
            "thu_muc" => Ok(self.0.thu_muc.clone()),
            "the" => match khoa(&self.0.h).the.as_ref().filter(|t| t.0.exists()) { Some(t) => Ok(t.0.clone()), None => loi(409, "Không thấy thẻ nhớ. Cắm đầu đọc thẻ, hoặc bật chế độ ổ đĩa USB trên máy") },
            _ => loi(400, "Chưa chọn nơi nhận"),
        }
    }
    fn voi<T>(&self, id: u64, f: impl FnOnce(&mut Viec) -> Kq<T>) -> Kq<T> { match khoa(&self.0.h).viec.iter_mut().find(|v| v.id == id) { Some(v) => f(v), None => loi(404, "Không còn việc này") } }
    fn them(&self, v: Viec) -> u64 { let mut h = khoa(&self.0.h); h.so += 1; let id = h.so; h.viec.insert(0, Viec { id, ..v }); id }

    pub fn xem(&self) -> Value {
        if bay_gio() - khoa(&self.0.h).luc_the > 4000 { self.do_the(); }
        let h = khoa(&self.0.h);
        json!({ "the": h.the.as_ref().map(|t| json!({ "goc": t.0, "ten": t.1, "trong": t.2, "tong": t.3 })), "thuMuc": self.0.thu_muc, "thieu": self.thieu(),
            "viec": h.viec.iter().map(|v| json!({ "id": v.id, "trang": v.trang, "chu": v.chu, "phan": v.phan, "muc": v.muc, "loi": v.loi, "luc": v.luc, "ten": v.ten, "co": v.co, "noi": v.noi, "goc": v.goc, "doc": v.doc, "kieu": v.kieu, "kq": v.kq })).collect::<Vec<_>>() })
    }
    pub fn moi_viec(&self, u: &Tham, the_nhanh: &Path) -> Kq<Value> {
        if let Some(t) = self.thieu() { return loi(409, t); }
        let noi = u.get("noi").map_or("", String::as_str);
        if noi == "the" { self.do_the(); }
        let (g, co) = (self.noi_nhan(noi, the_nhanh)?, so(u, "co"));
        std::fs::create_dir_all(&self.0.tam)?;
        if kem::cho_trong(&self.0.tam).is_some_and(|t| co as f64 * 1.1 > t.0 as f64) { return loi(413, "Ổ đĩa không đủ chỗ để nhận tệp này"); }
        let ten: String = u.get("ten").map_or("Tệp", String::as_str).chars().take(200).collect();
        let id = self.them(Viec { id: 0, ten, co, noi: noi.into(), goc: g.clone(), doc: None, trang: "gui", chu: "Đang nhận tệp".into(), phan: 0., muc: vec![], loi: vec![], luc: bay_gio(), lenh: vec![], pid: None, kieu: "", kq: Value::Null, cat: None });
        let d = self.0.tam.join(id.to_string());
        std::fs::create_dir_all(d.join("vao"))?;
        let mut l: Vec<String> = [self.0.pack.join("doi_tep.py").display().to_string(), "--ra".into(), g.display().to_string(), "--tam".into(), d.display().to_string(), "--fps".into(), u.get("fps").and_then(|x| x.parse::<u32>().ok()).unwrap_or(5).clamp(1, 10).to_string(), "--anh".into(), if u.get("anh").is_some_and(|x| x == "TheNhanh") { "TheNhanh" } else { "Anh" }.into()].into();
        if u.get("giu_doc").is_some_and(|x| x == "1") { l.push("--giu-doc".into()); }
        l.extend(muc_anh(u));
        l.push("--".into());
        self.voi(id, |v| { v.lenh = l; Ok(()) })?;
        Ok(json!({ "id": id }))
    }
    fn viec_the(&self, u: &Tham, the_nhanh: &Path, kieu: &'static str, ten: &str) -> Kq<(PathBuf, Viec)> {
        if let Some(t) = self.thieu() { return loi(409, t); }
        let noi = u.get("noi").map_or("", String::as_str);
        if noi == "the" { self.do_the(); }
        let g = self.noi_nhan(noi, the_nhanh)?;
        if !g.is_dir() { return loi(404, "Nơi này chưa có gì để xem"); }
        let mut h = khoa(&self.0.h);
        if h.viec.iter().any(|v| v.goc == g && !v.kieu.is_empty() && CHAY.contains(&v.trang)) { return loi(409, "Đang làm việc này rồi"); }
        h.viec.retain(|v| !(v.kieu == "xet" && v.goc == g));     // kết quả đánh giá cũ không còn đúng
        Ok((g.clone(), Viec { id: 0, ten: ten.into(), co: 0, noi: noi.into(), goc: g, doc: None, trang: "gui", chu: "Đang chờ lượt".into(), phan: 0., muc: vec![], loi: vec![], luc: bay_gio(), lenh: vec![], pid: None, kieu, kq: Value::Null, cat: None }))
    }
    fn toi_uu(&self) -> String { self.0.pack.join("toi_uu.py").display().to_string() }
    /// Xem từng tệp đang có trên thẻ đã hợp với máy chưa. Chỉ đọc.
    pub fn xet(&self, u: &Tham, the_nhanh: &Path) -> Kq<Value> {
        let (g, v) = self.viec_the(u, the_nhanh, "xet", "Đánh giá tệp")?;
        let id = self.them(Viec { lenh: vec![self.toi_uu(), "xet".into(), g.display().to_string()], trang: "cho", ..v });
        self.0.chay_hang();
        Ok(json!({ "id": id }))
    }
    /// Làm nhẹ những tệp được chọn, thay ngay trên thẻ. Bản gốc cất về máy tính trước.
    pub fn nhe(&self, u: &Tham, the_nhanh: &Path, ds: &[u8]) -> Kq<Value> {
        let Some(ds) = serde_json::from_slice::<Vec<String>>(ds).ok().filter(|d| !d.is_empty() && d.iter().all(|t| trong_the(t))) else { return loi(400, "Chưa chọn tệp nào") };
        let (g, v) = self.viec_the(u, the_nhanh, "nhe", &format!("Làm nhẹ {} tệp", ds.len()))?;
        let cat = self.0.thu_muc.join("Ban_goc").join(chrono::Local::now().format("%Y-%m-%d_%H%M%S").to_string());
        let id = self.them(Viec { cat: Some(cat.clone()), ..v });
        let d = self.0.tam.join(id.to_string());
        let dat = std::fs::create_dir_all(&d).and_then(|()| std::fs::write(d.join("ds.json"), json!(ds).to_string()));
        let mut l: Vec<String> = [self.toi_uu(), "nhe".into(), g.display().to_string(), "--goc".into(), cat.display().to_string(), "--tep".into(), d.join("ds.json").display().to_string(), "--tam".into(), d.display().to_string()].into();
        l.extend(muc_anh(u));
        self.voi(id, |v| { v.trang = if dat.is_ok() { "cho" } else { "hong" }; v.lenh = l; Ok(()) })?;
        dat?;
        self.0.chay_hang();
        Ok(json!({ "id": id }))
    }
    /// Một tệp trông thế nào trên màn máy, trước và sau khi làm nhẹ. Không ghi gì.
    pub fn xem_thu(&self, u: &Tham, the_nhanh: &Path) -> Kq<Value> {
        if let Some(t) = self.thieu() { return loi(409, t); }
        let Some(t) = u.get("tep").filter(|t| trong_the(t)) else { return loi(400, "Tên tệp không hợp lệ") };
        let f = self.noi_nhan(u.get("noi").map_or("", String::as_str), the_nhanh)?.join(t.replace('/', "\\"));
        if !f.is_file() { return loi(404, "Tệp này không còn trên thẻ"); }
        let r = Command::new(&self.0.py).args(["-B", &self.toi_uu(), "thu", &f.display().to_string()]).args(muc_anh(u)).env("PYTHONUTF8", "1").creation_flags(EM).stdin(Stdio::null()).output()?;
        match String::from_utf8_lossy(&r.stdout).lines().filter_map(|l| serde_json::from_str::<Value>(l).ok()).find(|j| j["thu"].is_object()) { Some(j) => Ok(j["thu"].clone()), None => loi(409, "Tệp này không xem thử được") }
    }
    /// Chỗ cất một tệp đang gửi lên; đường dẫn do trang đưa chỉ được nằm trong thư mục của việc đó.
    pub fn cho_gui(&self, u: &Tham) -> Kq<PathBuf> {
        let id = so(u, "id");
        self.voi(id, |v| if v.trang == "gui" { Ok(()) } else { loi(409, "Việc này đã bắt đầu hoặc đã huỷ") })?;
        let vao = self.0.tam.join(id.to_string()).join("vao");
        let nacs: Vec<String> = u.get("duong").map_or("", String::as_str).split(['/', '\\']).filter(|s| !s.is_empty()).map(nac).collect();
        let f = nacs[nacs.len().saturating_sub(8)..].iter().fold(vao.clone(), |p, n| p.join(n));
        if f == vao || !f.starts_with(&vao) || f.components().any(|c| c == Component::ParentDir) { return loi(400, "Tên tệp không hợp lệ"); }
        if let Some(d) = f.parent() { std::fs::create_dir_all(d)?; }
        Ok(f)
    }
    pub fn bat_dau(&self, u: &Tham) -> Kq<Value> {
        let id = so(u, "id");
        let c: Vec<String> = std::fs::read_dir(self.0.tam.join(id.to_string()).join("vao")).into_iter().flatten().flatten().map(|e| e.path().display().to_string()).collect();
        self.voi(id, |v| {
            if v.trang != "gui" { return loi(409, "Việc này đã bắt đầu hoặc đã huỷ"); }
            if c.is_empty() { return loi(409, "Chưa nhận được tệp nào"); }
            v.lenh.extend(c); v.trang = "cho"; v.chu = "Đang chờ lượt".into();
            Ok(())
        })?;
        self.0.chay_hang();
        Ok(json!({}))
    }
    /// Đọc một tài liệu vừa đổi xong thành MP3 bằng giọng VieNeu trên máy tính.
    pub fn doc(&self, u: &Tham) -> Kq<Value> {
        let muc = so(u, "muc") as usize;
        let (goc, noi, r) = self.voi(so(u, "id"), |v| Ok((v.goc.clone(), v.noi.clone(), v.muc.get(muc).and_then(|m| m["ra"][0][0].as_str().map(String::from)))))?;
        let f = r.map(|r| goc.join(r.replace('/', "\\"))).filter(|f| f.exists() && f.extension().is_some_and(|e| ["txt", "epub", "docx"].iter().any(|x| e.eq_ignore_ascii_case(x))));
        let Some(f) = f else { return loi(409, "Tài liệu này không đọc thành tiếng được") };
        if khoa(&self.0.h).viec.iter().any(|v| v.doc.as_ref() == Some(&f) && ["cho", "dang"].contains(&v.trang)) { return loi(409, "Đang đọc tài liệu này rồi"); }
        let lenh = vec![self.0.pack.join("sach_noi.py").display().to_string(), f.display().to_string(), "--ra".into(), goc.join("Nghe").join("SachNoi").display().to_string()];
        let id = self.them(Viec { id: 0, ten: format!("Đọc “{}” giọng Hải Đăng", f.file_stem().unwrap_or_default().to_string_lossy()), co: 0, noi, goc, doc: Some(f), trang: "cho", chu: "Đang chờ lượt".into(), phan: 0., muc: vec![], loi: vec![], luc: bay_gio(), lenh, pid: None, kieu: "", kq: Value::Null, cat: None });
        self.0.chay_hang();
        Ok(json!({ "id": id }))
    }
    pub fn huy(&self, u: &Tham) -> Kq<Value> {
        let id = so(u, "id");
        let pid = self.voi(id, |v| { if !CHAY.contains(&v.trang) { return Ok(None); } let r = Some((v.trang == "dang", v.pid)); v.trang = "huy"; v.chu = "Đã huỷ".into(); Ok(r) })?;
        match pid { Some((_, Some(p))) => giet(p), Some((false, None)) => self.0.don_tam(id), _ => {} }
        Ok(json!({}))
    }
    pub fn don(&self) -> Kq<Value> { khoa(&self.0.h).viec.retain(|v| CHAY.contains(&v.trang) || v.kieu == "xet"); Ok(json!({})) }
    pub fn mo(&self, u: &Tham, the_nhanh: &Path) -> Kq<Value> {
        let g = if u.contains_key("id") {
            self.voi(so(u, "id"), |v| Ok(if let Some(c) = &v.cat { c.clone() } else { match v.muc.first().and_then(|m| m["ra"][0][0].as_str()) { Some(r) => { let f = v.goc.join(r.replace('/', "\\")); f.parent().map_or(f.clone(), Path::to_path_buf) } None => v.goc.clone() } }))?
        } else { let g = self.noi_nhan(u.get("noi").map_or("", String::as_str), the_nhanh)?; std::fs::create_dir_all(&g)?; g };
        if !g.exists() { return loi(404, "Không còn thư mục này"); }
        mo_thu_muc(&g);
        Ok(json!({}))
    }
    pub fn ban(&self) -> bool { khoa(&self.0.h).viec.iter().any(|v| CHAY.contains(&v.trang)) }
    pub fn tat(&self) { for v in &mut khoa(&self.0.h).viec { if CHAY.contains(&v.trang) { v.trang = "huy"; if let Some(p) = v.pid { giet(p); } } } }
}
