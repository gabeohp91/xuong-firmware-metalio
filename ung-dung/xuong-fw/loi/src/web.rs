//! Máy chủ nội bộ của cửa sổ: chỉ nghe trên 127.0.0.1, mọi lệnh thay đổi phải kèm mã phiên của chính trang.
use crate::doi::{Tham, mo_thu_muc};
use crate::kem;
use crate::xuong::{Kq, Loi, PHEP_THU, Xuong, chan, la_id, loi};
use axum::body::{Body, Bytes, to_bytes};
use axum::extract::{Query, Request, State};
use axum::http::{HeaderValue, StatusCode, header};
use axum::response::Response;
use futures_util::StreamExt;
use serde_json::{Value, json};
use std::path::PathBuf;
use std::sync::Arc;
use std::sync::atomic::{AtomicU16, Ordering};
use tokio::io::AsyncWriteExt;

/// Trang ngoài mà mục Giới thiệu được phép mở bằng trình duyệt của máy.
const LIEN_KET: [(&str, &str); 2] = [("tac-gia", "https://duytung.vn"), ("ma-nguon", "https://github.com/gabeohp91/xuong-firmware-metalio")];
/// Nơi duy nhất ngoài máy tính mà trang được hỏi: số bản mới nhất, khi người dùng bấm kiểm tra hoặc đã bật tự kiểm tra.
const CSP: &str = "default-src 'self' data: blob:; connect-src 'self' data: blob: https://api.github.com/repos/gabeohp91/xuong-firmware-metalio/releases/latest; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; worker-src 'self'; frame-ancestors 'none'";

/// Bản đang chạy thuộc loại nào, để biết phải tải tệp nào khi có bản mới.
fn kieu_ung_dung() -> &'static str {
    let Ok(e) = std::env::current_exe() else { return "khac" };
    if crate::goi::la_ban_chay_thang(&e) { "portable" } else if e.parent().is_some_and(|d| d.join("kem_theo").is_dir()) { "cai" } else { "khac" }
}
/// Địa chỉ tải bản mới. Số bản do trang gửi lên nên chỉ nhận đúng dạng x.y.z.
pub fn noi_tai(kieu: &str, ban: &str) -> Option<String> {
    let so: Vec<&str> = ban.split('.').collect();
    if so.len() != 3 || !so.iter().all(|s| (1..=4).contains(&s.len()) && s.bytes().all(|c| c.is_ascii_digit())) { return None; }
    let kho = LIEN_KET[1].1;
    Some(match kieu {
        "portable" => format!("{kho}/releases/download/v{ban}/XuongFirmware-{ban}-portable.exe"),
        "cai" => format!("{kho}/releases/download/v{ban}/XuongFirmware-{ban}-setup.exe"),
        _ => format!("{kho}/releases/tag/v{ban}"),
    })
}

#[derive(Clone)]
struct Web { x: Arc<Xuong>, cong: Arc<AtomicU16> }

fn gui(ma: u16, loai: &str, b: impl Into<Body>, ban: Option<u64>) -> Response {
    let mut r = Response::new(b.into());
    *r.status_mut() = StatusCode::from_u16(ma).unwrap_or(StatusCode::INTERNAL_SERVER_ERROR);
    let h = r.headers_mut();
    h.insert(header::CACHE_CONTROL, HeaderValue::from_static("no-store"));
    h.insert(header::CONTENT_SECURITY_POLICY, HeaderValue::from_static(CSP));
    h.insert(header::X_CONTENT_TYPE_OPTIONS, HeaderValue::from_static("nosniff"));
    if !loai.is_empty() && let Ok(v) = HeaderValue::from_str(loai) { h.insert(header::CONTENT_TYPE, v); }
    if let Some(b) = ban { h.insert("x-ban", b.into()); }
    r
}
fn tra(ma: u16, v: &Value) -> Response { gui(ma, "application/json; charset=utf-8", v.to_string(), None) }

async fn tep(p: PathBuf, loai: &str) -> Kq<Response> {
    let Ok(f) = tokio::fs::File::open(&p).await else { return loi(404, "Không có tệp này") };
    let co = f.metadata().await?.len();
    let mut r = gui(200, loai, Body::from_stream(tokio_util::io::ReaderStream::with_capacity(f, 256 << 10)), None);
    r.headers_mut().insert(header::CONTENT_LENGTH, co.into());
    Ok(r)
}
async fn than(b: Body, toi: usize) -> Kq<Bytes> { to_bytes(b, toi).await.map_err(|_| Loi(413, "Tệp quá lớn".into())) }
/// Chép thẳng phần thân vào một tệp, không giữ cả tệp trong RAM.
async fn ghi_vao(b: Body, p: &PathBuf) -> Kq<()> {
    let mut f = tokio::fs::File::create(p).await?;
    let mut s = b.into_data_stream();
    while let Some(k) = s.next().await { f.write_all(&k.map_err(|_| Loi(400, "Việc gửi tệp bị ngắt".into()))?).await?; }
    f.flush().await?;
    Ok(())
}

async fn vao(State(w): State<Web>, q: Request) -> Response {
    let (p, b) = q.into_parts();
    let (la_get, duong) = (p.method == "GET", p.uri.path().to_string());
    if p.headers.get(header::HOST).and_then(|h| h.to_str().ok()) != Some(&format!("127.0.0.1:{}", w.cong.load(Ordering::Relaxed))) { return tra(403, &json!({ "loi": "Không nhận" })); }
    if !la_get && p.headers.get("x-xuong").and_then(|h| h.to_str().ok()) != Some(&w.x.ma) { return tra(403, &json!({ "loi": "Trang này đã cũ, hãy mở lại ứng dụng" })); }
    let u = Query::<Tham>::try_from_uri(&p.uri).map(|q| q.0).unwrap_or_default();
    match lam(&w.x, la_get, &duong, u, b).await { Ok(r) => r, Err(Loi(ma, s)) => tra(ma, &json!({ "loi": s })) }
}

async fn lam(x: &Arc<Xuong>, la_get: bool, duong: &str, u: Tham, than_q: Body) -> Kq<Response> {
    let lay = |k: &str| u.get(k).cloned().unwrap_or_default();
    let so = |k: &str| u.get(k).and_then(|v| v.parse::<i64>().ok()).unwrap_or(-1);
    let (s, id) = (x.clone(), lay("id"));
    /// Chạy một việc đọc ghi đĩa ngoài luồng phục vụ rồi trả JSON.
    macro_rules! dia { ($e:expr) => { chan(move || $e).await.map(|v: Value| tra(200, &v)) } }
    if la_get {
        if duong == "/" { let t = x.clone(); return chan(move || { t.tra_viec(); let (l, b) = kem::tinh("/").ok_or(Loi(500, "Thiếu tệp giao diện".into()))?; Ok(gui(200, l, String::from_utf8_lossy(&b).replace("__MA__", &t.ma), None)) }).await; }
        if let Some((l, b)) = kem::tinh(duong) { return Ok(gui(200, l, b, None)); }
        if let Some(t) = duong.strip_prefix("/chip/") { let t = t.to_string(); return chan(move || kem::chip_cho_trang(&s.goc, &t).map(|(l, b)| gui(200, l, b, None)).ok_or(Loi(404, "Không có tệp này".into()))).await; }
        return match duong {
            "/api/ung-dung" => Ok(tra(200, &json!({ "phienBan": env!("CARGO_PKG_VERSION"), "kieu": kieu_ung_dung(), "goc": x.goc, "pheps": PHEP_THU.map(|p| json!({ "ma": p.0, "ten": p.1 })) }))),
            "/api/thu-vien" => dia!(Ok(s.thu_vien())),
            "/api/fw" => dia!(s.mot_ban(&id)),
            "/api/may" => { let mut v = x.tin_may(); v["phien"] = x.phien.clone().into(); v["ao"] = x.ao.lock().await.as_ref().map_or(Value::Null, |a| json!({ "id": a.id, "ten": a.ten, "kieu": if a.nhanh.is_some() { "nhanh" } else { "chip" } })); Ok(tra(200, &v)) }
            "/api/chuan" => dia!(serde_json::from_slice(&kem::chuan(&s.goc)).map_err(|e| Loi(500, e.to_string()))),
            "/api/doi" => dia!(Ok(s.doi.xem())),
            "/api/thu" => dia!(s.thu()),
            "/api/thung" => dia!(Ok(s.ds_thung())),
            "/api/anh" => {
                let ma = lay("ma");
                if !PHEP_THU.iter().any(|p| p.0 == ma) || !la_id(&id) { return loi(404, "Không có tệp này"); }
                let log = u.contains_key("log");
                tep(x.lam.join(&id).join("kiem").join(format!("{ma}.{}", if log { "log" } else { "png" })), if log { "text/plain; charset=utf-8" } else { "image/png" }).await
            }
            // Ảnh flash và ảnh thẻ cho chip ảo chạy ngay trong trang.
            "/api/flash" => { let t = x.clone(); let i = id.clone(); chan(move || t.nhan(&t.tim(&i)?).map(|_| ())).await?; tep(x.flash_cua(&id), "application/octet-stream").await }
            "/api/the-chip" => { let t = x.clone(); let p = chan(move || if u.contains_key("mau") { t.the_mau() } else { t.the_cho_chip() }).await?; tep(p, "application/octet-stream").await }
            _ if duong.starts_with("/ao/") => {
                let a = match x.ao.lock().await.as_ref() { None => return loi(409, "Máy ảo chưa bật"), Some(a) => a.nhanh.clone() };
                let Some(a) = a else { return loi(409, "Bản này đang chạy ngay trong cửa sổ") };
                match duong {
                    "/ao/anh" => Ok(match a.anh(so("v")).await { Some((b, d)) => gui(200, "application/octet-stream", Bytes::from(d.to_vec()), Some(b)), None => gui(204, "", Body::empty(), None) }),
                    "/ao/tieng" => Ok(match a.tieng(so("tu")).await { Some((b, d)) => gui(200, "application/octet-stream", d, Some(b)), None => gui(204, "", Body::empty(), None) }),
                    "/ao/trang-thai" => Ok(tra(200, &a.trang_thai())),
                    _ => loi(404, "Không có trang này"),
                }
            }
            _ => loi(404, "Không có trang này"),
        };
    }
    match duong {
        "/api/them" => { let b = than(than_q, 80 << 20).await?; let t = u.get("ten").cloned().unwrap_or("firmware.bin".into()); dia!(s.them(&t, &b)) }
        "/api/bo" => dia!(s.bo(&id)),
        "/api/thung/xoa" => dia!(s.xoa_thung()),
        "/api/thung/tra" => { let m = lay("muc"); dia!(s.tra_thung(&m)) }
        "/api/lien-ket" => { if let Some(d) = LIEN_KET.iter().find(|l| l.0 == lay("toi")) { mo_thu_muc(std::path::Path::new(d.1)); } Ok(tra(200, &json!({}))) }
        "/api/ban-moi" => { let Some(d) = noi_tai(if u.contains_key("trang") { "khac" } else { kieu_ung_dung() }, &lay("ban")) else { return loi(400, "Số phiên bản không hợp lệ") }; mo_thu_muc(std::path::Path::new(&d)); Ok(tra(200, &json!({}))) }
        "/api/ban-moi/noi" => { if let Some(d) = std::env::current_exe().ok().as_deref().and_then(std::path::Path::parent) { mo_thu_muc(d); } Ok(tra(200, &json!({}))) }
        "/api/kiem" => dia!(s.dat_kiem(&id)),
        "/api/kiem/lay" => Ok(tra(200, &x.lay_viec())),
        "/api/kiem/nop" => { let b = than(than_q, 32 << 20).await?; let (m, p) = (lay("ma"), lay("phan")); if !la_id(&id) { return loi(404, "Không có bản này"); } dia!(s.nop(&id, &m, &p, &b)) }
        "/api/ao/mo" => x.mo_ao(&id, &lay("kieu")).await.map(|v| tra(200, &v)),
        "/api/ao/tat" => { x.tat_ao().await; Ok(tra(200, &json!({}))) }
        "/api/ao/the-moi" => { x.tat_ao().await; let _ = tokio::fs::remove_file(x.the_chip()).await; Ok(tra(200, &json!({}))) }
        // Trang nộp lại ảnh thẻ khi tắt chip ảo, để lần sau còn nguyên những gì firmware đã ghi.
        "/api/ao/cat-the" => { let t = x.the_chip().with_extension("tam"); ghi_vao(than_q, &t).await?; if tokio::fs::metadata(&t).await?.len() < 1 << 20 { return loi(400, "Ảnh thẻ không đủ"); } tokio::fs::rename(t, x.the_chip()).await?; Ok(tra(200, &json!({}))) }
        "/api/ao/mo-the" => dia!({ s.nap_the_nhanh()?; mo_thu_muc(&s.the_nhanh()); Ok(json!({})) }),
        "/api/thu/chay" => x.chay_lua(&lay("ten"), u.contains_key("chip")).await.map(|v| tra(200, &v)),
        "/api/thu/kiem" => x.kiem_lua(&lay("ten")).await.map(|v| tra(200, &v)),
        "/api/thu/vao-may" => { let t = lay("ten"); dia!(s.vao_may(&t)) }
        "/api/thu/bo" => { let t = lay("ten"); dia!(s.bo_lua(&t)) }
        "/api/thu/mo-noi" => { mo_thu_muc(&x.noi_thu()); Ok(tra(200, &json!({}))) }
        "/api/thu/noi" => { let p = u.get("noi").cloned(); dia!({
            // Có đường dẫn thì dùng luôn, không thì mở hộp chọn thư mục của Windows.
            let p = match p { Some(p) if p.is_empty() => Some(s.ngoai()), Some(p) => Some(PathBuf::from(p)), None => rfd::FileDialog::new().set_title("Chọn nơi cất tệp thử").set_directory(s.noi_thu()).pick_folder() };
            if let Some(p) = p { s.dat_noi_thu(&p)?; }
            s.thu()
        }) }
        "/api/may" => dia!(s.lam_may(u.get("lenh").map_or("", String::as_str), u.get("id").map(String::as_str), u.get("sao").map(String::as_str))),
        "/api/may/mo-sao" => { mo_thu_muc(&x.noi_sao()); Ok(tra(200, &json!({}))) }
        "/api/doi/moi" => dia!({ if u.get("noi").is_some_and(|n| n == "ao") { s.nap_the_nhanh()?; } s.doi.moi_viec(&u, &s.the_nhanh()) }),
        "/api/doi/gui" => { let (t, v) = (x.clone(), u.clone()); let f = chan(move || t.doi.cho_gui(&v)).await?; ghi_vao(than_q, &f).await?; Ok(tra(200, &json!({}))) }
        "/api/doi/chay" => dia!(s.doi.bat_dau(&u)),
        "/api/doi/doc" => dia!(s.doi.doc(&u)),
        "/api/doi/xet" => dia!(s.doi.xet(&u, &s.the_nhanh())),
        "/api/doi/nhe" => { let b = than(than_q, 8 << 20).await?; dia!(s.doi.nhe(&u, &s.the_nhanh(), &b)) }
        "/api/doi/xem-thu" => dia!(s.doi.xem_thu(&u, &s.the_nhanh())),
        "/api/doi/huy" => dia!(s.doi.huy(&u)),
        "/api/doi/don" => dia!(s.doi.don()),
        "/api/doi/mo" => dia!(s.doi.mo(&u, &s.the_nhanh())),
        "/ao/lenh" => {
            let q: Value = serde_json::from_slice(&than(than_q, 64 << 10).await?).map_err(|_| Loi(400, "Lệnh không đọc được".into()))?;
            let a = x.ao.lock().await.as_ref().and_then(|a| a.nhanh.clone());
            let Some(a) = a else { return loi(409, "Máy ảo chưa bật") };
            a.lenh(&q).await;
            Ok(gui(204, "", Body::empty(), None))
        }
        _ => loi(404, "Không có trang này"),
    }
}

/// Mở máy chủ; cổng cố định để cửa sổ nhớ cỡ và cách xếp, cổng bận thì lấy cổng khác. Trả về địa chỉ.
pub async fn mo(x: Arc<Xuong>, cong: u16) -> std::io::Result<String> {
    let l = match tokio::net::TcpListener::bind(("127.0.0.1", cong)).await { Ok(l) => l, Err(_) if cong != 0 => tokio::net::TcpListener::bind("127.0.0.1:0").await?, Err(e) => return Err(e) };
    let c = l.local_addr()?.port();
    let t = x.clone();
    std::thread::spawn(move || { t.don(); loop { t.quet_cong(); std::thread::sleep(std::time::Duration::from_millis(2000)); } });
    let app = axum::Router::new().fallback(vao).layer(axum::extract::DefaultBodyLimit::disable()).with_state(Web { x, cong: Arc::new(AtomicU16::new(c)) });
    tokio::spawn(async move { let _ = axum::serve(l, app).await; });
    Ok(format!("http://127.0.0.1:{c}/"))
}
