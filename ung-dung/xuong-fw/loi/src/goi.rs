//! Bản chạy thẳng: tệp chạy mang theo EDT-OS và thẻ mẫu ở cuối tệp, dữ liệu nằm trong thư mục cạnh nó.
//! Đuôi tệp: khối nén zlib, 8 byte độ dài khối, rồi 8 byte dấu nhận. Trong khối, mỗi tệp là: u16 độ dài tên, tên, u32 độ dài, nội dung.
//! Khối do `.source/pack/dong_bo_cai.py` ghép vào.
use std::io::{Error, ErrorKind, Read, Seek, SeekFrom};
use std::path::{Component, Path, PathBuf};

const DAU: &[u8; 8] = b"XUONGKEM";
pub const TEN_DU_LIEU: &str = "Xuong firmware - du lieu";

fn hong(s: &str) -> Error { Error::new(ErrorKind::InvalidData, s.to_string()) }

/// Khối nén ở cuối tệp chạy; bản cài thường thì không có.
fn khoi(exe: &Path) -> std::io::Result<Option<Vec<u8>>> {
    let mut f = std::fs::File::open(exe)?;
    let het = f.metadata()?.len();
    if het < 16 { return Ok(None); }
    f.seek(SeekFrom::End(-16))?;
    let mut d = [0u8; 16];
    f.read_exact(&mut d)?;
    if &d[8..] != DAU { return Ok(None); }
    let n = u64::from_le_bytes(d[..8].try_into().unwrap_or_default());
    if n > het - 16 { return Err(hong("Tệp tải về bị thiếu")); }
    f.seek(SeekFrom::Start(het - 16 - n))?;
    let mut b = vec![0; n as usize];
    f.read_exact(&mut b)?;
    Ok(Some(b))
}
pub fn la_ban_chay_thang(exe: &Path) -> bool { matches!(khoi(exe), Ok(Some(_)) | Err(_)) }

fn bung(b: &[u8], den: &Path) -> std::io::Result<()> {
    let mut d = Vec::new();
    flate2::read::ZlibDecoder::new(b).read_to_end(&mut d)?;
    let mut o = &d[..];
    fn lay<'a>(o: &mut &'a [u8], n: usize) -> std::io::Result<&'a [u8]> { if o.len() < n { return Err(hong("Phần đi kèm bị cụt")); } let (a, b) = o.split_at(n); *o = b; Ok(a) }
    while !o.is_empty() {
        let n = u16::from_le_bytes(lay(&mut o, 2)?.try_into().unwrap_or_default()) as usize;
        let ten = std::str::from_utf8(lay(&mut o, n)?).map_err(|_| hong("Tên tệp đi kèm hỏng"))?;
        if !Path::new(ten).components().all(|c| matches!(c, Component::Normal(_))) { return Err(hong("Tên tệp đi kèm không hợp lệ")); }
        let co = u32::from_le_bytes(lay(&mut o, 4)?.try_into().unwrap_or_default()) as usize;
        let f = den.join(ten);
        if let Some(c) = f.parent() { std::fs::create_dir_all(c)?; }
        std::fs::write(f, lay(&mut o, co)?)?;
    }
    Ok(())
}

/// Thư mục dữ liệu cạnh tệp chạy; chỗ đó không ghi được (ổ chỉ đọc, Program Files) thì None.
pub fn cho_du_lieu(exe: &Path) -> Option<PathBuf> {
    let d = exe.parent()?.join(TEN_DU_LIEU);
    std::fs::create_dir_all(&d).ok()?;
    let t = d.join(".thu");
    std::fs::write(&t, b"x").ok()?;
    let _ = std::fs::remove_file(t);
    Some(d)
}

/// Hướng dẫn và giấy phép (tệp .txt ở gốc khối) nằm ngay đầu thư mục dữ liệu, chỗ người dùng nhìn thấy.
fn giay_to(tu: &Path, den: &Path) -> std::io::Result<()> {
    for f in std::fs::read_dir(tu)?.flatten().map(|f| f.path()).filter(|f| f.extension().is_some_and(|d| d == "txt")) {
        if let Some(t) = f.file_name() { std::fs::copy(&f, den.join(t))?; }
    }
    Ok(())
}

/// Bung phần đi kèm vào thư mục dữ liệu. Mỗi bản ứng dụng chỉ làm một lần, nên thứ người dùng đã xoá không hiện lại ở lần mở sau.
pub fn nhan(exe: &Path, goc: &Path) -> std::io::Result<()> {
    let Some(b) = khoi(exe)? else { return Ok(()) };
    let (lam, bam) = (goc.join(r"2_process\xuong"), crate::nhan_dang::sha256(&b));
    let dau = lam.join("kem_theo.txt");
    if std::fs::read_to_string(&dau).is_ok_and(|x| x == bam) { return Ok(()); }
    std::fs::create_dir_all(&lam)?;
    let tam = lam.join("_dang_bung");
    let _ = std::fs::remove_dir_all(&tam);
    let r = bung(&b, &tam).and_then(|_| giay_to(&tam, goc)).and_then(|_| crate::xuong::Xuong::nhan_kem_theo(goc, &tam));
    let _ = std::fs::remove_dir_all(&tam);
    r?;
    std::fs::write(dau, bam)
}

#[cfg(test)]
mod thu {
    use super::*;
    use std::io::Write;

    fn exe_gia(d: &Path, ds: &[(&str, &[u8])]) -> PathBuf {
        let mut b = Vec::new();
        for (t, n) in ds { b.extend((t.len() as u16).to_le_bytes()); b.extend(t.as_bytes()); b.extend((n.len() as u32).to_le_bytes()); b.extend(*n); }
        let mut z = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::fast());
        z.write_all(&b).unwrap();
        let z = z.finish().unwrap();
        let f = d.join("x.exe");
        std::fs::write(&f, [b"MZ than tep".as_slice(), &z, &(z.len() as u64).to_le_bytes(), DAU].concat()).unwrap();
        f
    }
    fn nhap(t: &str) -> PathBuf { let d = std::env::temp_dir().join(format!("xuong_goi_{t}_{}", std::process::id())); let _ = std::fs::remove_dir_all(&d); std::fs::create_dir_all(&d).unwrap(); d }

    #[test]
    fn bung_mot_lan() {
        let d = nhap("bung");
        let e = exe_gia(&d, &[("HUONG_DAN.txt", b"chao"), ("the_mau/Anh/a.jpg", b"anh")]);
        assert!(la_ban_chay_thang(&e));
        let g = cho_du_lieu(&e).unwrap();
        nhan(&e, &g).unwrap();
        assert_eq!(std::fs::read(g.join("HUONG_DAN.txt")).unwrap(), b"chao");
        assert_eq!(std::fs::read(g.join(r"2_process\kg_the\Anh\a.jpg")).unwrap(), b"anh");
        std::fs::remove_file(g.join("HUONG_DAN.txt")).unwrap();
        nhan(&e, &g).unwrap();
        assert!(!g.join("HUONG_DAN.txt").exists(), "đã xoá thì không hiện lại");
        let _ = std::fs::remove_dir_all(d);
    }
    #[test]
    fn tu_choi_goi_hong() {
        let d = nhap("hong");
        let e = exe_gia(&d, &[("../ra_ngoai.txt", b"x")]);
        assert!(nhan(&e, &d.join("g")).is_err() && !d.join("ra_ngoai.txt").exists());
        std::fs::write(&e, b"MZ ban cai thuong, khong co khoi").unwrap();
        assert!(!la_ban_chay_thang(&e) && nhan(&e, &d.join("g")).is_ok());
        let _ = std::fs::remove_dir_all(d);
    }
}
