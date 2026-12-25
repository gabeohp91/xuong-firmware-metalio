//! Tệp thử: nơi thả firmware (.bin, .zip) và công cụ (.lua) để lưu lại rồi chạy ngay trên máy ảo; và bài thử tự động cho công cụ.
use crate::ao::AoNhanh;
use crate::xuong::{Kq, Loi, Xuong, chan, doc_json, khoa, loi, mtime_ms};
use serde_json::{Value, json};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::time::Duration;

/// Dòng simulator in ra khi nhận lệnh mở công cụ; bản cất trước 1.5.0 không có.
const MO_DUOC: &[u8] = b"[SIM] mo cong cu";
/// EDT-OS từ 1.7 đọc công cụ trong CaiThem; bản cũ hơn chỉ đọc CongCu ở gốc thẻ. Nhận theo chuỗi có trong tệp chạy.
const CHO_MOI: &[u8] = b"/CaiThem/CongCu";
const SO_LUOT: usize = 48;

fn la_lua(ten: &str) -> bool { ten.to_lowercase().ends_with(".lua") }
/// Giá trị của một dòng khai báo "-- khoá: giá trị" ở đầu tệp.
fn khai<'a>(s: &'a str, k: &str) -> Option<&'a str> {
    s.lines().take_while(|d| d.starts_with("--")).find_map(|d| d[2..].trim().strip_prefix(k)?.strip_prefix(':').map(str::trim)).filter(|v| !v.is_empty())
}
/// Dời một tệp sang chỗ khác, kể cả khác ổ đĩa.
pub fn doi_cho(tu: &Path, den: &Path) -> std::io::Result<()> { std::fs::rename(tu, den).or_else(|_| { std::fs::copy(tu, den)?; std::fs::remove_file(tu) }) }

const CHUA_THAY_THE: &str = "Chưa thấy thẻ của máy. Cắm cáp, trên máy mở Cài đặt > Kết nối > Ổ USB, rồi bấm lại";

impl Xuong {
    fn cai_dat(&self) -> PathBuf { self.lam.join("cai_dat.json") }
    /// Nơi cất tệp thử do người dùng chọn; chưa chọn, hoặc thư mục không còn, thì dùng chỗ có sẵn trong dự án.
    pub fn noi_thu(&self) -> PathBuf { doc_json(&self.cai_dat()).and_then(|v| v["noiThu"].as_str().map(PathBuf::from)).filter(|p| p.is_dir()).unwrap_or_else(|| self.ngoai()) }
    pub fn dat_noi_thu(&self, p: &Path) -> Kq<()> {
        if !p.is_dir() { return loi(400, "Không có thư mục này"); }
        std::fs::write(self.cai_dat(), json!({ "noiThu": p }).to_string())?;
        Ok(())
    }
    /// Chỗ đang chọn đứng trước; đổi chỗ thì tệp cũ vẫn còn trong thư viện.
    pub fn cac_noi_thu(&self) -> Vec<PathBuf> { let (a, b) = (self.noi_thu(), self.ngoai()); if a == b { vec![a] } else { vec![a, b] } }

    /// Tên tệp công cụ do trang gửi: phải là một tệp .lua nằm đúng trong nơi thử.
    fn tep_lua(&self, ten: &str) -> Kq<PathBuf> {
        if !la_lua(ten) || ten.contains(['/', '\\', ':']) || ten.starts_with('.') { return loi(400, "Không phải tệp .lua"); }
        self.cac_noi_thu().into_iter().map(|d| d.join(ten)).find(|f| f.is_file()).ok_or(Loi(404, "Không còn tệp này".into()))
    }
    pub fn thu(&self) -> Kq<Value> {
        let (noi, mut lua, mut dau) = (self.noi_thu(), vec![], vec![]);
        for d in self.cac_noi_thu() {
            for e in std::fs::read_dir(&d).into_iter().flatten().flatten() {
                let (ten, Ok(m)) = (e.file_name().to_string_lossy().into_owned(), e.metadata()) else { continue };
                if !m.is_file() || ten.starts_with('.') { continue; }
                let luc = mtime_ms(&m);
                let t = ten.to_lowercase();
                if t.ends_with(".bin") || t.ends_with(".zip") { dau.push(format!("{ten}{luc}{}", m.len())); }
                if !la_lua(&ten) || lua.iter().any(|x: &Value| x["tep"] == ten.as_str()) { continue; }
                let s = String::from_utf8_lossy(&std::fs::read(e.path()).unwrap_or_default()).into_owned();
                let goc = &ten[..ten.len() - 4];
                lua.push(json!({ "tep": ten, "ten": khai(&s, "ten").unwrap_or(goc), "phu": khai(&s, "phu"), "luc": luc, "co": m.len(), "kiem": khoa(&self.kiem_lua).get(&format!("{ten}{luc}")).cloned() }));
            }
        }
        dau.sort();
        lua.sort_by(|a, b| b["luc"].as_f64().partial_cmp(&a["luc"].as_f64()).unwrap_or(std::cmp::Ordering::Equal));
        Ok(json!({ "noi": noi.to_string_lossy().replace('/', "\\"), "macDinh": noi == self.ngoai(), "lua": lua, "dau": crate::nhan_dang::sha256(dau.join("|").as_bytes())[..12] }))
    }
    /// Cất công cụ vừa thả. Trùng tên là bản mới của cùng công cụ: bản trước giữ một lần trong `.cu`.
    pub fn them_lua(&self, ten: &str, b: &[u8]) -> Kq<Value> {
        if b.len() > 1 << 20 { return loi(400, "Công cụ quá 1 MB, máy không nạp được"); }
        if b.contains(&0) { return loi(400, "Tệp .lua này đã biên dịch, máy chỉ chạy mã nguồn"); }
        let d = self.noi_thu();
        let f = d.join(ten);
        if std::fs::read(&f).is_ok_and(|cu| cu != b) { std::fs::create_dir_all(d.join(".cu"))?; std::fs::copy(&f, d.join(".cu").join(ten))?; }
        std::fs::write(&f, b)?;
        Ok(json!({ "lua": ten }))
    }
    pub fn bo_lua(&self, ten: &str) -> Kq<Value> { let f = self.tep_lua(ten)?; self.vao_delete(&f)?; Ok(json!({})) }

    /// Chép công cụ vào thẻ của máy thật: máy đang mở ổ USB, hoặc thẻ cắm qua đầu đọc. Đọc lại để chắc đã vào.
    pub fn vao_may(&self, ten: &str) -> Kq<Value> {
        let b = std::fs::read(self.tep_lua(ten)?)?;
        let Some((g, o, trong, _)) = crate::kem::o_the() else { return loi(409, CHUA_THAY_THE) };
        if trong < b.len() as u64 + (1 << 20) { return loi(409, "Thẻ nhớ đã đầy"); }
        // EDT-OS từ 1.7 để công cụ trong CaiThem; thẻ chưa có thư mục đó là của bản cũ.
        let d = if g.join("CaiThem").is_dir() { g.join("CaiThem").join("CongCu") } else { g.join("CongCu") };
        std::fs::create_dir_all(&d)?;
        let f = d.join(ten);
        let da_co = f.exists();
        { use std::io::Write; let mut h = std::fs::File::create(&f)?; h.write_all(&b)?; h.sync_all()?; }
        if std::fs::read(&f)? != b { return loi(500, "Chép xong đọc lại không khớp, thử lại lần nữa"); }
        Ok(json!({ "o": o, "noi": d.strip_prefix(&g).unwrap_or(&d), "thay": da_co }))
    }

    fn cho_cong_cu(&self, exe: &std::path::Path) -> &'static str { if self.co_chuoi(exe, CHO_MOI) { "CaiThem/CongCu" } else { "CongCu" } }
    /// Chép công cụ vào thẻ của máy ảo rồi bảo máy ảo mở. `mo` là máy ảo có tự mở được không.
    pub async fn chay_lua(self: &Arc<Self>, ten: &str, vao_chip: bool) -> Kq<Value> {
        let (s, t) = (self.clone(), ten.to_string());
        let nhanh = self.ao.lock().await.as_ref().and_then(|a| a.nhanh.clone());
        let co = chan(move || {
            let b = std::fs::read(s.tep_lua(&t)?)?;
            if vao_chip { s.the_cho_chip()?; crate::kem::chep_vao_the(&s.the_chip(), "CongCu", &t, &b)?; return Ok(None); }
            s.nap_the_nhanh()?;
            let exe = s.lam.join(r"chay_nhanh\program.exe");
            let cho = s.cho_cong_cu(&exe);
            let d = s.the_nhanh().join(cho);
            std::fs::create_dir_all(&d)?;
            std::fs::write(d.join(&t), &b)?;
            Ok(s.co_chuoi(&exe, MO_DUOC).then(|| format!("/{cho}/{t}")))
        }).await?;
        let mo = match (nhanh, co) { (Some(a), Some(duong)) => a.mo_cong_cu(&duong).await, _ => false };
        Ok(json!({ "mo": mo }))
    }

    /// Mở công cụ trong một máy ảo riêng, bấm ngẫu nhiên khắp màn rồi báo: có lỗi không, có sập không, có tự vẽ lại hoài không.
    pub async fn kiem_lua(self: &Arc<Self>, ten: &str) -> Kq<Value> {
        let _mot = self.lam_lua.lock().await;
        let (s, t) = (self.clone(), ten.to_string());
        let (exe, the, duong, khoa_kq) = chan(move || {
            let f = s.tep_lua(&t)?;
            let exe = s.nguon().into_iter().filter_map(|x| x.nhanh).find(|e| s.co_chuoi(e, MO_DUOC)).ok_or(Loi(409, "Cần EDT-OS 1.5.0 trở lên trong thư viện để thử công cụ".into()))?;
            let (d, the) = (s.lam.join("thu_lua"), s.lam.join(r"thu_lua\the"));
            let _ = std::fs::remove_dir_all(&the);
            let cho = s.cho_cong_cu(&exe);
            std::fs::create_dir_all(the.join(cho))?;
            std::fs::copy(&f, the.join(cho).join(&t))?;
            crate::xuong::chep_simulator(&exe, &d)?;
            Ok((d.join("program.exe"), the, format!("/{cho}/{t}"), format!("{t}{}", mtime_ms(&std::fs::metadata(&f)?))))
        }).await?;
        let a = AoNhanh::mo(exe, the).await?;
        let r = thu_mot(&a, &duong).await;
        a.dong().await;
        khoa(&self.kiem_lua).insert(khoa_kq, r.clone());
        Ok(r)
    }
}

async fn ngu(ms: u64) { tokio::time::sleep(Duration::from_millis(ms)).await }
async fn thu_mot(a: &Arc<AoNhanh>, duong: &str) -> Value {
    let mut y: Vec<Value> = vec![];
    let ket = |k: &str, s: String| json!([k, s]);
    let loi_lua = |a: &AoNhanh| a.log_het().lines().rev().find_map(|d| d.split_once("[LUA] ").map(|x| x.1.split_once(": ").map_or(x.1, |y| y.1).trim().to_string()));
    let xong = |y: Vec<Value>| { let k = ["hong", "luu_y", "dat"].into_iter().find(|k| y.iter().any(|v| v[0] == *k)).unwrap_or("dat"); json!({ "ket": k, "y": y }) };
    if !a.mo_cong_cu(duong).await { y.push(ket("hong", "Máy ảo không mở được".into())); return xong(y); }
    ngu(2500).await;
    if let Some(l) = loi_lua(a) { y.push(ket("hong", format!("Vừa mở đã lỗi. {l}"))); return xong(y); }
    // Không ai bấm mà màn cứ vẽ lại: giấy điện tử sẽ chớp liên tục và hao pin. Đồng hồ sang phút mới thì được một lần.
    let v0 = a.so_khung();
    ngu(5000).await;
    let n = a.so_khung() - v0;
    if n > 2 { y.push(ket("luu_y", format!("Tự vẽ lại {n} lần trong 5 giây dù không ai bấm. Trên màn giấy điện tử sẽ chớp và hao pin."))); }
    // Bấm có hạt cố định nên lần nào cũng như nhau; tránh hàng trên cùng, ở đó có nút lùi của máy.
    let mut h = 0x2545_f491u32;
    let mut ng = |n: u32| { h ^= h << 13; h ^= h >> 17; h ^= h << 5; h % n };
    let (mut da, mut hinh) = (0, a.so_khung());
    let mut doi = 0;
    for i in 0..SO_LUOT {
        if i % 12 == 11 { a.mo_cong_cu(duong).await; ngu(700).await; }   // lỡ thoát ra ngoài thì vào lại; cũng là thử mở lại với dữ liệu đã lưu
        let ngon = |d: Value| json!({ "lenh": "cham", "diem": d });
        match ng(10) {
            0 => { let p = ["truoc", "sau"][ng(2) as usize]; let x = if p == "truoc" { 200 } else { 300 }; a.lenh(&ngon(json!([{ "x": x, "y": 1600 }]))).await; ngu(90).await; a.lenh(&ngon(json!([]))).await; }
            1 => { let (x, y0) = (80 + ng(520), 300 + ng(700)); let dx = if ng(2) == 0 { 300 } else { -300i64 }; for b in 0..=6 { a.lenh(&ngon(json!([{ "x": (x as i64 + dx * b / 6).clamp(5, 678), "y": y0 }]))).await; ngu(18).await; } a.lenh(&ngon(json!([]))).await; }
            k => { let (x, y0) = (20 + ng(644), 200 + ng(1000)); a.lenh(&ngon(json!([{ "x": x, "y": y0 }]))).await; ngu(if k == 2 { 800 } else { 80 }).await; a.lenh(&ngon(json!([]))).await; }
        }
        ngu(170).await;
        da += 1;
        if a.so_khung() != hinh { doi += 1; hinh = a.so_khung(); }
        if let Some(l) = a.sap() { y.push(ket("hong", format!("Máy sập sau {da} lần bấm. {l}"))); return xong(y); }
        if let Some(l) = loi_lua(a) { y.push(ket("hong", format!("Lỗi sau {da} lần bấm. {l}"))); return xong(y); }
    }
    if doi == 0 { y.push(ket("luu_y", format!("Bấm {da} lần mà màn không đổi. Kiểm lại vùng bấm nếu công cụ có nút."))); }
    else { y.insert(0, ket("dat", format!("Mở được, chạy qua {da} lần bấm, vuốt và phím không lỗi."))); }
    xong(y)
}
