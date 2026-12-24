fn main() {
    let mut w = tauri_build::WindowsAttributes::new();
    w = w.window_icon_path("icons/icon.ico");
    tauri_build::try_build(tauri_build::Attributes::new().windows_attributes(w)).expect("không dựng được vỏ cửa sổ");
}
