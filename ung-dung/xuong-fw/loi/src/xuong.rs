//! Trạng thái của xưởng: thư viện firmware, hàng kiểm định, máy ảo đang mở, việc đang làm với máy thật.
//! Dùng chung thư mục 2_process/xuong với Xưởng cũ (../xuong): mã của mỗi bản tính y hệt nên kết quả kiểm định cũ vẫn dùng được.
use crate::ao::AoNhanh;
use crate::may::{self, Bao, Flash, MayGia, MayThat};
use crate::nhan_dang::{BANG, BOOT, CO_FLASH, KetQua, Nen, nhan_dang, sha256};
use serde_json::{Map, Value, json};
use std::collections::{HashMap, HashSet, VecDeque};
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard};

/// Lỗi trả về trang: mã HTTP và câu nói cho người dùng.
pub struct Loi(pub u16, pub String);
pub fn loi<T>(ma: u16, s: impl Into<String>) -> Result<T, Loi> { Err(Loi(ma, s.into())) }
impl From<std::io::Error> for Loi { fn from(e: std::io::Error) -> Self { Loi(500, e.to_string()) } }
pub type Kq<T> = Result<T, Loi>;

pub fn khoa<T>(m: &Mutex<T>) -> MutexGuard<'_, T> { m.lock().unwrap_or_else(|e| e.into_inner()) }

pub const PHEP_THU: [(&str, &str); 11] = [
    ("khoi_dong", "Khởi động và lên màn hình"), ("cham_loan", "Chạm, vuốt liên tục khắp màn"), ("phim", "Các phím bấm"), ("khong_the", "Không có thẻ nhớ"),
    ("the_hong", "Thẻ nhớ bị hỏng"), ("rut_dien", "Mất điện đột ngột rồi bật lại"), ("hong_cam_ung", "Hỏng cảm ứng"), ("hong_do_pin", "Hỏng chip đo pin"),
    ("hong_nguon_man", "Hỏng nguồn màn hình"), ("dong_ho", "Đồng hồ trả lời chập chờn"), ("pin_can", "Pin cạn, không cắm sạc"),
];

/// Tên tệp thử lúc cất có tám số mã ở đầu để không đè nhau; khi hiện thì bỏ đi.
fn bo_ma(n: &str) -> &str { if n.len() > 9 && n.as_bytes()[8] == b'_' && n.as_bytes()[..8].iter().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(c)) { &n[9..] } else { n } }

#[derive(Clone)]
pub struct Muc { pub id: String, pub loai: &'static str, pub ten: String, pub nhanh: Option<PathBuf>, pub tep: PathBuf, pub ghi_chu: Option<String>, pub luc: f64 }

#[derive(Default)]
struct Kiem { dang: HashMap<String, Value>, hang: VecDeque<(String, &'static str)>, chay: HashSet<(String, &'static str)> }

pub struct Viec { pub lenh: String, pub ten: &'static str, pub dong: Vec<String>, pub xong: bool, pub ma: Option<i32>, pub phan: Option<f64>, pub ghi: bool, pub luc: i64 }
#[derive(Default)]
pub struct MayCam { pub cong: Vec<may::Cong>, pub loi_cong: Option<&'static str>, pub may: Option<Value>, pub viec: Option<Viec> }

pub struct AoMo { pub id: String, pub ten: String, pub nhanh: Option<Arc<AoNhanh>> }

pub struct Xuong {
    pub goc: PathBuf, pub lam: PathBuf, pub gia: Option<PathBuf>, pub ma: String, pub phien: String,
    nho: Mutex<HashMap<String, Arc<KetQua>>>, nho_bam: Mutex<HashMap<String, String>>, nho_cau: Mutex<HashMap<String, bool>>,
    kiem: Mutex<Kiem>, lam_the: Mutex<()>, pub kiem_lua: Mutex<HashMap<String, Value>>, pub lam_lua: tokio::sync::Mutex<()>, pub cam: Mutex<MayCam>, pub ao: tokio::sync::Mutex<Option<AoMo>>,
    pub doi: crate::doi::Doi,
}

pub fn ngau_nhien(n: usize) -> String {
    // Mã phiên chỉ cần đoán không ra: trộn hạt ngẫu nhiên của hệ thống mà bộ băm chuẩn đã lấy.
    use std::hash::{BuildHasher, Hasher};
    let mut s = String::new();
    while s.len() < n { let mut h = std::collections::hash_map::RandomState::new().build_hasher(); h.write_usize(s.len()); s += &format!("{:016x}", h.finish()); }
    sha256(s.as_bytes())[..n.min(64)].to_string()
}
pub fn doc_json(f: &Path) -> Option<Value> { serde_json::from_slice(&std::fs::read(f).ok()?).ok() }
fn ds(d: &Path) -> Vec<String> { let mut v: Vec<String> = std::fs::read_dir(d).into_iter().flatten().flatten().map(|e| e.file_name().to_string_lossy().into_owned()).collect(); v.sort(); v }
pub fn bay_gio() -> i64 { chrono::Local::now().timestamp_millis() }
/// Giờ sửa tệp theo mili giây, tính như Node để mã của mỗi bản trùng với Xưởng cũ.
pub fn mtime_ms(m: &std::fs::Metadata) -> f64 {
    m.modified().ok().and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map_or(0., |d| d.as_secs() as f64 * 1000. + d.subsec_nanos() as f64 / 1e6)
}
/// Chép simulator kèm các tệp thư viện của nó.
pub fn chep_simulator(exe: &Path, d: &Path) -> std::io::Result<()> {
    let goc = exe.parent().unwrap_or(Path::new("."));
    std::fs::create_dir_all(d)?;
    for f in ds(goc).into_iter().filter(|f| f == "program.exe" || f.to_lowercase().ends_with(".dll")) { std::fs::copy(goc.join(&f), d.join(&f))?; }
    // EDT-OS cất trước 26/12/2026 thiếu hai thư viện mà SDL2.dll gọi lúc chạy: mượn của bản khác trong thư viện.
    if d.join("SDL2.dll").exists() {
        let kho = goc.ancestors().nth(2).unwrap_or(goc);
        for t in ["SDL3.dll", "libiconv-2.dll"] {
            if d.join(t).exists() { continue; }
            if let Some(f) = ds(kho).into_iter().map(|n| kho.join(n).join("simulator").join(t)).find(|f| f.exists()) { std::fs::copy(f, d.join(t))?; }
        }
    }
    Ok(())
}
/// Một cách viết duy nhất cho một thư mục: đường đầy đủ, dấu `\`, chữ ổ đĩa viết hoa.
pub fn chuan_duong(p: &Path) -> PathBuf {
    let s = std::path::absolute(p).unwrap_or_else(|_| p.into()).to_string_lossy().trim_end_matches('\\').to_string();
    match s.as_bytes() { [o, b':'] => format!("{}:\\", o.to_ascii_uppercase() as char).into(), [o, b':', ..] => format!("{}{}", o.to_ascii_uppercase() as char, &s[1..]).into(), _ => s.into() }
}
pub fn la_id(s: &str) -> bool { s.len() == 16 && s.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c)) }

/// Tên nhóm trong _Delete: tệp lẻ, và cả một bản tốt.
const THUNG: [&str; 2] = ["firmware_ngoai", "ban_tot_cu"];

impl Xuong {
    /// Bản cài sẵn mang theo EDT-OS và thẻ mẫu trong thư mục `kem_theo` cạnh tệp chạy: chép vào thư mục dữ liệu khi ở đó chưa có bản mới bằng.
    pub fn nhan_kem_theo(goc: &Path, kem: &Path) -> std::io::Result<()> {
        fn chep(tu: &Path, den: &Path) -> std::io::Result<()> {
            std::fs::create_dir_all(den)?;
            for e in std::fs::read_dir(tu)?.flatten() { let q = den.join(e.file_name()); if e.file_type()?.is_dir() { chep(&e.path(), &q)?; } else if !q.exists() { std::fs::copy(e.path(), q)?; } }
            Ok(())
        }
        let ban = goc.join(r"3_output\ban_tot");
        let co = ds(&ban).iter().filter_map(|x| x.parse::<u32>().ok()).max().unwrap_or(0);
        for n in ds(&kem.join("ban_tot")) { if n.parse::<u32>().is_ok_and(|n| n >= co) {
            if ban.join(&n).is_dir() { chep(&kem.join("ban_tot").join(&n), &ban.join(&n))?; continue; }      // cùng bản: chỉ bù tệp còn thiếu
            let tam = ban.join(format!("_dang_chep_{n}"));
            let _ = std::fs::remove_dir_all(&tam);
            chep(&kem.join("ban_tot").join(&n), &tam)?;
            std::fs::rename(tam, ban.join(n))?;
        } }
        if kem.join("the_mau").is_dir() { chep(&kem.join("the_mau"), &goc.join(r"2_process\kg_the"))?; }
        Ok(())
    }
    pub fn moi(goc: PathBuf, gia: Option<PathBuf>) -> std::io::Result<Self> {
        // Mã của từng bản tính từ đường dẫn: E:/x, e:\x và E:\x phải ra cùng một mã, nếu không kết quả đã có bị coi là của bản lạ và bị dọn.
        let goc = chuan_duong(&goc);
        let lam = goc.join(r"2_process\xuong");
        for d in [goc.join(r"1_input\firmware_ngoai"), goc.join(r"1_input\sao_luu_may"), lam.clone()] { std::fs::create_dir_all(d)?; }
        Ok(Self { doi: crate::doi::Doi::moi(&goc, &lam), goc, lam, gia, ma: ngau_nhien(36), phien: ngau_nhien(12), nho: Default::default(), nho_bam: Default::default(), nho_cau: Default::default(), kiem: Default::default(), lam_the: Default::default(), kiem_lua: Default::default(), lam_lua: Default::default(), cam: Default::default(), ao: Default::default() })
    }
    pub fn ngoai(&self) -> PathBuf { self.goc.join(r"1_input\firmware_ngoai") }
    pub fn noi_sao(&self) -> PathBuf { self.goc.join(r"1_input\sao_luu_may") }
    pub fn the_nhanh(&self) -> PathBuf { self.goc.join(r"2_process\the_kg") }
    pub fn the_chip(&self) -> PathBuf { self.lam.join("the_may_ao.img") }

    /// Kết quả của tệp không còn trong thư viện (đã dựng lại hoặc đã bỏ) thì dọn, mỗi mục nặng 16 MB.
    pub fn don(&self) {
        let con: HashSet<String> = self.nguon().into_iter().map(|x| x.id).collect();
        for d in ds(&self.lam) { if la_id(&d) && !con.contains(&d) { let _ = std::fs::remove_dir_all(self.lam.join(d)); } }
    }

    // ---------------------------------------------------------------- thư viện
    /// Mã băm của một tệp, chỉ đọc lại khi tệp đổi.
    fn bam_nhanh(&self, f: &Path) -> Option<String> {
        let m = std::fs::metadata(f).ok()?;
        let k = format!("{}{}{}", f.display(), mtime_ms(&m), m.len());
        if let Some(b) = khoa(&self.nho_bam).get(&k) { return Some(b.clone()); }
        let b = sha256(&std::fs::read(f).ok()?);
        khoa(&self.nho_bam).insert(k, b.clone());
        Some(b)
    }
    /// Simulator có cầu nối thì chạy được trong vỏ máy; bản cất trước khi có cầu nối thì không.
    fn co_cau(&self, exe: PathBuf) -> Option<PathBuf> { self.co_chuoi(&exe, b"CROSSPOINT_SIM_BRIDGE").then_some(exe) }
    /// Tệp chạy có chứa chuỗi này không; nhớ theo tệp nên chỉ đọc một lần.
    pub fn co_chuoi(&self, exe: &Path, c: &[u8]) -> bool {
        let Ok(m) = std::fs::metadata(exe) else { return false };
        let k = format!("{}{}{}{}", exe.display(), mtime_ms(&m), m.len(), String::from_utf8_lossy(c));
        if let Some(r) = khoa(&self.nho_cau).get(&k) { return *r; }
        let r = std::fs::read(exe).is_ok_and(|b| b.windows(c.len()).any(|w| w == c));
        khoa(&self.nho_cau).insert(k, r);
        r
    }
    pub fn nguon(&self) -> Vec<Muc> {
        let ban = self.goc.join(r"3_output\ban_tot");
        let dang = self.goc.join(r".source\crosspoint\.pio\build\kg_may");
        let sim = self.goc.join(r".source\crosspoint\.pio\build\kg_sim\program.exe");
        let sim_ban = |n: &str| ban.join(n).join(r"simulator\program.exe");
        let moi = |loai, ten: String, tep: PathBuf| Muc { id: String::new(), loai, ten, nhanh: None, tep, ghi_chu: None, luc: 0. };
        let mut r = vec![];
        let mut cac: Vec<u32> = ds(&ban).iter().filter_map(|x| x.parse().ok()).collect();
        cac.sort_by(|a, b| b.cmp(a));
        if let Some(b) = self.bam_nhanh(&dang.join("firmware.bin")) {
            let da_cat = cac.iter().any(|n| { let n = n.to_string(); self.bam_nhanh(&ban.join(&n).join(r"firmware\firmware.bin")).as_ref() == Some(&b) && (self.co_cau(sim.clone()).is_none() || self.bam_nhanh(&sim_ban(&n)) == self.bam_nhanh(&sim)) });
            if !da_cat { r.push(Muc { nhanh: self.co_cau(sim), ghi_chu: Some("Lần dựng gần nhất từ mã nguồn".into()), ..moi("cua_toi", "Bản đang làm".into(), dang) }); }
        }
        for n in cac {
            let n = n.to_string();
            let g = doc_json(&ban.join(&n).join("thong_tin.json")).and_then(|t| t["ghi_chu"].as_str().map(String::from));
            r.push(Muc { nhanh: self.co_cau(sim_ban(&n)), ghi_chu: g, ..moi("cua_toi", format!("Bản tốt {n}"), ban.join(&n).join("firmware")) });
        }
        let sao = self.noi_sao();
        for n in ds(&sao).into_iter().rev() {
            let f = sao.join(&n).join("flash_16MB.bin");
            if !f.exists() || n.starts_with('.') { continue; }
            let c = n.as_bytes();
            let ten = if n.len() >= 13 && n.is_ascii() && c[8] == b'_' { format!("{}:{} ngày {}/{}/{}", &n[9..11], &n[11..13], &n[6..8], &n[4..6], &n[..4]) } else { n.clone() };
            r.push(moi("sao_luu", format!("Sao lưu {ten}"), f));
        }
        for noi in self.cac_noi_thu() { for n in ds(&noi) {
            let t = n.to_lowercase();
            if !(t.ends_with(".bin") || t.ends_with(".zip")) { continue; }
            let ten = bo_ma(&n).to_string();
            r.push(moi("tai_ve", ten, noi.join(n)));
        } }
        r.retain_mut(|x| {
            let Ok(m) = std::fs::metadata(if x.loai == "cua_toi" { x.tep.join("firmware.bin") } else { x.tep.clone() }) else { return false };
            x.luc = mtime_ms(&m);
            x.id = sha256(format!("{}{}{}", x.tep.display(), x.luc, m.len()).as_bytes())[..16].to_string();
            true
        });
        r
    }
    pub fn tim(&self, id: &str) -> Kq<Muc> { self.nguon().into_iter().find(|x| x.id == id).ok_or(Loi(404, "Không còn firmware này trong thư viện".into())) }

    /// Ghép bốn tệp firmware thành ảnh flash 16 MB; thiếu phần khởi động thì mượn của bản tốt 1.
    fn ghep_flash(&self, dir: &Path) -> std::io::Result<Vec<u8>> {
        let mut f = vec![0xff; CO_FLASH];
        for (ten, o) in [("bootloader.bin", BOOT), ("partitions.bin", BANG), ("boot_app0.bin", 0xe000), ("firmware.bin", 0x10000)] {
            let t = dir.join(ten);
            let b = std::fs::read(if t.exists() { t } else { self.goc.join(r"3_output\ban_tot\1\firmware").join(ten) })?;
            if o + b.len() > CO_FLASH { return Err(std::io::Error::other(format!("{ten} quá lớn"))); }
            f[o..o + b.len()].copy_from_slice(&b);
        }
        Ok(f)
    }
    pub fn flash_cua(&self, id: &str) -> PathBuf { self.lam.join(id).join("flash.bin") }
    /// Nhận dạng một mục và cất ảnh 16 MB sẽ dùng chung cho máy ảo, kiểm định và nạp.
    pub fn nhan(&self, x: &Muc) -> Kq<Arc<KetQua>> {
        if let Some(k) = khoa(&self.nho).get(&x.id) { return Ok(k.clone()); }
        let f = self.lam.join(&x.id).join("nhan_dang.json");
        let co = std::fs::read(&f).ok().and_then(|b| serde_json::from_slice::<KetQua>(&b).ok()).filter(|k| k.bam_flash.is_none() || self.flash_cua(&x.id).exists());
        let k = if let Some(k) = co { k } else {
            let mut k = self.nhan_moi(x)?;
            std::fs::create_dir_all(self.lam.join(&x.id))?;
            if let Some(fl) = k.flash.take() { std::fs::write(self.flash_cua(&x.id), fl)?; }
            std::fs::write(&f, serde_json::to_vec(&k).unwrap_or_default())?;
            k
        };
        let k = Arc::new(k);
        khoa(&self.nho).insert(x.id.clone(), k.clone());
        Ok(k)
    }
    /// Nhận dạng từ tệp gốc, không dùng và không cất kết quả đã nhớ.
    pub fn nhan_moi(&self, x: &Muc) -> Kq<KetQua> {
            let b = if x.loai == "cua_toi" { self.ghep_flash(&x.tep)? } else { std::fs::read(&x.tep)? };
            let mut nen: Vec<(bool, Nen)> = vec![];
            if x.loai == "tai_ve" {
                for y in self.nguon() {
                    let t = y.ten.to_lowercase();
                    if y.id == x.id || (y.loai == "tai_ve" && (t.contains("ota") || t.contains("update"))) { continue; }
                    // Tệp tải về chỉ làm nền khi đã nhận dạng xong từ trước, để hai tệp không gọi nhau vòng tròn.
                    let q = if y.loai == "tai_ve" { std::fs::read(self.lam.join(&y.id).join("nhan_dang.json")).ok().and_then(|b| serde_json::from_slice::<KetQua>(&b).ok()).map(Arc::new) } else { self.nhan(&y).ok() };
                    let Some(q) = q.filter(|q| q.bam_flash.is_some() && q.ghep_nen.is_none()) else { continue };
                    let p = self.flash_cua(&y.id);
                    nen.push((y.loai != "cua_toi", Nen { ten: y.ten, du_an: q.ung.as_ref().map(|u| u.du_an.clone()), doc: Box::new(move || std::fs::read(&p).ok()) }));
                }
            }
            nen.sort_by_key(|n| n.0);
            Ok(nhan_dang(&x.ten, &b, &nen.into_iter().map(|n| n.1).collect::<Vec<_>>()))
    }
    pub fn thu_vien(&self) -> Value {
        self.nguon().iter().map(|x| {
            let k = self.nhan(x).unwrap_or_else(|e| Arc::new(KetQua { loi: vec![e.1], ..Default::default() }));
            let q = self.ket_qua(&x.id);
            let da = q.as_ref().map(|q| json!([q["muc"].as_object().map_or(0, Map::len), PHEP_THU.len()]));
            json!({ "id": x.id, "daKiem": da, "loai": x.loai, "ten": x.ten, "ghiChu": x.ghi_chu, "luc": x.luc, "nhanh": x.nhanh.is_some(), "chan": !k.loi.is_empty(),
                "duAn": k.ung.as_ref().map(|u| &u.du_an), "phienBan": k.ung.as_ref().map(|u| &u.phien_ban), "soNgan": k.so_ngan,
                "ket": q.filter(|q| q["cu"] == false).map(|q| q["ket"].clone()), "dangKiem": khoa(&self.kiem).dang.contains_key(&x.id) })
        }).collect()
    }
    pub fn mot_ban(&self, id: &str) -> Kq<Value> {
        let x = self.tim(id)?;
        Ok(json!({ "id": x.id, "loai": x.loai, "ten": x.ten, "ghiChu": x.ghi_chu, "luc": x.luc, "nhanh": x.nhanh.is_some(), "nhan": *self.nhan(&x)?, "kiem": self.ket_qua(id) }))
    }
    pub fn them(&self, ten: &str, b: &[u8]) -> Kq<Value> {
        let ten: String = ten.rsplit(['/', '\\']).next().unwrap_or("firmware.bin").chars().map(|c| if c.is_alphanumeric() || "._+ -".contains(c) { c } else { '_' }).collect();
        let ten: String = ten.chars().skip(ten.chars().count().saturating_sub(90)).collect();
        let t = ten.to_lowercase();
        if t.ends_with(".lua") { return self.them_lua(&ten, b); }
        if !(t.ends_with(".bin") || t.ends_with(".zip")) { return loi(400, "Chỉ nhận tệp .bin, .zip hoặc .lua"); }
        let f = self.noi_thu().join(format!("{}_{ten}", &sha256(b)[..8]));
        if !f.exists() { std::fs::write(&f, b)?; }
        self.nguon().into_iter().find(|x| x.tep == f).map(|x| json!({ "id": x.id })).ok_or(Loi(500, "Không cất được tệp".into()))
    }
    pub fn bo(&self, id: &str) -> Kq<Value> {
        let x = self.tim(id)?;
        if khoa(&self.kiem).dang.contains_key(&x.id) { return loi(409, "Bản này đang kiểm thử, chờ xong đã"); }
        let den = match (x.loai, x.ten.strip_prefix("Bản tốt ").and_then(|n| n.parse::<u32>().ok())) {
            ("tai_ve", _) => self.vao_delete(&x.tep)?,
            ("cua_toi", Some(n)) => {
                let ban = self.goc.join(r"3_output\ban_tot");
                // Bản mới nhất giữ lại: số của bản sau tính từ nó.
                if ds(&ban).iter().filter_map(|x| x.parse::<u32>().ok()).max() == Some(n) { return loi(409, "Đây là bản mới nhất, luôn được giữ lại"); }
                self.vao_delete(&ban.join(n.to_string()))?
            }
            ("cua_toi", None) => return loi(409, "Bản đang làm không bỏ ở đây được"),
            _ => return loi(409, "Bản sao lưu là đường quay về của máy, ứng dụng không xoá"),
        };
        // Kết quả kiểm thử giữ lại cho trường hợp lấy lại; lần mở sau, bản nào không còn thì kết quả tự được dọn.
        Ok(json!({ "muc": self.ten_muc(&den) }))
    }
    /// Bỏ một tệp là dời vào _Delete kèm ghi chỗ cũ, không xoá hẳn.
    pub fn vao_delete(&self, tep: &Path) -> Kq<PathBuf> {
        let nhom = if tep.is_dir() { THUNG[1] } else { THUNG[0] };
        let d = self.goc.join("_Delete").join(format!("{}_{nhom}", chrono::Local::now().format("%Y-%m-%d")));
        std::fs::create_dir_all(&d)?;
        let ten = tep.file_name().unwrap_or_default();
        let den = d.join(ten);
        let den = if den.exists() { d.join(format!("{}_{}", chrono::Local::now().format("%H%M%S"), ten.display())) } else { den };
        crate::thu::doi_cho(tep, &den)?;
        use std::io::Write;
        writeln!(std::fs::OpenOptions::new().create(true).append(true).open(d.join("_nguon.txt"))?, "{} <- {}", den.file_name().unwrap_or_default().display(), tep.display())?;
        Ok(den)
    }
    fn ten_muc(&self, den: &Path) -> String { den.strip_prefix(self.goc.join("_Delete")).unwrap_or(den).display().to_string().replace('\\', "/") }
    /// Từng thứ đã bỏ, kèm chỗ cũ ghi trong _nguon.txt. Mục không rõ chỗ cũ thì không có trong danh sách.
    fn muc_thung(&self) -> Vec<(PathBuf, PathBuf)> {
        let mut r = vec![];
        for d in self.cac_thung() {
            let nguon = std::fs::read_to_string(d.join("_nguon.txt")).unwrap_or_default();
            for (ten, cu) in nguon.lines().filter_map(|l| l.split_once(" <- ")) {
                let (f, cu) = (d.join(ten), PathBuf::from(cu.trim()));
                if !ten.contains(['/', '\\']) && ten != ".." && f.exists() && cu.is_absolute() && !r.iter().any(|(a, _)| *a == f) { r.push((f, cu)); }
            }
        }
        r
    }
    pub fn ds_thung(&self) -> Value {
        let mut v = self.muc_thung();
        v.reverse();
        let mut t = self.thung();
        t["ds"] = v.iter().map(|(f, cu)| {
            let ten = cu.file_name().unwrap_or_default().to_string_lossy().to_string();
            let ban = f.is_dir().then(|| doc_json(&f.join("thong_tin.json")).and_then(|t| t["ghi_chu"].as_str().map(String::from)));
            json!({ "muc": self.ten_muc(f), "ten": if ban.is_some() { format!("Bản tốt {ten}") } else { bo_ma(&ten).to_string() }, "ghiChu": ban.flatten(), "ngay": f.parent().and_then(|p| p.file_name()).map(|n| n.to_string_lossy()[..10].to_string()) })
        }).collect();
        t
    }
    /// Lấy lại một thứ đã bỏ về đúng chỗ cũ. Chỉ nhận mục có trong danh sách và chỗ cũ là nơi ứng dụng vẫn cất.
    pub fn tra_thung(&self, muc: &str) -> Kq<Value> {
        let Some((f, cu)) = self.muc_thung().into_iter().find(|(f, _)| self.ten_muc(f) == muc) else { return loi(404, "Không còn mục này trong _Delete") };
        let ban = self.goc.join(r"3_output\ban_tot");
        let den = if f.is_dir() { if cu.parent() != Some(ban.as_path()) { return loi(409, "Không rõ chỗ cũ của bản này"); } cu } else {
            let ten = cu.file_name().unwrap_or_default().to_owned();
            if cu.parent().is_some_and(|p| self.cac_noi_thu().iter().any(|n| n == p)) { cu } else { self.noi_thu().join(ten) }
        };
        if den.exists() { return loi(409, "Chỗ cũ đã có tệp trùng tên"); }
        crate::thu::doi_cho(&f, &den)?;
        let d = f.parent().unwrap_or(&f);
        let ten = f.file_name().unwrap_or_default().to_string_lossy().to_string();
        let ghi = d.join("_nguon.txt");
        let con: String = std::fs::read_to_string(&ghi)?.lines().filter(|l| l.split_once(" <- ").is_none_or(|(t, _)| t != ten)).map(|l| format!("{l}\n")).collect();
        std::fs::write(&ghi, con)?;
        if ds(d).iter().all(|n| n == "_nguon.txt") { std::fs::remove_dir_all(d)?; }
        let tep = if den.is_dir() { den.join("firmware") } else { den };
        Ok(json!({ "id": self.nguon().into_iter().find(|x| x.tep == tep).map(|x| x.id) }))
    }
    /// Các thư mục do chính ứng dụng dời vào _Delete; thứ khác trong đó không bao giờ bị đụng tới.
    fn cac_thung(&self) -> Vec<PathBuf> {
        let g = self.goc.join("_Delete");
        ds(&g).into_iter().filter(|n| n.is_ascii() && n.len() > 11 && n.as_bytes()[..10].iter().enumerate().all(|(i, c)| if i == 4 || i == 7 { *c == b'-' } else { c.is_ascii_digit() }) && n.as_bytes()[10] == b'_' && THUNG.contains(&&n[11..])).map(|n| g.join(n)).collect()
    }
    /// Dung lượng những thứ đã bỏ mà chưa xoá hẳn.
    pub fn thung(&self) -> Value {
        fn co(d: &Path) -> u64 { std::fs::read_dir(d).into_iter().flatten().flatten().map(|e| match e.file_type() { Ok(t) if t.is_dir() => co(&e.path()), Ok(t) if t.is_file() => e.metadata().map_or(0, |m| m.len()), _ => 0 }).sum() }
        let v = self.cac_thung();
        json!({ "co": v.iter().map(|d| co(d)).sum::<u64>(), "muc": v.iter().map(|d| ds(d).into_iter().filter(|n| n != "_nguon.txt").count()).sum::<usize>() })
    }
    /// Xoá hẳn, không lấy lại được. Chỉ gọi khi người dùng đã xác nhận.
    pub fn xoa_thung(&self) -> Kq<Value> { for d in self.cac_thung() { std::fs::remove_dir_all(d)?; } Ok(self.thung()) }

    // ---------------------------------------------------------------- kiểm định: trang nhận việc, chạy chip ảo rồi nộp kết quả
    /// Bộ kiểm đổi thì mọi kết quả trước đó thành cũ.
    pub fn ban_bo_kiem(&self) -> String {
        let v: Vec<Vec<u8>> = ["xuong/kiem_dinh.mjs", "bo_mach_ao/may_ao.mjs", "bo_mach_ao/linh_kien.mjs", "bo_mach_ao/tam_nen.mjs"].iter().map(|f| crate::kem::tep_chip(&self.goc, &format!(".source/{f}")).unwrap_or_default()).collect();
        sha256(&v.join(&b','))[..12].to_string()
    }
    pub fn ket_qua(&self, id: &str) -> Option<Value> {
        let dang = khoa(&self.kiem).dang.get(id).cloned();
        let mut k = dang.or_else(|| doc_json(&self.lam.join(id).join("kiem.json")))?;
        let muc: Map<String, Value> = PHEP_THU.iter().filter_map(|(m, _)| Some((m.to_string(), k["muc"].get(m)?.clone()))).collect();
        let dem = |t: &str| muc.values().filter(|m| m["ket"] == t).count();
        let xong = muc.len() == PHEP_THU.len();
        let ket = if !xong { Value::Null } else if dem("hong") > 0 { "hong".into() } else if muc["khoi_dong"]["ket"] == "khong_ro" || dem("khong_ro") > 2 { "khong_ro".into() } else if dem("luu_y") + dem("khong_ro") > 0 { "luu_y".into() } else { "dat".into() };
        let o = k.as_object_mut()?;
        o.insert("cu".into(), (o.get("boKiem").and_then(Value::as_str) != Some(&self.ban_bo_kiem())).into());
        o.insert("muc".into(), muc.into());
        o.insert("xong".into(), xong.into());
        o.insert("tong".into(), PHEP_THU.len().into());
        o.insert("ket".into(), ket);
        Some(k)
    }
    pub fn dat_kiem(&self, id: &str) -> Kq<Value> {
        let k = self.nhan(&self.tim(id)?)?;
        if !k.loi.is_empty() { return loi(409, "Tệp này không nạp được nên không kiểm"); }
        let ban = self.ban_bo_kiem();
        let mut q = khoa(&self.kiem);
        if q.dang.contains_key(id) { return Ok(json!({})); }
        q.dang.insert(id.into(), json!({ "luc": bay_gio(), "boKiem": ban, "bamFlash": k.bam_flash, "muc": {} }));
        for (m, _) in PHEP_THU { q.hang.push_back((id.into(), m)); }
        Ok(json!({}))
    }
    /// Số phép thử chạy cùng lúc: chừa CPU và RAM cho việc khác của người dùng.
    fn toi_da(&self, chay: usize) -> usize {
        let cpu = std::thread::available_parallelism().map_or(4, |n| n.get()) / 3;
        (chay + (crate::kem::ram_trong() / 1_200_000_000) as usize).min(cpu).clamp(2, 8)
    }
    pub fn lay_viec(&self) -> Value {
        let mut q = khoa(&self.kiem);
        if q.chay.len() >= self.toi_da(q.chay.len()) { return json!({}); }
        let Some(v) = q.hang.pop_front() else { return json!({}) };
        q.chay.insert(v.clone());
        json!({ "id": v.0, "ma": v.1 })
    }
    /// Trang vừa tải lại: việc nó đang chạy dở phải làm lại từ đầu.
    pub fn tra_viec(&self) { let mut q = khoa(&self.kiem); let c: Vec<_> = q.chay.drain().collect(); q.hang.extend(c); }
    pub fn nop(&self, id: &str, ma: &str, phan: &str, b: &[u8]) -> Kq<Value> {
        let Some((ma, ten)) = PHEP_THU.iter().find(|p| p.0 == ma).copied() else { return loi(404, "Không có phép thử này") };
        let v = (id.to_string(), ma);
        if !khoa(&self.kiem).chay.contains(&v) { return loi(409, "Phép thử này không còn chờ kết quả"); }
        let d = self.lam.join(id).join("kiem");
        std::fs::create_dir_all(&d)?;
        match phan {
            "png" => std::fs::write(d.join(format!("{ma}.png")), b)?,
            "log" => std::fs::write(d.join(format!("{ma}.log")), b)?,
            _ => {
                let r = serde_json::from_slice::<Value>(b).ok().filter(|r| r["ma"] == ma && ["dat", "luu_y", "hong", "khong_ro"].iter().any(|t| r["ket"] == *t))
                    .unwrap_or_else(|| json!({ "ma": ma, "ten": ten, "ket": "khong_ro", "y": [["khong_ro", "Phép thử chạy quá lâu nên bị dừng"]], "so": {} }));
                let mut q = khoa(&self.kiem);
                q.chay.remove(&v);
                let Some(st) = q.dang.get_mut(id) else { return Ok(json!({})) };
                st["muc"][ma] = r;
                if st["muc"].as_object().is_some_and(|m| m.len() == PHEP_THU.len()) { std::fs::write(self.lam.join(id).join("kiem.json"), st.to_string())?; q.dang.remove(id); }
            }
        }
        Ok(json!({}))
    }

    // ---------------------------------------------------------------- máy ảo
    /// Thẻ của kiểu chạy nhanh là một thư mục: bù các tệp mẫu còn thiếu, không đè tệp của người dùng.
    pub fn nap_the_nhanh(&self) -> Kq<()> {
        fn chep(tu: &Path, den: &Path) -> std::io::Result<()> {
            std::fs::create_dir_all(den)?;
            for e in std::fs::read_dir(tu)?.flatten() { let q = den.join(e.file_name()); if e.file_type()?.is_dir() { chep(&e.path(), &q)?; } else if !q.exists() { std::fs::copy(e.path(), q)?; } }
            Ok(())
        }
        let mau = self.goc.join(r"2_process\kg_the");
        std::fs::create_dir_all(self.the_nhanh())?;
        if mau.is_dir() { chep(&mau, &self.the_nhanh())?; }
        Ok(())
    }
    /// Ảnh thẻ SD cho chip ảo: bản riêng của người dùng, chưa có thì chép từ thẻ mẫu.
    pub fn the_mau(&self) -> Kq<PathBuf> {
        if let Some(f) = ["the_kg.img", "the.img"].iter().map(|f| self.goc.join(r"2_process\chay_thu\may_ao").join(f)).find(|f| f.exists()) { return Ok(f); }
        let _mot = khoa(&self.lam_the);
        let f = self.lam.join("the_mau.img");
        if !f.exists() { crate::kem::tao_the(&self.goc.join(r"2_process\kg_the"), &f)?; }
        Ok(f)
    }
    pub fn the_cho_chip(&self) -> Kq<PathBuf> { if !self.the_chip().exists() { std::fs::copy(self.the_mau()?, self.the_chip())?; } Ok(self.the_chip()) }
    /// Hai kiểu: 'nhanh' chạy simulator của firmware mình, 'chip' chạy đúng tệp firmware trên chip ảo ngay trong trang.
    pub async fn mo_ao(self: &Arc<Self>, id: &str, kieu: &str) -> Kq<Value> {
        let (x, k) = { let (s, id) = (self.clone(), id.to_string()); chan(move || { let x = s.tim(&id)?; let k = s.nhan(&x)?; Ok((x, k)) }).await? };
        let nhanh = (kieu != "chip").then(|| x.nhanh.clone()).flatten();
        if nhanh.is_none() && !k.loi.is_empty() { return loi(409, k.loi[0].clone()); }
        self.tat_ao().await;
        let mut ao = self.ao.lock().await;
        let may = if let Some(exe) = nhanh {
            // Chạy bản sao để lần dựng simulator sau không bị khoá tệp.
            let s = self.clone();
            let b = chan(move || {
                s.nap_the_nhanh()?;
                let d = s.lam.join("chay_nhanh");
                chep_simulator(&exe, &d)?;
                Ok(d.join("program.exe"))
            }).await?;
            Some(AoNhanh::mo(b, self.the_nhanh()).await?)
        } else {
            let s = self.clone();
            chan(move || s.the_cho_chip()).await?;
            None
        };
        let kieu = if may.is_some() { "nhanh" } else { "chip" };
        *ao = Some(AoMo { id: id.into(), ten: x.ten.clone(), nhanh: may });
        Ok(json!({ "ten": x.ten, "kieu": kieu }))
    }
    pub async fn tat_ao(&self) { if let Some(AoMo { nhanh: Some(a), .. }) = self.ao.lock().await.take() { a.dong().await; } }

    // ---------------------------------------------------------------- máy thật
    pub fn dang_ghi(&self) -> bool { khoa(&self.cam).viec.as_ref().is_some_and(|v| !v.xong && v.ghi) }
    fn dang_ban(&self) -> bool { khoa(&self.cam).viec.as_ref().is_some_and(|v| !v.xong) }
    /// Vừa cắm thì nhận ra máy ngay bằng số sê-ri USB, không phải dừng firmware đang chạy.
    pub fn quet_cong(&self) {
        if self.dang_ban() { return; }
        let c = if self.gia.is_some() { vec![may::Cong { ten: "GIẢ".into(), ma: Some("gia".into()) }] } else { may::cong() };
        let l = if c.is_empty() { may::loi_usb() } else { None };
        { let mut k = khoa(&self.cam); k.loi_cong = l; if k.viec.as_ref().is_some_and(|v| !v.xong) || k.cong == c { return; } k.cong = c.clone(); k.may = None; }
        let [may::Cong { ma: Some(ma), .. }] = &c[..] else { return };
        let x = self.nguon().into_iter().filter(|y| y.loai == "sao_luu").find(|y| doc_json(&y.tep.with_file_name("thong_tin.json")).is_some_and(|t| t["may"] == **ma && t["sha256"].as_str() == self.bam_nhanh(&y.tep).as_deref()));
        let Some(x) = x else { return };
        let u = self.nhan(&x).ok();
        let u = u.as_ref().and_then(|k| k.ung.as_ref());
        khoa(&self.cam).may = Some(json!({ "may": ma, "sao_luu": true, "ngan": null, "nho": { "id": x.id, "ten": x.ten, "duAn": u.map(|u| &u.du_an), "phienBan": u.map(|u| &u.phien_ban) } }));
    }
    pub fn tin_may(&self) -> Value {
        let k = khoa(&self.cam);
        json!({ "cong": k.cong.iter().map(|c| &c.ten).collect::<Vec<_>>(), "loiCong": k.loi_cong, "may": k.may, "gia": self.gia.is_some(),
            "viec": k.viec.as_ref().map(|v| json!({ "lenh": v.lenh, "ten": v.ten, "dong": v.dong, "xong": v.xong, "ma": v.ma, "phan": v.phan, "ghi": v.ghi, "luc": v.luc })) })
    }
    fn ban_nap(&self, id: &str) -> Kq<Vec<u8>> {
        let (k, q) = (self.nhan(&self.tim(id)?)?, self.ket_qua(id));
        if let Some(l) = k.loi.first() { return loi(409, l.clone()); }
        let Some(q) = q.filter(|q| q["xong"] == true && q["cu"] == false && q["bamFlash"].as_str() == k.bam_flash.as_deref()) else { return loi(409, "Firmware này chưa kiểm thử xong") };
        if q["ket"] == "hong" { return loi(409, "Kiểm thử có mục hỏng nên không cho nạp"); }
        let b = std::fs::read(self.flash_cua(id))?;
        if Some(sha256(&b)) != k.bam_flash { return loi(409, "Tệp khác với bản đã kiểm thử"); }
        Ok(b)
    }
    pub fn lam_may(self: &Arc<Self>, lenh: &str, id: Option<&str>, sao: Option<&str>) -> Kq<Value> {
        let (ten, ghi) = match lenh {
            "do" => ("Đọc thông tin máy", false), "sao-luu" => ("Sao lưu", false), "nap-ngan" | "nap-anh" => ("Nạp firmware", true),
            "khoi-phuc" => ("Khôi phục", true), "ve-truoc" => ("Về bản trước", true), "chay-lai" => ("Khởi động lại máy", false), _ => return loi(400, "Không có lệnh này") };
        let cong = {
            let k = khoa(&self.cam);
            if let Some(v) = k.viec.as_ref().filter(|v| !v.xong) { return loi(409, format!("Đang {}, chờ xong đã", v.ten.to_lowercase())); }
            match &k.cong[..] { [] => return loi(409, "Chưa thấy máy trên cổng USB"), [c] => c.ten.clone(), _ => return loi(409, "Có hơn một thiết bị ESP32 đang cắm, hãy rút bớt") }
        };
        let anh = if lenh.starts_with("nap-") { Some(self.ban_nap(id.unwrap_or(""))?) } else { None };
        let tep_sao = if lenh == "khoi-phuc" { let x = self.tim(sao.unwrap_or(""))?; if x.loai != "sao_luu" { return loi(409, "Đây không phải bản sao lưu"); } Some(x.tep) } else { None };
        {
            let mut k = khoa(&self.cam);
            if k.viec.as_ref().is_some_and(|v| !v.xong) { return loi(409, "Máy đang bận, chờ xong đã"); }
            k.viec = Some(Viec { lenh: lenh.into(), ten, dong: vec![], xong: false, ma: None, phan: Some(0.), ghi, luc: bay_gio() });
        }
        let (s, lenh, them) = (self.clone(), lenh.to_string(), id.or(sao).unwrap_or("").to_string());
        std::thread::spawn(move || {
            let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| s.chay_viec(&lenh, &cong, anh.as_deref(), tep_sao.as_deref()))).unwrap_or_else(|_| Err("có lỗi bất ngờ trong ứng dụng".into()));
            let mut bao = BaoViec(&s);
            if let Err(e) = &r { bao.dong(&format!("DỪNG: {e}")); }
            let nhat_ky = {
                let mut k = khoa(&s.cam);
                match r {
                    Ok(Some(m)) => k.may = Some(m),
                    Ok(None) => if ghi && let Some(m) = &mut k.may { m["ngan"] = Value::Null; m["nho"] = Value::Null; },
                    Err(_) => {}
                }
                let Some(v) = k.viec.as_mut() else { return };
                v.ma = Some(v.dong.last().is_some_and(|d| d.starts_with("DỪNG")) as i32);
                if v.ma == Some(0) { v.phan = Some(1.); }
                v.xong = true;
                format!("{} {} {them} mã {}\n{}\n", chrono::Local::now().format("%Y-%m-%d %H:%M:%S"), v.ten, v.ma.unwrap_or(1), v.dong.iter().map(|d| format!("  {d}")).collect::<Vec<_>>().join("\n"))
            };
            use std::io::Write;
            let _ = std::fs::OpenOptions::new().create(true).append(true).open(s.lam.join("nhat_ky_may.txt")).and_then(|mut f| f.write_all(nhat_ky.as_bytes()));
        });
        Ok(json!({}))
    }
    fn chay_viec(&self, lenh: &str, cong: &str, anh: Option<&[u8]>, sao: Option<&Path>) -> Result<Option<Value>, String> {
        let mut bao = BaoViec(self);
        let noi = self.noi_sao();
        let mut m: Box<dyn Flash> = match &self.gia { Some(g) => Box::new(MayGia::mo(g)?), None => { bao.dong(&format!("Nối với máy ở cổng {cong}")); Box::new(MayThat::mo(cong)?) } };
        let m = m.as_mut();
        let ghi_sao = |m: &mut dyn Flash, t: may::TinMay, bao: &mut BaoViec| -> Result<Option<Value>, String> {
            let co = may::ban_sao_cua(&noi, m.ma()).is_some();
            if t.khoi_dong { m.khoi_dong()?; } else { bao.dong("Phần khởi động trong máy hỏng, giữ máy ở chế độ nạp để khôi phục."); }
            let mut v = serde_json::to_value(t).map_err(|e| e.to_string())?;
            v["sao_luu"] = co.into();
            Ok(Some(v))
        };
        match (lenh, anh, sao) {
            ("do", ..) => { let t = may::xem(m)?; ghi_sao(m, t, &mut bao) }
            ("sao-luu", ..) => { may::sao_luu(m, &noi, &mut bao)?; let t = may::xem(m)?; ghi_sao(m, t, &mut bao) }
            ("nap-ngan", Some(a), _) => may::nap_ngan(m, a, &mut bao).map(|()| None),
            ("nap-anh", Some(a), _) => may::nap_tron(m, a, &noi, &mut bao).map(|()| None),
            ("khoi-phuc", _, Some(t)) => may::khoi_phuc(m, t, &mut bao).map(|()| None),
            ("ve-truoc", ..) => may::ve_truoc(m, &mut bao).map(|()| None),
            ("chay-lai", ..) => may::chay_lai(m, &mut bao).map(|()| None),
            _ => Err("thiếu tệp để ghi".into()),
        }
    }
}
struct BaoViec<'a>(&'a Xuong);
impl Bao for BaoViec<'_> {
    fn dong(&mut self, s: &str) { if let Some(v) = khoa(&self.0.cam).viec.as_mut() { v.dong.push(s.into()); let n = v.dong.len().saturating_sub(60); v.dong.drain(..n); } }
    fn phan(&mut self, p: f64) { if let Some(v) = khoa(&self.0.cam).viec.as_mut() { v.phan = Some(p); } }
}

/// Chạy việc đọc đĩa, băm tệp ngoài luồng phục vụ trang.
pub async fn chan<T: Send + 'static>(f: impl FnOnce() -> Kq<T> + Send + 'static) -> Kq<T> {
    tokio::task::spawn_blocking(f).await.unwrap_or_else(|_| loi(500, "Ứng dụng gặp lỗi khi xử lý, hãy thử lại"))
}
