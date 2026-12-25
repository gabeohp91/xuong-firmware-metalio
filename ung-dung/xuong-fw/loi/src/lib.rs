//! Lõi Xưởng firmware 4 Plus. Vỏ cửa sổ (../src-tauri) chỉ gọi `tim_goc`, `Xuong::moi`, `web::mo`.
pub mod ao;
pub mod doi;
pub mod goi;
pub mod kem;
pub mod may;
pub mod nhan_dang;
pub mod thu;
pub mod web;
pub mod xuong;

use std::path::{Path, PathBuf};

/// Thư mục dữ liệu: nơi được chỉ định, hoặc dự án chứa tệp chạy, hoặc thư mục riêng của ứng dụng.
pub fn tim_goc(chi_dinh: Option<PathBuf>, exe: &Path) -> PathBuf {
    chi_dinh.or_else(|| exe.ancestors().skip(1).find(|d| d.join(r"3_output\ban_tot").is_dir()).map(Path::to_path_buf))
        .unwrap_or_else(|| PathBuf::from(std::env::var_os("LOCALAPPDATA").unwrap_or_default()).join("XuongFirmware"))
}
