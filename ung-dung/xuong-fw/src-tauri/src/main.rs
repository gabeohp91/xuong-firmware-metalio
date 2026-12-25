//! Cửa sổ của Xưởng firmware. Không chứa nghiệp vụ: mở máy chủ nội bộ của xuong-loi rồi hiện trang của nó.
//!   --goc <thư mục>   dùng thư mục dữ liệu này
//!   --chay [N]        mở thẳng phần Giả lập với Bản tốt N (không ghi số thì bản mới nhất)
//!   --khong-cua-so    chỉ chạy máy chủ, in địa chỉ ra màn hình (để thử tự động)
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use std::io::Write;
use std::path::PathBuf;
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;
use tauri::{Manager, WebviewUrl, WebviewWindowBuilder, WindowEvent};
use xuong_loi::xuong::Xuong;

/// Bản cũ dùng 47184 nên hai bản mở cùng lúc được.
const CONG: u16 = 47185;

fn sau_co(ds: &[String], co: &str) -> Option<String> { ds.iter().position(|a| a == co).and_then(|i| ds.get(i + 1)).filter(|s| !s.starts_with("--")).cloned() }
fn phan_mo(ds: &[String]) -> String { if ds.iter().any(|a| a == "--chay") { sau_co(ds, "--chay").map_or("chay".into(), |n| format!("chay={n}")) } else { String::new() } }

/// Quá 3 giây mà cửa sổ web còn kẹt thì tự kết thúc, để lần mở sau không phải đổi cổng.
fn chot_thoat() {
    #[link(name = "kernel32")]
    unsafe extern "system" { fn GetCurrentProcess() -> isize; fn TerminateProcess(p: isize, ma: u32) -> i32; }
    std::thread::spawn(|| {
        std::thread::sleep(Duration::from_secs(3));
        // SAFETY: kết thúc chính tiến trình này, không còn việc ghi nào đang chạy.
        unsafe { TerminateProcess(GetCurrentProcess(), 0) };
    });
}

/// Hộp báo của Windows, dùng khi chưa có cửa sổ nào. Trả về true khi người dùng bấm OK.
fn hop_loi(s: &str, hoi: bool) -> bool {
    #[link(name = "user32")]
    unsafe extern "system" { fn MessageBoxW(h: isize, chu: *const u16, ten: *const u16, kieu: u32) -> i32; }
    let w = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<u16>>();
    let (chu, ten) = (w(s), w("Xưởng firmware"));
    // SAFETY: hai chuỗi kết thúc bằng 0 và còn sống tới khi hộp đóng.
    unsafe { MessageBoxW(0, chu.as_ptr(), ten.as_ptr(), 0x30 | u32::from(hoi)) == 1 }
}

fn mo(rt: &tokio::runtime::Runtime, goc: PathBuf, gia: Option<PathBuf>, cong: u16) -> std::io::Result<(Arc<Xuong>, String)> {
    let x = Arc::new(Xuong::moi(goc, gia)?);
    let u = rt.block_on(xuong_loi::web::mo(x.clone(), cong))?;
    Ok((x, u))
}

fn main() {
    let ds: Vec<String> = std::env::args().collect();
    let gia = std::env::var_os("XUONG_MAY_GIA").map(PathBuf::from);
    let exe = std::env::current_exe().unwrap_or_default();
    let thang = xuong_loi::goi::la_ban_chay_thang(&exe);  // bản chạy thẳng, không cài: dữ liệu nằm cạnh tệp chạy
    let chi = sau_co(&ds, "--goc").map(PathBuf::from).or_else(|| std::env::var_os("XUONG_GOC").map(PathBuf::from));
    let goc = xuong_loi::tim_goc(chi.or_else(|| if thang { xuong_loi::goi::cho_du_lieu(&exe) } else { None }), &exe);
    if thang && let Err(e) = xuong_loi::goi::nhan(&exe, &goc) { hop_loi(&format!("Phần đi kèm không mở được: {e}.\n\nHãy tải lại tệp ứng dụng. Nếu vẫn lỗi, kiểm tra ổ đĩa còn chỗ trống."), false); }
    if let Some(k) = std::env::current_exe().ok().and_then(|e| e.parent().map(|d| d.join("kem_theo"))).filter(|k| k.is_dir()) { let _ = Xuong::nhan_kem_theo(&goc, &k); }
    let nhat_ky = goc.join(r"2_process\xuong\crash.log");
    let cu = std::panic::take_hook();
    std::panic::set_hook(Box::new(move |e| {
        let _ = nhat_ky.parent().map(std::fs::create_dir_all);
        if let Ok(mut f) = std::fs::OpenOptions::new().create(true).append(true).open(&nhat_ky) { let _ = writeln!(f, "{} {} {e}", chrono::Local::now().format("%Y-%m-%d %H:%M:%S"), env!("CARGO_PKG_VERSION")); }
        cu(e);
    }));

    let Ok(rt) = tokio::runtime::Builder::new_multi_thread().enable_all().build() else { std::process::exit(1) };
    let an = ds.iter().any(|a| a == "--khong-cua-so");
    let cong = if an || gia.is_some() { 0 } else { CONG };
    if an {
        match mo(&rt, goc, gia, cong) { Ok((_, u)) => { println!("XUONG {u}"); let _ = std::io::stdout().flush(); loop { std::thread::park(); } } Err(e) => { eprintln!("{e}"); std::process::exit(1) } }
    }

    // Windows 11 và Windows 10 còn cập nhật đều có sẵn WebView2; thiếu nó thì cửa sổ không mở được mà cũng không báo gì.
    if tauri::webview_version().is_err() {
        if hop_loi("Máy tính này thiếu WebView2 của Microsoft, ứng dụng cần nó để hiện cửa sổ.\n\nBấm OK để mở trang tải miễn phí của Microsoft (chọn Evergreen Bootstrapper). Cài xong, mở lại ứng dụng.", true) {
            let _ = std::process::Command::new("explorer.exe").arg("https://developer.microsoft.com/microsoft-edge/webview2/").spawn();
        }
        std::process::exit(1);
    }
    let web = thang.then(|| goc.join(r"2_process\xuong\cua_so"));

    let xong = Arc::new(AtomicBool::new(false));
    let xong2 = xong.clone();
    let mut b = tauri::Builder::default();
    if gia.is_none() {  // máy giả là để thử, mở được nhiều cửa sổ
        b = b.plugin(tauri_plugin_single_instance::init(|app, ds, _| if let Some(w) = app.get_webview_window("main") {
            let _ = w.unminimize(); let _ = w.set_focus();
            let p = phan_mo(&ds);
            if !p.is_empty() { let _ = w.eval(format!("window.moChay && moChay({})", serde_json::json!(p))); }
        }));
    }
    let r = b.setup(move |app| {
        // Mở máy chủ ở đây, sau khi đã chắc đây là cửa sổ duy nhất.
        let (x, w) = match mo(&rt, goc, gia, cong) {
            Ok((x, u)) => { let u = format!("{u}#{}", phan_mo(&ds)); (Some(x), WebviewWindowBuilder::new(app, "main", WebviewUrl::External(u.trim_end_matches('#').parse()?))) }
            Err(e) => (None, WebviewWindowBuilder::new(app, "main", WebviewUrl::App("index.html".into())).initialization_script(format!("window.LY_DO = {};", serde_json::json!(e.to_string())))),
        };
        if let Some(x) = x { app.manage(x); }
        app.manage(rt);
        let du = app.primary_monitor().ok().flatten().is_some_and(|m| { let c = m.size().to_logical::<f64>(m.scale_factor()); c.width >= 1500. && c.height >= 1040. });
        let w = match web { Some(d) => w.data_directory(d), None => w };
        w.title("Xưởng firmware").disable_drag_drop_handler()
            .additional_browser_args("--disable-features=msWebOOUI,msPdfOOUI,msSmartScreenProtection,CanvasOopRasterization,SkiaGraphite --disable-gpu-rasterization --autoplay-policy=no-user-gesture-required --disable-background-networking --disable-component-update")
            .inner_size(1360., 960.).min_inner_size(560., 480.).center().maximized(!du).build()?;
        Ok(())
    }).on_window_event(move |w, e| match e {
        WindowEvent::CloseRequested { api, .. } => {
            let (Some(x), Some(v)) = (w.try_state::<Arc<Xuong>>(), w.get_webview_window("main")) else { return };
            if xong2.load(Ordering::SeqCst) { return; }
            api.prevent_close();
            // Rút giữa lúc ghi là máy không lên được, nên không cho đóng.
            if x.dang_ghi() { let _ = v.eval("bao('Đang ghi vào máy, chưa đóng được. Chờ xong đã.')"); return; }
            if xong2.swap(true, Ordering::SeqCst) { return; }
            let _ = v.hide();
            let _ = v.eval("window.truocKhiDong && truocKhiDong()");
            let (x, app) = (x.inner().clone(), w.app_handle().clone());
            std::thread::spawn(move || {
                let rt = app.state::<tokio::runtime::Runtime>();
                x.doi.tat();
                // Chip ảo nằm trong trang: chờ trang nộp lại ảnh thẻ rồi mới thoát.
                for _ in 0..50 { if !rt.block_on(async { x.ao.lock().await.as_ref().is_some_and(|a| a.nhanh.is_none()) }) { break; } std::thread::sleep(Duration::from_millis(100)); }
                rt.block_on(x.tat_ao());
                chot_thoat();
                app.exit(0);
            });
        }
        WindowEvent::Destroyed => chot_thoat(),
        _ => {}
    }).run(tauri::generate_context!());
    if let Err(e) = r { eprintln!("Không mở được cửa sổ: {e}"); std::process::exit(1); }
}
