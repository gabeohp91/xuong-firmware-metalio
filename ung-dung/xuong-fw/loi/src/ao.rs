//! Máy ảo chạy nhanh: simulator của firmware mình chạy ẩn, nối về đây qua cầu nối (crosspoint-simulator/src/SimBridge.h).
//! Chuyển từ ../xuong/ao_nhanh.mjs, giữ nguyên giao thức với trang.
use serde_json::{Value, json};
use std::collections::VecDeque;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::{Duration, Instant};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::sync::{Notify, mpsc};

pub const W: usize = 684;
pub const H: usize = 1216;

struct Trong {
    anh: Arc<Vec<u8>>, phien_ban: u64,
    luot: VecDeque<Value>, log: String, goc: Instant, tat: bool, thong_bao: String,
    pin: (i64, bool), tt: Value, ngon: usize, phim_vien: Option<&'static str>,
    /// Tiếng loa: các khúc gần nhất, và tổng số byte đã phát.
    tieng: VecDeque<Vec<u8>>, tieng_den: u64,
    gui: Option<mpsc::UnboundedSender<String>>,
    chay: Option<Arc<Notify>>, tu_tat: bool, mo_lai: u32, da_dong: bool,
}
pub struct AoNhanh { t: Mutex<Trong>, co_anh: Notify, co_tieng: Notify, da_dung: Notify, exe: PathBuf, the: PathBuf, cong_cau: u16, cong_web: u16 }

const PHIM: [(&str, &str); 4] = [("boot", "ai"), ("tang", "tang"), ("giam", "giam"), ("nguon", "nguon")];
const VIEN: [&str; 3] = ["home", "truoc", "sau"];
const UCRT: &str = r"C:\msys64\ucrt64\bin";

impl AoNhanh {
    fn k(&self) -> MutexGuard<'_, Trong> { self.t.lock().unwrap_or_else(|e| e.into_inner()) }

    pub async fn mo(exe: PathBuf, the: PathBuf) -> std::io::Result<Arc<Self>> {
        std::fs::create_dir_all(&the)?;
        let nghe = tokio::net::TcpListener::bind("127.0.0.1:0").await?;
        // Cổng cho phần nhận tệp qua Wi-Fi của firmware: 8080 như mọi khi, đang bận thì lấy cổng trống.
        let web = match tokio::net::TcpListener::bind("127.0.0.1:8080").await { Ok(s) => s, Err(_) => tokio::net::TcpListener::bind("127.0.0.1:0").await? }.local_addr()?.port();
        let a = Arc::new(Self {
            t: Mutex::new(Trong { anh: Arc::new(vec![235; W * H]), phien_ban: 0, luot: VecDeque::new(), log: String::new(), goc: Instant::now(), tat: true, thong_bao: "chưa bật".into(),
                pin: (80, true), tt: json!({"sang":0,"am":0,"den":0,"ngu":0}), ngon: 0, phim_vien: None, tieng: VecDeque::new(), tieng_den: 0, gui: None, chay: None, tu_tat: false, mo_lai: 0, da_dong: false }),
            co_anh: Notify::new(), co_tieng: Notify::new(), da_dung: Notify::new(), exe, the, cong_cau: nghe.local_addr()?.port(), cong_web: web,
        });
        let b = Arc::downgrade(&a);
        tokio::spawn(async move {
            while let Ok((s, _)) = nghe.accept().await {
                let Some(a) = b.upgrade() else { break };
                if a.k().da_dong { break; }
                a.nhan_noi(s);
            }
        });
        a.clone().chay();
        Ok(a)
    }

    fn gui(&self, s: impl Into<String>) { if let Some(g) = &self.k().gui { let _ = g.send(s.into()); } }

    fn nhan_noi(self: Arc<Self>, s: tokio::net::TcpStream) {
        let (mut doc, mut ghi) = s.into_split();
        let (tx, mut rx) = mpsc::unbounded_channel::<String>();
        {
            let mut t = self.k();
            t.tat = false;
            t.thong_bao = "đang chạy".into();
            let _ = tx.send(format!("S {} {}", t.pin.0, t.pin.1 as u8));
            t.gui = Some(tx.clone());
        }
        tokio::spawn(async move { while let Some(s) = rx.recv().await { if ghi.write_all(format!("{s}\n").as_bytes()).await.is_err() { break; } } });
        tokio::spawn(async move {
            let mut dau = [0u8; 5];
            while doc.read_exact(&mut dau).await.is_ok() {
                let n = u32::from_le_bytes([dau[1], dau[2], dau[3], dau[4]]) as usize;
                if n > W * H { break; }
                let mut d = vec![0; n];
                if doc.read_exact(&mut d).await.is_err() { break; }
                self.nhan_tin(dau[0], d);
            }
            let mut t = self.k();
            if t.gui.as_ref().is_some_and(|g| g.same_channel(&tx)) { t.gui = None; }
        });
    }
    fn nhan_tin(&self, loai: u8, mut d: Vec<u8>) {
        let mut t = self.k();
        match loai {
            b'K' if d.len() == W * H => {
                // Đen, trắng của giấy điện tử thật không tới 0 và 255.
                for v in &mut d { *v = 30 + ((*v as u32 * 205 * 2 + 255) / 510) as u8; }
                t.anh = Arc::new(d);
                let ms = t.goc.elapsed().as_millis() as u64;
                t.luot.push_back(json!({ "luc_ms": ms }));
                while t.luot.len() > 6 { t.luot.pop_front(); }
                t.phien_ban += 1;
                self.co_anh.notify_waiters();
            }
            b'A' => {
                t.tieng_den += d.len() as u64;
                t.tieng.push_back(d);
                // Giữ 2 giây gần nhất.
                while t.tieng.len() > 1 && t.tieng.iter().map(Vec::len).sum::<usize>() > 128_000 { t.tieng.pop_front(); }
                self.co_tieng.notify_waiters();
            }
            b'T' => if let Ok(v) = serde_json::from_slice::<Value>(&d) {
                t.tat = v["ngu"].as_f64().unwrap_or(0.) != 0. || v["ngu"] == true;
                t.thong_bao = if t.tat { "Máy đã tắt hẳn" } else { "đang chạy" }.into();
                t.tt = v;
            },
            _ => {}
        }
    }

    fn chay(self: Arc<Self>) {
        let dung = Arc::new(Notify::new());
        {
            let mut t = self.k();
            t.goc = Instant::now(); t.tu_tat = false; t.ngon = 0; t.phim_vien = None; t.tat = false; t.thong_bao = "đang chạy".into();
            t.chay = Some(dung.clone());
        }
        let dir = self.exe.parent().unwrap_or(Path::new(".")).to_path_buf();
        let mut c = tokio::process::Command::new(&self.exe);
        c.current_dir(&dir).stdin(std::process::Stdio::null()).stdout(std::process::Stdio::piped()).stderr(std::process::Stdio::piped()).kill_on_drop(true)
            // Bản vừa dựng chưa có thư viện nằm cạnh thì mới mượn của bộ dựng; mượn cả lúc khác thì gói thiếu thư viện vẫn chạy trên máy này và không ai biết.
            .env("PATH", format!("{};{}{}", dir.display(), if dir.join("SDL2.dll").exists() { String::new() } else { format!("{UCRT};") }, std::env::var("PATH").unwrap_or_default()))
            .env("SDL_VIDEODRIVER", "dummy").env("CROSSPOINT_SIM_SD", self.the.to_string_lossy().replace('\\', "/"))
            .env("CROSSPOINT_SIM_HTTP_PORT", self.cong_web.to_string()).env("CROSSPOINT_SIM_BRIDGE", self.cong_cau.to_string());
        #[cfg(windows)] c.creation_flags(0x0800_0000);
        tokio::spawn(async move {
            let mut p = match c.spawn() {
                Ok(p) => p,
                Err(e) => { let mut t = self.k(); t.chay = None; t.tat = true; t.thong_bao = format!("Không mở được simulator: {e}"); return; }
            };
            for o in [p.stdout.take().map(|x| Box::new(x) as Box<dyn tokio::io::AsyncRead + Send + Unpin>), p.stderr.take().map(|x| Box::new(x) as _)].into_iter().flatten() {
                let a = self.clone();
                tokio::spawn(async move { let (mut o, mut b) = (o, vec![0; 8192]); while let Ok(n) = o.read(&mut b).await { if n == 0 { break; } a.ghi_log(&String::from_utf8_lossy(&b[..n])); } });
            }
            let ma = tokio::select! { r = p.wait() => r.ok().and_then(|r| r.code()), _ = dung.notified() => { let _ = p.kill().await; None } };
            let chay_lai = {
                let mut t = self.k();
                t.chay = None;
                // Firmware tự khởi động lại thì simulator thoát mã 0; thoát mã khác là sập.
                let lai = !t.tu_tat && ma == Some(0) && t.mo_lai < 20;
                if lai { t.mo_lai += 1; } else { t.tat = true; if !t.tu_tat { t.thong_bao = format!("Firmware bị sập (mã {})", ma.map_or("không rõ".into(), |m| m.to_string())); } }
                lai
            };
            if chay_lai { self.chay(); } else { self.da_dung.notify_waiters(); }
        });
    }
    fn ghi_log(&self, s: &str) {
        let mut t = self.k();
        t.log.push_str(s);
        if t.log.len() > 24000 { let mut n = t.log.len() - 20000; while !t.log.is_char_boundary(n) { n += 1; } t.log.drain(..n); }
    }

    /// Dừng simulator; êm thì chờ nó tự thoát để cất xong thẻ, không thì ngắt ngay như rút pin.
    pub async fn dung(&self, em: bool) {
        let cho = self.da_dung.notified();
        tokio::pin!(cho);
        cho.as_mut().enable();
        let (chay, noi) = { let mut t = self.k(); let Some(c) = t.chay.clone() else { return }; t.tu_tat = true; (c, t.gui.is_some()) };
        if em && noi {
            self.gui("Q");
            if tokio::time::timeout(Duration::from_millis(2500), cho.as_mut()).await.is_ok() { return; }
        }
        chay.notify_one();
        let _ = tokio::time::timeout(Duration::from_secs(3), cho).await;
    }
    pub async fn dong(&self) { self.dung(true).await; self.k().da_dong = true; let _ = tokio::net::TcpStream::connect(("127.0.0.1", self.cong_cau)).await; }

    pub async fn lenh(self: &Arc<Self>, q: &Value) {
        match q["lenh"].as_str().unwrap_or("") {
            // Ba phím dưới màn được trang gửi như điểm chạm nằm ngoài kính, giống bộ cảm ứng thật.
            "cham" => {
                let so = |v: &Value| v.as_f64().unwrap_or(0.) as i64;
                let d: Vec<(i64, i64)> = q["diem"].as_array().into_iter().flatten().take(2).map(|k| (so(&k["x"]), so(&k["y"]))).collect();
                let v = (d.len() == 1 && d[0].1 >= H as i64).then(|| VIEN.get(((d[0].0 as f64 / 100.).round() as usize).wrapping_sub(1)).copied()).flatten();
                let cu = { let mut t = self.k(); t.ngon = d.len(); t.phim_vien };
                if let Some(c) = cu && cu != v { self.gui(format!("P {c} 0")); self.k().phim_vien = None; if d.is_empty() { return; } }
                if let Some(v) = v { if cu != Some(v) { self.k().phim_vien = Some(v); self.gui(format!("P {v} 1")); } }
                else { self.gui(d.iter().fold("C".to_string(), |s, (x, y)| format!("{s} {x} {y}"))); }
            }
            "phim" => if let Some((_, t)) = PHIM.iter().find(|p| Some(p.0) == q["ten"].as_str()) { self.gui(format!("P {t} {}", q["bat"].as_bool().unwrap_or(false) as u8)); },
            "pin" => {
                let p = { let mut t = self.k(); if let Some(x) = q["pin"]["phanTram"].as_f64() { t.pin.0 = x as i64; } if let Some(s) = q["pin"]["usb"].as_bool().or(q["pin"]["sac"].as_bool()) { t.pin.1 = s; } t.pin };
                self.gui(format!("S {} {}", p.0, p.1 as u8));
            }
            "rut" => { self.dung(false).await; let mut t = self.k(); t.tat = true; t.thong_bao = "đã rút pin".into(); }
            "bat" => { if self.k().chay.is_some() { self.gui("P nguon 1"); } else { self.k().mo_lai = 0; self.clone().chay(); } }
            _ => {}
        }
    }
    /// Khung hình khi khác bản `v`; chờ tối đa 5 giây, không đổi thì None.
    pub async fn anh(&self, v: i64) -> Option<(u64, Arc<Vec<u8>>)> {
        let cho = self.co_anh.notified();
        tokio::pin!(cho);
        cho.as_mut().enable();
        let lay = || { let t = self.k(); (t.phien_ban, t.anh.clone()) };
        let r = lay();
        if r.0 as i64 != v { return Some(r); }
        tokio::time::timeout(Duration::from_secs(5), cho).await.ok().map(|_| lay())
    }
    /// 16 kHz, hai kênh, int16. `tu` là số byte đã lấy; âm thì chỉ hỏi chỗ hiện tại.
    pub async fn tieng(&self, tu: i64) -> Option<(u64, Vec<u8>)> {
        let lay = || {
            let t = self.k();
            let k = if tu >= 0 { t.tieng_den.saturating_sub(tu as u64) as usize } else { 0 };
            let b: Vec<u8> = t.tieng.iter().flatten().copied().collect();
            (t.tieng_den, b[b.len().saturating_sub(k)..].to_vec())
        };
        let cho = self.co_tieng.notified();
        tokio::pin!(cho);
        cho.as_mut().enable();
        if tu < 0 || tu as u64 != self.k().tieng_den { return Some(lay()); }
        tokio::time::timeout(Duration::from_secs(5), cho).await.ok()?;
        tokio::time::sleep(Duration::from_millis(40)).await;
        Some(lay())
    }
    /// Bảo firmware mở một công cụ trong /CongCu; chờ máy ảo nối xong đã.
    /// Mở công cụ theo đường dẫn trên thẻ. Máy tính đang bận thì máy ảo có khi hơn 10 giây mới lên, nên chờ tới 40 giây; máy ảo đã tắt thì thôi ngay.
    pub async fn mo_cong_cu(&self, duong: &str) -> bool {
        for _ in 0..400 {
            { let t = self.k(); if t.gui.is_none() && t.tat { return false; } }
            if self.k().gui.is_some() { self.gui(format!("M {duong}")); return true; }
            tokio::time::sleep(Duration::from_millis(100)).await;
        }
        false
    }
    pub fn log_het(&self) -> String { self.k().log.clone() }
    pub fn so_khung(&self) -> u64 { self.k().phien_ban }
    pub fn sap(&self) -> Option<String> { let t = self.k(); (t.tat && t.chay.is_none() && !t.tu_tat).then(|| t.thong_bao.clone()) }
    pub fn trang_thai(&self) -> Value {
        let t = self.k();
        let so = |k: &str| t.tt[k].as_f64().unwrap_or(if t.tt[k] == true { 1. } else { 0. });
        // Trần 10% công suất như máy thật.
        let (s, am) = (if so("den") != 0. { so("sang") / 1000. } else { 0. }, so("am"));
        let sap = t.tat && so("ngu") == 0. && (t.thong_bao.contains("sập") || t.thong_bao.contains("Không mở"));
        let mut i = t.log.len().saturating_sub(3000);
        while !t.log.is_char_boundary(i) { i += 1; }
        json!({ "nhanh": true, "tat": t.tat, "thongBao": t.thong_bao, "giay": if t.tat { 0. } else { t.goc.elapsed().as_secs_f64() },
            "pin": { "phanTram": t.pin.0, "sac": t.pin.1 }, "den": { "6": s * (100. - am) / 100., "7": s * am / 100. }, "luot": t.luot,
            "canhBao": if sap { vec![t.thong_bao.clone()] } else { vec![] }, "khoiDongLai": t.mo_lai, "ngon": t.ngon, "log": &t.log[i..] })
    }
}
