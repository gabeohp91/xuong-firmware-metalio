// Nén bộ chip ảo (7,4 MB) để đi kèm trong tệp chạy, và báo chỗ của giao diện cho bản đang phát triển.
use std::io::Write;
use std::path::Path;

fn main() {
    let day = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    let wasm = Path::new(&day).join("../../esp-emu-1.6.0/esp_emu_bg.wasm");
    println!("cargo:rerun-if-changed={}", wasm.display());
    println!("cargo:rerun-if-changed=build.rs");
    let ra = Path::new(&std::env::var("OUT_DIR").unwrap()).join("chip.gz");
    let mut z = flate2::write::GzEncoder::new(std::fs::File::create(ra).unwrap(), flate2::Compression::best());
    z.write_all(&std::fs::read(&wasm).unwrap_or_else(|e| panic!("thiếu {}: {e}", wasm.display()))).unwrap();
    z.finish().unwrap();
    if std::env::var("PROFILE").as_deref() == Ok("debug") { println!("cargo:rustc-env=XUONG_GIAO_DIEN={day}/../giao-dien"); }
}
