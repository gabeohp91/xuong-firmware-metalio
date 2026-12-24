//! Nhận dạng một tệp firmware lấy ở bất kỳ đâu và ghép nó thành đúng 16 MB sẽ nằm trong máy.
//! Nhận: ảnh đầy đủ (.bin từ địa chỉ 0 hoặc 0x2000), bản sao lưu 16 MB, tệp chỉ có phần ứng dụng, gói .zip nhiều mảnh.
//! Chuyển từ ../xuong/nhan_dang.mjs, giữ nguyên tên trường và câu chữ để đối chiếu được hai bản.
use md5::Digest as _;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::io::Read;

pub const CO_FLASH: usize = 16 << 20;
pub const BOOT: usize = 0x2000;
pub const BANG: usize = 0x8000;
pub const CHIP_DUNG: u16 = 32;

fn ten_chip(c: u16) -> String {
    match c {
        0 => "ESP32", 2 => "ESP32-S2", 5 => "ESP32-C3", 9 => "ESP32-S3", 12 => "ESP32-C2", 13 => "ESP32-C6",
        16 => "ESP32-H2", 18 => "ESP32-P4", 23 => "ESP32-C5", 32 => "ESP32-S31", _ => return format!("mã {c}"),
    }.into()
}
fn u16l(b: &[u8], o: usize) -> u16 { u16::from_le_bytes([b[o], b[o + 1]]) }
pub fn u32l(b: &[u8], o: usize) -> u32 { u32::from_le_bytes([b[o], b[o + 1], b[o + 2], b[o + 3]]) }
/// Chuỗi C trong ảnh chương trình; bỏ ký tự lạ.
fn chu(b: &[u8], o: usize, n: usize) -> String {
    let s = &b[o.min(b.len())..(o + n).min(b.len())];
    let s = &s[..s.iter().position(|c| *c == 0).unwrap_or(s.len())];
    String::from_utf8_lossy(s).chars().filter(|c| (' '..='~').contains(c) || ('À'..='ỹ').contains(c)).collect()
}
pub fn sha256(b: &[u8]) -> String { sha2::Sha256::digest(b).iter().map(|x| format!("{x:02x}")).collect() }

/// Một ảnh chương trình ESP: phần khởi động hoặc ứng dụng.
#[derive(Debug, Clone, Default, Serialize, Deserialize, PartialEq)]
#[serde(rename_all = "camelCase", default)]
pub struct Anh {
    #[serde(skip_serializing_if = "Option::is_none")] pub chip: Option<u16>,
    #[serde(skip_serializing_if = "Option::is_none")] pub co: Option<usize>,
    pub tong_dung: bool,
    pub co_bam: bool,
    #[serde(skip_serializing_if = "Option::is_none")] pub bam_dung: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")] pub hong: Option<String>,
    pub ung_dung: bool,
    pub phien_ban: String,
    pub du_an: String,
    pub luc: String,
    pub idf: String,
    #[serde(skip_serializing_if = "Option::is_none")] pub ngan: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")] pub dc: Option<usize>,
    #[serde(skip_serializing_if = "Option::is_none")] pub con_trong: Option<i64>,
}

/// Đọc một ảnh chương trình bắt đầu ở `o`; None nếu không phải.
pub fn doc_anh(b: &[u8], o: usize) -> Option<Anh> {
    if b.len() < o + 32 || b[o] != 0xe9 { return None; }
    let n = b[o + 1];
    if n == 0 || n > 16 { return None; }
    let cut = |chip| Some(Anh { hong: Some("tệp bị cụt".into()), chip, ..Default::default() });
    let (mut p, mut x) = (o + 24, 0xefu8);
    for _ in 0..n {
        if p + 8 > b.len() { return cut(None); }
        let l = u32l(b, p + 4) as usize;
        p += 8;
        if l > CO_FLASH || p + l > b.len() { return cut(Some(u16l(b, o + 12))); }
        x = b[p..p + l].iter().fold(x, |a, c| a ^ c);
        p += l;
    }
    p = o + ((p - o + 16) & !15); // ô kiểm tổng nằm ở byte cuối của khối 16
    let mut r = Anh { chip: Some(u16l(b, o + 12)), co: Some(p - o), tong_dung: b.get(p - 1) == Some(&x), co_bam: b[o + 23] == 1, ..Default::default() };
    if r.co_bam {
        r.bam_dung = Some(p + 32 <= b.len() && sha2::Sha256::digest(&b[o..p])[..] == b[p..p + 32]);
        r.co = Some(p - o + 32);
    }
    if !r.tong_dung || r.bam_dung == Some(false) { r.hong = Some("sai mã kiểm: tệp tải thiếu hoặc bị sửa".into()); }
    if b.len() >= o + 176 && u32l(b, o + 32) == 0xabcd_5432 {
        r.ung_dung = true;
        r.phien_ban = chu(b, o + 48, 32);
        r.du_an = chu(b, o + 80, 32);
        r.luc = format!("{} {}", chu(b, o + 128, 16), chu(b, o + 112, 16)).trim().into();
        r.idf = chu(b, o + 144, 32);
    }
    Some(r)
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(rename_all = "camelCase")]
pub struct PhanVung { pub loai: u8, pub phu: u8, pub dc: usize, pub co: usize, pub ten: String, pub ma_hoa: bool }
impl PhanVung {
    fn la_ngan(&self) -> bool { self.loai == 0 && (self.phu == 0 || (0x10..0x20).contains(&self.phu)) }
    pub fn la_ngan_ota(&self) -> bool { self.loai == 0 && (0x10..0x20).contains(&self.phu) }
    pub fn la_otadata(&self) -> bool { self.loai == 1 && self.phu == 0 }
}
pub struct Bang { pub ds: Vec<PhanVung>, pub md5: Option<bool> }

/// Đọc bảng phân vùng ở `o`; None nếu không có.
pub fn doc_bang(b: &[u8], o: usize) -> Option<Bang> {
    if b.len() < o + 32 || b[o] != 0xaa || b[o + 1] != 0x50 { return None; }
    let (mut ds, mut md5, mut p) = (vec![], None, o);
    while p + 32 <= b.len().min(o + 0xc00) {
        if b[p] == 0xeb && b[p + 1] == 0xeb { md5 = Some(md5::Md5::digest(&b[o..p])[..] == b[p + 16..p + 32]); break; }
        if b[p] != 0xaa || b[p + 1] != 0x50 { break; }
        ds.push(PhanVung { loai: b[p + 2], phu: b[p + 3], dc: u32l(b, p + 4) as usize, co: u32l(b, p + 8) as usize, ten: chu(b, p + 12, 16), ma_hoa: u32l(b, p + 28) & 1 == 1 });
        p += 32;
    }
    Some(Bang { ds, md5 })
}

struct Manh { ten: String, d: Vec<u8> }

/// Giải nén .zip (không mật khẩu, không zip64).
fn mo_zip(v: &[u8]) -> Result<Vec<Manh>, String> {
    let hong = || "gói zip hỏng".to_string();
    let lay = |o: usize, n: usize| v.get(o..o + n).ok_or_else(hong);
    let (r16, r32) = (|o: usize| lay(o, 2).map(|x| u16l(x, 0) as usize), |o: usize| lay(o, 4).map(|x| u32l(x, 0) as usize));
    if v.len() < 22 { return Err(hong()); }
    let e = (v.len().saturating_sub(70000)..=v.len() - 22).rev().find(|e| u32l(v, *e) == 0x0605_4b50).ok_or_else(hong)?;
    let (mut ds, mut p, mut tong) = (vec![], r32(e + 16)?, 0usize);
    for _ in 0..r16(e + 10)? {
        if r32(p)? != 0x0201_4b50 { return Err(hong()); }
        let (kieu, nen, co, tn, dl) = (r16(p + 10)?, r32(p + 20)?, r32(p + 24)?, r16(p + 28)?, r32(p + 42)?);
        let ten = String::from_utf8_lossy(lay(p + 46, tn)?).into_owned();
        p += 46 + tn + r16(p + 30)? + r16(p + 32)?;
        if ten.ends_with('/') || co > CO_FLASH { continue; }
        tong += co;
        if tong > 200 << 20 { continue; }
        let t = lay(dl + 30 + r16(dl + 26)? + r16(dl + 28)?, nen)?;
        let d = match kieu {
            0 => t.to_vec(),
            8 => { let mut r = vec![]; flate2::read::DeflateDecoder::new(t).take(CO_FLASH as u64 + 1).read_to_end(&mut r).map_err(|_| hong())?; if r.len() > CO_FLASH { return Err(hong()); } r }
            _ => continue,
        };
        ds.push(Manh { ten, d });
    }
    Ok(ds)
}
fn goc_ten(t: &str) -> &str { t.rsplit(['/', '\\']).next().unwrap_or(t) }
fn so_hex(s: &str) -> Option<usize> { usize::from_str_radix(s.trim().strip_prefix("0x").or(s.trim().strip_prefix("0X"))?, 16).ok() }

/// Gói zip thường kèm bảng địa chỉ: manifest.json (ESP Web Tools), flasher_args.json, flash_args, hoặc lệnh esptool trong tệp hướng dẫn.
fn dia_chi_trong_goi(ds: &[Manh]) -> HashMap<String, usize> {
    let mut kq = HashMap::new();
    for f in ds {
        let t = f.ten.to_lowercase();
        if !([".json", ".txt", ".md", ".sh", ".bat", ".cmd", ".ps1", ".py"].iter().any(|d| t.ends_with(d)) || t.ends_with("flash_args")) || f.d.len() > 200_000 { continue; }
        let s = String::from_utf8_lossy(&f.d);
        if t.ends_with(".json") && let Ok(j) = serde_json::from_str::<serde_json::Value>(&s) {
            for (a, t) in j["flash_files"].as_object().into_iter().flatten() {
                if let (Some(a), Some(t)) = (so_hex(a).or(a.parse().ok()), t.as_str()) { kq.insert(goc_ten(t).to_lowercase(), a); }
            }
            for q in j["builds"].as_array().into_iter().flatten().flat_map(|b| b["parts"].as_array().into_iter().flatten()) {
                let o = q["offset"].as_u64().map(|x| x as usize).or(q["offset"].as_str().and_then(|x| so_hex(x).or(x.parse().ok())));
                if let (Some(a), Some(t)) = (o, q["path"].as_str()) { kq.insert(goc_ten(t).to_lowercase(), a); }
            }
        }
        // "0x10000 thu_muc/firmware.bin": địa chỉ đứng ngay trước tên tệp, cách nhau bằng dấu trắng, nháy, bằng, phẩy, hai chấm.
        let mut truoc: Option<usize> = None;
        for tu in s.split(|c: char| c.is_whitespace() || "\"'`=,:^".contains(c)).filter(|x| !x.is_empty() && *x != "\\") {
            if let Some(a) = so_hex(tu).filter(|_| tu.len() <= 9) { truoc = Some(a); continue; }
            if let Some(a) = truoc.take() && tu.to_lowercase().ends_with(".bin") { kq.entry(goc_ten(tu).to_lowercase()).or_insert(a); }
        }
    }
    kq
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub struct Phan { pub ten: String, pub dc: usize, pub co: usize }

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase", default)]
pub struct KetQua {
    pub ten: String,
    pub co_tep: usize,
    pub bam: String,
    pub loai: String,
    pub phan: Vec<Phan>,
    /// Có `loi` thì không được nạp vào máy.
    pub loi: Vec<String>,
    pub canh_bao: Vec<String>,
    #[serde(skip)] pub flash: Option<Vec<u8>>,
    #[serde(skip_serializing_if = "Option::is_none")] pub bang: Option<Vec<PhanVung>>,
    #[serde(skip_serializing_if = "Option::is_none")] pub so_ngan: Option<usize>,
    #[serde(skip_serializing_if = "Option::is_none")] pub ung: Option<Anh>,
    #[serde(skip_serializing_if = "Option::is_none")] pub ghep_nen: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")] pub bam_flash: Option<String>,
}

/// Ảnh 16 MB có thể làm nền cho tệp chỉ có phần ứng dụng.
pub struct Nen { pub ten: String, pub du_an: Option<String>, pub doc: Box<dyn Fn() -> Option<Vec<u8>>> }

struct Ghep<'a> { kq: KetQua, flash: Vec<u8>, nen: &'a [Nen] }
impl Ghep<'_> {
    fn dat(&mut self, t: &str, dc: usize, d: &[u8]) {
        if dc + d.len() > CO_FLASH { self.kq.loi.push(format!("{t} vượt quá 16 MB flash")); return; }
        self.flash[dc..dc + d.len()].copy_from_slice(d);
        self.kq.phan.push(Phan { ten: t.into(), dc, co: d.len() });
    }
    fn sai_chip(&mut self, a: Option<&Anh>, t: &str) -> bool {
        match a.and_then(|a| a.chip) {
            Some(c) if c != CHIP_DUNG => { self.kq.loi.push(format!("{t} dành cho chip {}, máy này dùng ESP32-S31. Có thể là bản cho E-Ink 4 thường", ten_chip(c))); true }
            _ => false,
        }
    }
    fn day_du(&mut self, d: &[u8], t: &str) -> bool {
        if doc_bang(d, BANG).is_some() && doc_anh(d, BOOT).is_some() { self.dat(t, 0, d); return true; }
        if doc_bang(d, BANG - BOOT).is_some() && doc_anh(d, 0).is_some() { self.dat(t, BOOT, d); return true; }
        false
    }
    fn ghep_ung_dung(&mut self, d: &[u8], t: &str) {
        let Some(a) = doc_anh(d, 0) else { return };
        if self.sai_chip(Some(&a), t) { return; }
        let rieng = !a.du_an.is_empty() && a.du_an != "arduino-lib-builder"; // mọi firmware Arduino đều mang chung tên này
        let du_cho = |n: &&Nen| (n.doc)().and_then(|f| doc_bang(&f, BANG)?.ds.into_iter().find(|p| p.la_ngan())).is_some_and(|g| g.co >= d.len());
        let nen = self.nen;
        let n = nen.iter().find(|x| rieng && x.du_an.as_deref() == Some(&a.du_an)).or_else(|| nen.iter().find(du_cho));
        let Some((n, f)) = n.and_then(|n| Some((n, (n.doc)()?))) else { self.kq.loi.push("tệp chỉ có phần ứng dụng và không có bản nền nào đủ chỗ để ghép".into()); return };
        let g = doc_bang(&f, BANG).map(|g| g.ds).unwrap_or_default();
        let (Some(ngan), ota) = (g.iter().find(|p| p.la_ngan()), g.iter().find(|p| p.la_otadata())) else { return };
        if d.len() > ngan.co { self.kq.loi.push(format!("phần ứng dụng lớn hơn ngăn chứa của bản nền ({})", n.ten)); return; }
        self.flash.copy_from_slice(&f);
        self.flash[ngan.dc..ngan.dc + ngan.co].fill(0xff);
        if let Some(o) = ota { self.flash[o.dc..o.dc + o.co].fill(0xff); }
        self.kq.phan.push(Phan { ten: format!("phần còn lại lấy từ {}", n.ten), dc: 0, co: CO_FLASH });
        self.dat(t, ngan.dc, d);
        if !rieng || n.du_an.as_deref() != Some(&a.du_an) {
            self.kq.canh_bao.push(format!("Tệp chỉ có phần ứng dụng, phải ghép với phần khởi động của {}. Nên tìm bản đầy đủ (full, factory hoặc USB)", n.ten));
        }
        self.kq.ghep_nen = Some(n.ten.clone());
    }
    fn goi_zip(&mut self, b: &[u8]) {
        self.kq.loai = "gói nhiều mảnh".into();
        let ds = match mo_zip(b) { Ok(d) => d, Err(e) => { self.kq.loi.push(format!("Không mở được gói zip: {e}")); return; } };
        let dc = dia_chi_trong_goi(&ds);
        let bin: Vec<&Manh> = ds.iter().filter(|f| f.ten.to_lowercase().ends_with(".bin")).collect();
        let du = bin.iter().find(|f| doc_bang(&f.d, BANG).is_some() && doc_anh(&f.d, BOOT).is_some())
            .or_else(|| bin.iter().find(|f| doc_bang(&f.d, BANG - BOOT).is_some() && doc_anh(&f.d, 0).is_some()));
        if let Some(f) = du { self.day_du(&f.d, goc_ten(&f.ten)); return; }
        let manh: Vec<(&str, &[u8], Option<Anh>)> = bin.iter().map(|f| (goc_ten(&f.ten), &f.d[..], doc_anh(&f.d, 0))).collect();
        let dung = |f: &&(&str, &[u8], Option<Anh>)| f.2.as_ref().is_some_and(|a| a.chip == Some(CHIP_DUNG));
        let la_ung = |f: &&(&str, &[u8], Option<Anh>)| f.2.as_ref().is_some_and(|a| a.ung_dung);
        let khoi = manh.iter().find(|f| dung(f) && !la_ung(f));
        let bang = manh.iter().find(|f| f.1.len() <= 4096 && doc_bang(f.1, 0).is_some());
        let cap_nhat = |t: &str| { let t = t.to_lowercase(); t.contains("ota") || t.contains("update") };
        let Some(ung) = manh.iter().find(|f| dung(f) && la_ung(f) && !cap_nhat(f.0)).or_else(|| manh.iter().find(|f| dung(f) && la_ung(f))) else {
            let sai = manh.iter().find(la_ung).or_else(|| manh.iter().find(|f| f.2.is_some()));
            if !sai.is_some_and(|s| self.sai_chip(s.2.as_ref(), s.0)) { self.kq.loi.push("gói không có tệp firmware nào".into()); }
            return;
        };
        let (Some(khoi), Some(bang)) = (khoi, bang) else { return self.ghep_ung_dung(ung.1, ung.0) };
        let g = doc_bang(bang.1, 0).map(|g| g.ds).unwrap_or_default();
        self.dat(khoi.0, BOOT, khoi.1);
        self.dat(bang.0, BANG, bang.1);
        for f in &manh {
            if std::ptr::eq(f, khoi) || std::ptr::eq(f, bang) || std::ptr::eq(f, ung) || f.2.is_some() { continue; }
            match (dc.get(&f.0.to_lowercase()), g.iter().find(|p| p.la_otadata())) {
                (Some(o), _) if *o >= 0x9000 => self.dat(f.0, *o, f.1),
                (_, Some(o)) if f.1.len() == o.co => self.dat(f.0, o.dc, f.1),
                _ => self.kq.canh_bao.push(format!("Không rõ {} nằm ở đâu nên bỏ qua", f.0)),
            }
        }
        self.dat(ung.0, g.iter().find(|p| p.la_ngan()).map_or(0x10000, |p| p.dc), ung.1);
    }
    fn mot_tep(&mut self, b: &[u8], ten: &str) {
        if doc_bang(b, BANG).is_some() || doc_bang(b, BANG - BOOT).is_some() {
            self.kq.loai = if b.len() == CO_FLASH { "ảnh đầy đủ 16 MB" } else { "ảnh đầy đủ" }.into();
            if !self.day_du(b, ten) && !self.sai_chip(doc_anh(b, 0).as_ref(), ten) { self.kq.loi.push("có bảng phân vùng nhưng không có phần khởi động ở 0x2000".into()); }
        } else if let Some(a) = doc_anh(b, 0) {
            self.kq.loai = "chỉ có phần ứng dụng".into();
            if !a.ung_dung {
                if !self.sai_chip(Some(&a), ten) { self.kq.loi.push(a.hong.map_or("đây là phần khởi động, không phải firmware".into(), |h| format!("Tệp hỏng: {h}"))); }
            } else if let Some(h) = &a.hong { self.sai_chip(Some(&a), ten); self.kq.loi.push(format!("Tệp hỏng: {h}")); }
            else { self.ghep_ung_dung(b, ten); }
        } else { self.kq.loai = "không nhận ra".into(); self.kq.loi.push("đây không phải firmware ESP32".into()); }
    }
    /// Soát ảnh đã ghép: phần khởi động, bảng phân vùng, ngăn sẽ chạy.
    fn soat(&mut self) {
        let kd = doc_anh(&self.flash, BOOT);
        let Some(g) = doc_bang(&self.flash, BANG) else { self.kq.loi.push("không có bảng phân vùng, máy sẽ không bật được".into()); return };
        match &kd {
            None => self.kq.loi.push("không có phần khởi động ở 0x2000, máy sẽ không bật được".into()),
            Some(k) => if !self.sai_chip(Some(k), "Phần khởi động") && let Some(h) = &k.hong { self.kq.loi.push(format!("Phần khởi động hỏng: {h}")); }
        }
        if g.md5 == Some(false) { self.kq.loi.push("bảng phân vùng sai mã kiểm".into()); }
        for p in &g.ds { if p.dc + p.co > CO_FLASH { self.kq.loi.push(format!("phân vùng {} vượt quá 16 MB, máy sẽ không bật được", p.ten)); } }
        let mut xep: Vec<&PhanVung> = g.ds.iter().collect();
        xep.sort_by_key(|p| p.dc);
        for w in xep.windows(2) { if w[0].dc + w[0].co > w[1].dc { self.kq.loi.push(format!("phân vùng {} đè lên {}", w[0].ten, w[1].ten)); } }
        let so_ngan = g.ds.iter().filter(|p| p.la_ngan_ota()).count();
        let co: Vec<(&PhanVung, Anh)> = g.ds.iter().filter(|p| p.la_ngan()).filter_map(|p| Some((p, doc_anh(&self.flash[..(p.dc + p.co).min(CO_FLASH)], p.dc)?))).collect();
        let chon = ngan_chon(&self.flash, &g.ds, &co).or(co.first());
        self.kq.ung = chon.map(|(p, a)| Anh { ngan: Some(p.ten.clone()), dc: Some(p.dc), con_trong: Some(p.co as i64 - a.co.unwrap_or(0) as i64), ..a.clone() });
        match chon {
            None => self.kq.loi.push("không ngăn nào có firmware".into()),
            Some((_, a)) => { let a = a.clone(); if !self.sai_chip(Some(&a), "Phần ứng dụng") && let Some(h) = &a.hong { self.kq.loi.push(format!("Phần ứng dụng hỏng: {}", if h == "tệp bị cụt" { "bị cụt hoặc lớn hơn ngăn chứa" } else { h })); } }
        }
        if g.ds.iter().any(|p| p.ma_hoa) { self.kq.canh_bao.push("Có phân vùng mã hoá: firmware có thể bật khoá flash vĩnh viễn".into()); }
        if so_ngan < 2 { self.kq.canh_bao.push("Chỉ có một ngăn firmware: bản mới lỗi thì phải cắm cáp để cứu, máy không tự quay về bản cũ được".into()); }
        self.kq.so_ngan = Some(so_ngan);
        self.kq.bang = Some(g.ds);
        self.kq.bam_flash = Some(sha256(&self.flash));
    }
}

pub fn nhan_dang(ten: &str, b: &[u8], nen: &[Nen]) -> KetQua {
    let mut g = Ghep { kq: KetQua { ten: ten.into(), co_tep: b.len(), bam: sha256(b), ..Default::default() }, flash: vec![0xff; CO_FLASH], nen };
    if b.starts_with(b"PK") { g.goi_zip(b) } else { g.mot_tep(b, ten) }
    if !g.kq.loi.is_empty() { return g.kq; }
    g.soat();
    g.kq.flash = Some(g.flash);
    g.kq
}

/// Ngăn mà phần khởi động sẽ chọn theo otadata.
fn ngan_chon<'a>(f: &[u8], ds: &[PhanVung], co: &'a [(&PhanVung, Anh)]) -> Option<&'a (&'a PhanVung, Anh)> {
    let mut o: Vec<&PhanVung> = ds.iter().filter(|p| p.la_ngan_ota()).collect();
    o.sort_by_key(|p| p.phu);
    let fac = co.iter().find(|p| p.0.phu == 0);
    let Some(ota) = ds.iter().find(|p| p.la_otadata()).filter(|_| !o.is_empty()) else { return fac };
    let seq = [ota.dc, ota.dc + 0x1000].iter().filter(|d| **d + 32 <= f.len()).map(|d| (u32l(f, *d), u32l(f, *d + 24)))
        .filter(|(s, t)| *s != 0 && *s != u32::MAX && *t != 3 && *t != 4).map(|(s, _)| s).max().unwrap_or(0);
    if seq == 0 { return fac.or_else(|| co.iter().find(|p| p.0.dc == o[0].dc)); }
    co.iter().find(|p| p.0.dc == o[(seq as usize - 1) % o.len()].dc).or(fac)
}
