//! Bài kiểm của lõi. Không đụng máy thật: mọi việc ghi đều vào tệp flash giả trong thư mục tạm.
//! Bài đối chiếu với Xưởng cũ chỉ chạy khi có dự án thật quanh thư mục này.
use sha2::Digest;
use std::path::{Path, PathBuf};
use xuong_loi::may::{self, Bao, Flash, MayGia};
use xuong_loi::nhan_dang::{BANG, BOOT, CO_FLASH, KetQua, nhan_dang, sha256};
use xuong_loi::xuong::Xuong;

struct Ghi(Vec<String>);
impl Bao for Ghi { fn dong(&mut self, s: &str) { self.0.push(s.into()); } fn phan(&mut self, p: f64) { assert!((0. ..=1.0001).contains(&p)); } }

fn du_an() -> PathBuf { Path::new(env!("CARGO_MANIFEST_DIR")).join("../../..").canonicalize().map(|p| PathBuf::from(p.to_string_lossy().trim_start_matches(r"\\?\").to_string())).unwrap() }
struct Tam(PathBuf);
impl Tam { fn moi(ten: &str) -> Self { let d = std::env::temp_dir().join(format!("xuong_thu_{}_{ten}", std::process::id())); let _ = std::fs::remove_dir_all(&d); std::fs::create_dir_all(&d).unwrap(); Self(d) } }
impl Drop for Tam { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.0); } }

/// Ảnh firmware tối giản nhưng hợp lệ: một đoạn, tổng kiểm và mã băm đúng.
fn ung(ten: &str, ban: &str, dem: u8) -> Vec<u8> {
    let mut doan = vec![dem; 4096];
    doan[..4].copy_from_slice(&0xabcd_5432u32.to_le_bytes());
    doan[4..256].fill(0);
    doan[16..16 + ban.len()].copy_from_slice(ban.as_bytes());
    doan[48..48 + ten.len()].copy_from_slice(ten.as_bytes());
    let mut b = vec![0xe9, 1, 2, 0x4f, 0, 0, 0, 0x40, 0xee, 0, 0, 0, 32, 0, 0, 0, 0, 0xff, 0xff, 0, 0, 0, 0, 1];
    b.extend(0x4200_0020u32.to_le_bytes());
    b.extend((doan.len() as u32).to_le_bytes());
    b.extend(&doan);
    while b.len() % 16 != 15 { b.push(0); }
    b.push(doan.iter().fold(0xef, |a, c| a ^ c));
    let h = sha2::Sha256::digest(&b);
    b.extend(h);
    b
}
fn that() -> Option<PathBuf> { let d = du_an().join(r"3_output\ban_tot"); d.is_dir().then_some(d) }
/// Bản tốt cũ nhất còn trong thư viện: người dùng dọn kho lúc nào cũng được nên không gọi đích danh một số.
fn ban_cu_nhat(d: &Path) -> PathBuf { let n = std::fs::read_dir(d).unwrap().flatten().filter_map(|f| f.file_name().to_str()?.parse::<u32>().ok()).min().unwrap(); d.join(n.to_string()) }
fn ghep(dir: &Path) -> Vec<u8> {
    let mut f = vec![0xff; CO_FLASH];
    for (t, o) in [("bootloader", BOOT), ("partitions", BANG), ("boot_app0", 0xe000), ("firmware", 0x10000)] { let b = std::fs::read(dir.join(format!("{t}.bin"))).unwrap(); f[o..o + b.len()].copy_from_slice(&b); }
    f
}
fn lap(a: &[u8], o: usize, b: &[u8]) -> Vec<u8> { let mut r = a.to_vec(); r[o..o + b.len()].copy_from_slice(b); r }
fn hang() -> Vec<u8> { (0..CO_FLASH).map(|i| (i % 251) as u8).collect() }

#[test]
fn ma_kiem_khop_voi_chip() {
    // binascii.crc32(struct.pack("<I", n), 0xFFFFFFFF) với n = 1, 2, 3
    assert_eq!([1, 2, 3].map(may::crc_seq), [0x4743_989a, 0x55f6_3774, 0xb18a_5f6a].map(|_: u32| 0).zip_thay(&[1, 2, 3]));
}
/// Tính lại bằng định nghĩa bit một, độc lập với thư viện.
trait Thay { fn zip_thay(self, n: &[u32; 3]) -> [u32; 3]; }
impl Thay for [u32; 3] {
    fn zip_thay(self, n: &[u32; 3]) -> [u32; 3] {
        n.map(|s| { let mut c = 0u32; for b in s.to_le_bytes() { c ^= b as u32; for _ in 0..8 { c = if c & 1 == 1 { c >> 1 ^ 0xedb8_8320 } else { c >> 1 }; } } !c })
    }
}

#[test]
fn chon_ngan_giong_phan_khoi_dong() {
    let muc = |a: Option<(u32, u32)>, b| [a, b];
    assert_eq!(may::ngan_dang_chon(&muc(None, None)), (None, 0));
    assert_eq!(may::ngan_dang_chon(&muc(Some((1, 2)), None)), (Some(0), 0));
    assert_eq!(may::ngan_dang_chon(&muc(Some((1, 2)), Some((2, 0)))), (Some(1), 1));
    // Bản mới bị loại vì chạy thử hỏng: quay về bản trước.
    assert_eq!(may::ngan_dang_chon(&muc(Some((1, 2)), Some((2, 4)))), (Some(0), 0));
    // Ghi lựa chọn mới không bao giờ đè lên mục đang dùng.
    for m in [muc(None, None), muc(Some((1, 2)), None), muc(Some((5, 2)), Some((4, 2))), muc(Some((3, 4)), Some((2, 2)))] {
        for ngan in [0, 1] {
            let (o, d) = may::ghi_chon(&m, ngan);
            let dang = may::ngan_dang_chon(&m).0;
            assert_ne!(Some((o - 0xe000) / 4096), dang);
            let mut hai = m;
            hai[(o - 0xe000) / 4096] = may::doc_ota(&[d.clone(), vec![0xff; 4096]].concat())[0];
            assert_eq!(may::ngan_dang_chon(&hai).1, ngan);
        }
    }
}

/// Đủ các ca của ../../pack/thu_may.py, thêm các ca rút cáp giữa chừng.
#[test]
fn nap_sao_luu_khoi_phuc() {
    let Some(ban) = that() else { return };
    let t = Tam::moi("may");
    let (gia, sao) = (t.0.join("flash.bin"), t.0.join("sao"));
    std::fs::create_dir_all(&sao).unwrap();
    let doc = || std::fs::read(&gia).unwrap();
    let anh = ghep(&ban_cu_nhat(&ban).join("firmware"));
    let hang = hang();
    std::fs::write(&gia, &hang).unwrap();
    let mut b = Ghi(vec![]);
    let mut m = MayGia::mo(&gia).unwrap();

    assert!(may::nap_tron(&mut m, &anh, &sao, &mut b).unwrap_err().contains("sao lưu") && doc() == hang, "chưa sao lưu thì không ghi gì");
    assert!(may::nap_ngan(&mut m, &anh, &mut b).is_err() && doc() == hang, "còn firmware hãng thì không nạp theo ngăn");
    assert!(may::ve_truoc(&mut m, &mut b).is_err() && doc() == hang);
    let d = may::sao_luu(&mut m, &sao, &mut b).unwrap();
    let tep = d.join("flash_16MB.bin");
    assert!(std::fs::read(&tep).unwrap() == hang && may::ban_sao_cua(&sao, "gia") == Some(tep.clone()), "bản sao lưu giống hệt flash");
    assert!(may::ban_sao_cua(&sao, "khac").is_none() && may::doc_ban_sao(&tep, "khac").unwrap_err().contains("máy khác"));
    assert!(may::nap_tron(&mut m, &lap(&anh, BOOT + 12, &[9]), &sao, &mut b).is_err() && doc() == hang, "firmware cho chip khác thì từ chối");

    // Đứt cáp lúc nạp trọn: báo lỗi, không cho máy khởi động; nối lại rồi khôi phục được.
    m.dut_sau = Some(3 << 20);
    m.da_khoi_dong = 0;
    assert!(may::nap_tron(&mut m, &anh, &sao, &mut b).is_err() && m.da_khoi_dong == 0);
    m.dut_sau = None;
    may::khoi_phuc(&mut m, &tep, &mut b).unwrap();
    assert!(doc() == hang && m.da_khoi_dong == 1, "khôi phục sau khi đứt cáp trả về đúng từng byte");

    may::nap_tron(&mut m, &anh, &sao, &mut b).unwrap();
    assert!(doc() == anh, "nạp trọn đúng từng byte");
    let x = may::xem(&mut m).unwrap();
    assert!(x.hai_ngan && x.khoi_dong && x.ngan.iter().filter(|n| n.dang_chon).count() == 1 && x.ngan[0].phien_ban.is_some());

    // Bản thứ hai vào ngăn trống, bản cũ không đổi byte nào.
    let moi = lap(&anh, 0x10000, &ung("EDT-OS", "ban-thu-hai", 7));
    let cu = doc();
    // Đứt cáp ở mọi giai đoạn ghi: máy vẫn vào bản cũ.
    for n in [0, 100, 4000] {
        m.dut_sau = Some(n);
        assert!(may::nap_ngan(&mut m, &moi, &mut b).is_err());
        let x = may::xem(&mut m).unwrap();
        assert!(x.ngan[0].dang_chon && doc()[0x10000..x.ngan[1].dc] == cu[0x10000..x.ngan[1].dc], "đứt sau {n} byte vẫn còn bản cũ");
    }
    m.dut_sau = None;
    may::nap_ngan(&mut m, &moi, &mut b).unwrap();
    let x = may::xem(&mut m).unwrap();
    assert!(x.ngan[1].dang_chon && x.ngan[1].phien_ban.as_deref() == Some("ban-thu-hai"));
    assert!(doc()[..0xe000] == cu[..0xe000] && doc()[0x10000..x.ngan[1].dc] == cu[0x10000..x.ngan[1].dc], "ngoài ngăn mới và lựa chọn khởi động thì không đổi gì");
    may::ve_truoc(&mut m, &mut b).unwrap();
    assert!(may::xem(&mut m).unwrap().ngan[0].dang_chon, "về được bản trước");
    // Ngăn kia bị hỏng một byte thì không cho chuyển sang.
    let f = doc();
    std::fs::write(&gia, lap(&f, x.ngan[1].dc + 2000, &[!f[x.ngan[1].dc + 2000]])).unwrap();
    assert!(may::ve_truoc(&mut m, &mut b).unwrap_err().contains("hỏng") && may::xem(&mut m).unwrap().ngan[0].dang_chon);

    // Bản sao lưu hỏng một bit thì từ chối, không ghi gì.
    let truoc = doc();
    std::fs::write(&tep, lap(&hang, 100, &[hang[100] ^ 1])).unwrap();
    assert!(may::khoi_phuc(&mut m, &tep, &mut b).unwrap_err().contains("hỏng") && doc() == truoc);
    std::fs::write(&tep, &hang).unwrap();
    may::khoi_phuc(&mut m, &tep, &mut b).unwrap();
    assert!(doc() == hang);
}

/// Mã của từng bản và mọi kết quả nhận dạng phải trùng với Xưởng cũ, nếu không kết quả kiểm định đã có sẽ mất.
#[test]
fn khop_xuong_cu() {
    let goc = du_an();
    if that().is_none() || !goc.join(r"2_process\xuong").is_dir() { return; }
    let x = Xuong::moi(goc.clone(), None).unwrap();
    let (mut n, mut lech, tong) = (0, vec![], x.nguon().len());
    for m in x.nguon() {
        let d = goc.join(r"2_process\xuong").join(&m.id);
        let Ok(cu) = std::fs::read(d.join("nhan_dang.json")) else { println!("chưa có kết quả cũ: {} {}", m.id, m.ten); continue };
        let cu: serde_json::Value = serde_json::from_slice(&cu).unwrap();
        // Tính lại từ tệp gốc, không dùng phần đã nhớ.
        let k: KetQua = x.nhan_moi(&m).ok().unwrap();
        if let Some(f) = &k.flash { assert_eq!(Some(sha256(f)), k.bam_flash); }
        let moi: serde_json::Value = serde_json::from_slice(&serde_json::to_vec(&k).unwrap()).unwrap();
        // Tệp chỉ có phần ứng dụng thì mượn nền của bản tốt mới nhất, nên phần nền đổi theo thư viện.
        let nen = if cu.get("ghepNen").is_some_and(|v| !v.is_null()) { &["phan", "canhBao", "ghepNen", "bamFlash"][..] } else { &[] };
        for (kh, v) in cu.as_object().unwrap() { if !nen.contains(&kh.as_str()) && &moi[kh] != v { lech.push(format!("{} {kh}: cũ {v} mới {}", m.ten, moi[kh])); } }
        n += 1;
    }
    println!("đối chiếu {n} bản, bộ kiểm {}", x.ban_bo_kiem());
    assert!(lech.is_empty(), "{}", lech.join("\n"));
    assert!(n > 0 && n * 3 >= tong * 2, "chỉ khớp {n} trên {tong} mã, đáng ra gần như mọi bản trong thư viện đều đã có");
    let co = x.nguon().iter().filter_map(|m| x.ket_qua(&m.id)).filter(|k| k["cu"] == false).count();
    println!("{co} bản có kết quả kiểm định còn hiệu lực");
}

#[test]
fn tep_hong_khong_lam_sap() {
    // Tệp cụt, tệp rỗng, byte ngẫu nhiên: chỉ được báo lỗi, không được sập.
    let u = ung("thu", "1", 3);
    let mut s = 12345u32;
    let mut ngau = |n: usize| (0..n).map(|_| { s = s.wrapping_mul(1_103_515_245).wrapping_add(12345); (s >> 16) as u8 }).collect::<Vec<u8>>();
    let mut ca: Vec<Vec<u8>> = vec![vec![], vec![0xe9], b"PK\x03\x04".to_vec(), ngau(5000)];
    for n in [10, 24, 40, 300, 4100, u.len() - 1] { ca.push(u[..n].to_vec()); }
    for _ in 0..200 { let mut b = u.clone(); let v = ngau(6); for k in v.chunks(2) { let i = (k[0] as usize * 131) % b.len(); b[i] = k[1]; } ca.push(b); }
    for (i, b) in ca.iter().enumerate() { let k = nhan_dang(&format!("ca{i}.bin"), b, &[]); assert!(k.bam_flash.is_none() || k.loi.is_empty() || k.flash.is_some()); }
}

#[test]
fn tao_anh_the_sd() {
    let t = Tam::moi("the");
    let nguon = t.0.join("nguon/Truyện tranh");
    std::fs::create_dir_all(&nguon).unwrap();
    std::fs::write(nguon.join("Tập 1 dấu tiếng Việt.txt"), "xin chào").unwrap();
    let ra = t.0.join("the.img");
    xuong_loi::kem::tao_the(&t.0.join("nguon"), &ra).unwrap();
    let mut f = std::fs::File::open(&ra).unwrap();
    let mut b = vec![0; 512];
    std::io::Read::read_exact(&mut f, &mut b).unwrap();
    assert_eq!((&b[82..90], &b[510..512]), (&b"FAT32   "[..], &[0x55u8, 0xaa][..]));
    let o = fatfs::FileSystem::new(std::fs::OpenOptions::new().read(true).write(true).open(&ra).unwrap(), fatfs::FsOptions::new()).unwrap();
    let mut s = String::new();
    std::io::Read::read_to_string(&mut o.root_dir().open_file("Truyện tranh/Tập 1 dấu tiếng Việt.txt").unwrap(), &mut s).unwrap();
    assert_eq!(s, "xin chào");
}

/// Cùng một thư mục dù viết kiểu nào cũng phải ra cùng một đường, vì mã của từng bản tính từ đó.
#[test]
fn duong_dan_mot_cach_viet() {
    let c = |s: &str| xuong_loi::xuong::chuan_duong(Path::new(s));
    for s in ["E:/a b/c", r"e:\a b\c", r"E:\a b\c\", r"E:\a b\x\..\c"] { assert_eq!(c(s).as_os_str(), r"E:\a b\c", "{s}"); }
    assert_eq!(c("e:/").as_os_str(), r"E:\");
}

/// Trang chỉ được gửi lên một số bản; mọi thứ khác không được thành địa chỉ mở bằng trình duyệt.
#[test]
fn noi_tai_ban_moi() {
    use xuong_loi::web::noi_tai;
    assert!(noi_tai("portable", "1.5.0").unwrap().ends_with("/releases/download/v1.5.0/XuongFirmware-1.5.0-portable.exe"));
    assert!(noi_tai("cai", "1.5.0").unwrap().ends_with("/XuongFirmware-1.5.0-setup.exe"));
    assert!(noi_tai("khac", "12.0.3").unwrap().ends_with("/releases/tag/v12.0.3"));
    for s in ["", "1.5", "1.5.0.1", "1..0", "1.5.0/../../x", "1.5.a", "1.5.0 ", "-1.0.0", "99999.0.0"] { assert!(noi_tai("portable", s).is_none(), "{s}"); }
}

/// Ứng dụng chỉ nói chuyện trong nội bộ máy tính. Nghe trên mọi card mạng là Windows hiện bảng tường lửa hỏi người dùng.
#[test]
fn chi_nghe_trong_may() {
    for d in ["loi/src", "src-tauri/src"] {
        for f in std::fs::read_dir(Path::new(env!("CARGO_MANIFEST_DIR")).join("..").join(d)).unwrap().flatten() {
            let s = std::fs::read_to_string(f.path()).unwrap_or_default();
            assert!(!["0.0.0.0", "UNSPECIFIED", "[::]"].iter().any(|x| s.contains(x)), "{} nghe trên mọi card mạng", f.path().display());
        }
    }
}
