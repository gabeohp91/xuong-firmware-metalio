//! Tệp đi kèm ứng dụng (giao diện, chip ảo) và vài câu hỏi với Windows.
use std::path::{Path, PathBuf};

macro_rules! giao_dien { ($($duong:literal, $tep:literal, $loai:literal;)*) => { [$(($duong, $tep, $loai, if cfg!(debug_assertions) { &[] as &[u8] } else { include_bytes!(concat!("../../giao-dien/", $tep)) }),)*] } }
const JS: &str = "text/javascript; charset=utf-8";
/// Tệp tĩnh của trang; ngoài danh sách này thì không phục vụ tệp nào. Bản đang phát triển đọc từ ổ đĩa để sửa là thấy ngay.
static TINH: [(&str, &str, &str, &[u8]); 15] = giao_dien! {
    "/", "trang.html", "text/html; charset=utf-8"; "/trang.js", "trang.js", "text/javascript; charset=utf-8"; "/trang.css", "trang.css", "text/css; charset=utf-8";
    "/phong_chu.css", "phong_chu.css", "text/css; charset=utf-8"; "/icon.ico", "icon.ico", "image/x-icon"; "/bieu_tuong.svg", "bieu_tuong.svg", "image/svg+xml";
    "/tho_ao.js", "tho_ao.js", "text/javascript; charset=utf-8"; "/tho_kiem.js", "tho_kiem.js", "text/javascript; charset=utf-8";
    "/chip/nen/fs.js", "nen/fs.js", "text/javascript; charset=utf-8"; "/chip/nen/path.js", "nen/path.js", "text/javascript; charset=utf-8"; "/chip/nen/module.js", "nen/module.js", "text/javascript; charset=utf-8";
    "/chip/nen/url.js", "nen/url.js", "text/javascript; charset=utf-8"; "/chip/nen/zlib.js", "nen/zlib.js", "text/javascript; charset=utf-8"; "/chip/nen/http.js", "nen/http.js", "text/javascript; charset=utf-8";
    "/chip/nen/chung.js", "nen/chung.js", "text/javascript; charset=utf-8";
};
pub fn tinh(duong: &str) -> Option<(&'static str, Vec<u8>)> {
    let (_, tep, loai, nhung) = TINH.iter().find(|t| t.0 == duong)?;
    let b = if cfg!(debug_assertions) { std::fs::read(Path::new(option_env!("XUONG_GIAO_DIEN").unwrap_or("")).join(tep)).ok()? } else { nhung.to_vec() };
    Some((loai, b))
}

const WASM: &str = "1_input/cong_cu/esp-emu-1.6.0/esp_emu_bg.wasm";
static CHIP: [(&str, &[u8]); 8] = [
    (".source/xuong/kiem_dinh.mjs", include_bytes!("../../../xuong/kiem_dinh.mjs")),
    (".source/bo_mach_ao/may_ao.mjs", include_bytes!("../../../bo_mach_ao/may_ao.mjs")), (".source/bo_mach_ao/linh_kien.mjs", include_bytes!("../../../bo_mach_ao/linh_kien.mjs")),
    (".source/bo_mach_ao/tam_nen.mjs", include_bytes!("../../../bo_mach_ao/tam_nen.mjs")), (".source/bo_mach_ao/tam_nen.json", include_bytes!("../../../bo_mach_ao/tam_nen.json")),
    (".source/bo_mach_ao/cua_so.mjs", include_bytes!("../../../bo_mach_ao/cua_so.mjs")),
    ("1_input/cong_cu/esp-emu-1.6.0/esp_emu.js", include_bytes!("../../../esp-emu-1.6.0/esp_emu.js")),
    ("1_input/cong_cu/esp-emu-1.6.0/esp_cosim_pb.js", include_bytes!("../../../esp-emu-1.6.0/esp_cosim_pb.js")),
];
/// Tệp của chip ảo và bộ kiểm: có trong dự án thì dùng bản đó, không thì dùng bản đi kèm.
pub fn tep_chip(goc: &Path, ten: &str) -> Option<Vec<u8>> {
    let kem = CHIP.iter().find(|c| c.0 == ten).map(|c| c.1);
    if kem.is_none() && ten != WASM { return None; }
    std::fs::read(goc.join(ten)).ok().or_else(|| match kem {
        Some(b) => Some(b.to_vec()),
        None => { use std::io::Read; let mut v = vec![]; flate2::read::GzDecoder::new(&include_bytes!(concat!(env!("OUT_DIR"), "/chip.gz"))[..]).read_to_end(&mut v).ok()?; Some(v) }
    })
}
/// Bản phục vụ cho trang: các mô-đun hệ thống được thay bằng bản đệm chạy trong trình duyệt.
pub fn chip_cho_trang(goc: &Path, ten: &str) -> Option<(&'static str, Vec<u8>)> {
    let b = tep_chip(goc, ten)?;
    if ten.ends_with(".wasm") { return Some(("application/wasm", b)); }
    if ten.ends_with(".json") { return Some(("application/json; charset=utf-8", b)); }
    if !ten.ends_with(".mjs") { return Some((JS, b)); }
    let mut s = String::from_utf8(b).ok()?;
    for m in ["fs", "path", "module", "url", "zlib", "http"] { s = s.replace(&format!("from '{m}'"), &format!("from '/chip/nen/{m}.js'")); }
    Some((JS, s.into_bytes()))
}
/// Bảng chuẩn thiết kế: bản trong dự án mới hơn thì dùng bản đó.
pub fn chuan(goc: &Path) -> Vec<u8> { std::fs::read(goc.join(".source/xuong/chuan.json")).unwrap_or_else(|_| include_bytes!("../../../xuong/chuan.json").to_vec()) }

/// Ảnh thẻ SD 72 MB (FAT32) chứa các tệp trong một thư mục, cho chip ảo dùng.
pub fn tao_the(tu: &Path, ra: &Path) -> std::io::Result<()> {
    let tam = ra.with_extension("tam");
    {
        let mut f = std::fs::OpenOptions::new().read(true).write(true).create(true).truncate(true).open(&tam)?;
        f.set_len(72 << 20)?;
        fatfs::format_volume(&mut f, fatfs::FormatVolumeOptions::new().fat_type(fatfs::FatType::Fat32).bytes_per_cluster(512).volume_label(*b"MAYDOCSACH "))?;
        let o = fatfs::FileSystem::new(&mut f, fatfs::FsOptions::new())?;
        fn chep<T: fatfs::ReadWriteSeek>(tu: &Path, d: &fatfs::Dir<T>) -> std::io::Result<()> {
            for e in std::fs::read_dir(tu)?.flatten() {
                let ten = e.file_name().to_string_lossy().into_owned();
                if e.file_type()?.is_dir() { chep(&e.path(), &d.create_dir(&ten)?)?; }
                else { std::io::copy(&mut std::fs::File::open(e.path())?, &mut d.create_file(&ten)?)?; }
            }
            Ok(())
        }
        if tu.is_dir() { chep(tu, &o.root_dir())?; }
        o.unmount()?;
        // Firmware chỉ gắn phân vùng số 1, nên ghi thêm mục phân vùng trỏ về chính ổ này (FAT32, bắt đầu ở sector 0).
        use std::io::{Seek, SeekFrom, Write};
        let mut muc = [0u8; 16];
        (muc[0], muc[4]) = (0x80, 0x0C);
        muc[12..].copy_from_slice(&((72u32 << 20) / 512).to_le_bytes());
        f.seek(SeekFrom::Start(446))?;
        f.write_all(&muc)?;
    }
    std::fs::rename(tam, ra)
}

/// Ghi một tệp vào ảnh thẻ SD có sẵn, không đụng tới tệp khác trong thẻ.
pub fn chep_vao_the(anh: &Path, thu_muc: &str, ten: &str, b: &[u8]) -> std::io::Result<()> {
    use std::io::Write;
    let mut f = std::fs::OpenOptions::new().read(true).write(true).open(anh)?;
    let o = fatfs::FileSystem::new(&mut f, fatfs::FsOptions::new())?;
    {
        let d = o.root_dir().create_dir(thu_muc)?;
        let mut t = d.create_file(ten)?;
        t.truncate()?;
        t.write_all(b)?;
        t.flush()?;
    }
    o.unmount()?;
    Ok(())
}

// ---------------------------------------------------------------- Windows
#[repr(C)]
struct BoNho { co: u32, tai: u32, so: [u64; 7] }
#[link(name = "kernel32")]
unsafe extern "system" {
    fn GlobalMemoryStatusEx(b: *mut BoNho) -> i32;
    fn GetLogicalDrives() -> u32;
    fn GetDriveTypeW(g: *const u16) -> u32;
    fn GetDiskFreeSpaceExW(g: *const u16, cho: *mut u64, tong: *mut u64, trong: *mut u64) -> i32;
    fn SetErrorMode(m: u32) -> u32;
}
fn rong(p: &Path) -> Vec<u16> { use std::os::windows::ffi::OsStrExt; p.as_os_str().encode_wide().chain([0]).collect() }
/// Byte RAM còn dùng được, đã xét cả phần Windows cam kết.
pub fn ram_trong() -> u64 {
    let mut b = BoNho { co: size_of::<BoNho>() as u32, tai: 0, so: [0; 7] };
    // SAFETY: cấu trúc đúng bố cục MEMORYSTATUSEX và đã ghi cỡ.
    if unsafe { GlobalMemoryStatusEx(&mut b) } == 0 { return 0; }
    b.so[1].min(b.so[3])
}
/// (còn trống, tổng) của ổ chứa đường dẫn.
pub fn cho_trong(p: &Path) -> Option<(u64, u64)> {
    let (g, mut a, mut b) = (rong(p), 0, 0);
    // SAFETY: chuỗi kết thúc bằng 0, hai con trỏ ra trỏ tới biến đang sống.
    (unsafe { GetDiskFreeSpaceExW(g.as_ptr(), &mut a, &mut b, std::ptr::null_mut()) } != 0).then_some((a, b))
}
/// Ổ tháo rời có dấu vết của máy đọc sách, hoặc thẻ còn trống; không bao giờ chọn ổ cố định.
pub fn o_the() -> Option<(PathBuf, String, u64, u64)> {
    // Để bộ thử dùng một thư mục thay cho thẻ thật.
    if let Some(g) = std::env::var_os("XUONG_O_THE").map(PathBuf::from) { return cho_trong(&g).map(|(a, b)| (g.clone(), "Thẻ giả".into(), a, b)); }
    // SAFETY: chỉ hỏi thông tin; SetErrorMode(1) để ổ trống thẻ không hiện hộp thoại của Windows.
    let mat = unsafe { SetErrorMode(1); GetLogicalDrives() };
    (0..26u8).filter(|i| mat >> i & 1 == 1).find_map(|i| {
        let ten = format!("{}:", (b'A' + i) as char);
        let g = PathBuf::from(format!("{ten}\\"));
        // SAFETY: chuỗi kết thúc bằng 0. 2 là ổ tháo rời.
        if unsafe { GetDriveTypeW(rong(&g).as_ptr()) } != 2 { return None; }
        let con: Vec<String> = std::fs::read_dir(&g).ok()?.flatten().map(|e| e.file_name().to_string_lossy().to_lowercase()).filter(|n| n != "system volume information" && n != "$recycle.bin").collect();
        if !con.is_empty() && !con.iter().any(|n| [".may", ".dpreader", "truyen", "tailieu", "books", ".crosspoint"].contains(&n.as_str())) { return None; }
        let (trong, tong) = cho_trong(&g)?;
        Some((g, ten, trong, tong))
    })
}
