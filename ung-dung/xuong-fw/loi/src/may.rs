//! Sao lưu, nạp, khôi phục và cứu máy Metalio E-Ink 4 Plus qua cáp USB. Chuyển từ ../pack/may.py.
//! Hai nguyên tắc: ghi xong phải đọc lại đúng từng byte mới cho máy khởi động; ngăn đang chạy tốt không bao giờ bị ghi đè khi nạp theo ngăn.
use crate::nhan_dang::{BANG, BOOT, CHIP_DUNG, CO_FLASH, doc_bang, sha256, u32l};
use md5::Digest as _;
use serde::Serialize;
use std::path::{Path, PathBuf};
use std::time::Duration;

pub const OTADATA: usize = 0xe000;
pub const NGAN: [usize; 2] = [0x10000, 0x7c0000];
pub const CO_NGAN: usize = 0x7b0000;
const TRANG: usize = 0x1000;
const KHOI_DOC: usize = 0x100000;
/// Khối 1 MiB hay đứt cổng lúc đối chiếu mã băm (gặp trên máy thật 24/12/2026).
const KHOI_GHI: usize = 0x40000;
const LAN_THU: u32 = 8;

type Kq<T> = Result<T, String>;

/// Nơi việc đang làm báo ra ngoài: từng dòng nhật ký và phần đã xong (0 đến 1).
pub trait Bao {
    fn dong(&mut self, s: &str);
    fn phan(&mut self, p: f64);
}

/// Chỉ giữ dấu vân tay để nhận ra đúng máy, không ghi mã phần cứng ra tệp.
pub fn van_tay(mac: &str) -> String { sha256(mac.to_lowercase().as_bytes())[..10].to_string() }

pub trait Flash {
    fn ma(&self) -> &str;
    fn doc(&mut self, dc: usize, dai: usize) -> Kq<Vec<u8>>;
    fn ghi(&mut self, dc: usize, d: &[u8]) -> Kq<()>;
    /// Mã MD5 do chính máy tính trên flash của nó, độc lập với đường truyền đọc.
    fn bam(&mut self, dc: usize, dai: usize) -> Kq<[u8; 16]>;
    /// Cho máy chạy lại firmware. Không gọi thì máy ở nguyên chế độ nạp.
    fn khoi_dong(&mut self) -> Kq<()>;
}

// ---------------------------------------------------------------- máy giả: một tệp flash, để thử
pub struct MayGia { tep: PathBuf, /// Còn bao nhiêu byte thì "rút cáp"; để thử đứt giữa chừng.
    pub dut_sau: Option<usize>, pub da_khoi_dong: u32 }
impl MayGia {
    pub fn mo(tep: &Path) -> Kq<Self> {
        if std::fs::metadata(tep).map(|m| m.len()).unwrap_or(0) != CO_FLASH as u64 { return Err("tệp flash giả phải đúng 16 MiB".into()); }
        Ok(Self { tep: tep.into(), dut_sau: None, da_khoi_dong: 0 })
    }
}
impl Flash for MayGia {
    fn ma(&self) -> &str { "gia" }
    fn doc(&mut self, dc: usize, dai: usize) -> Kq<Vec<u8>> {
        use std::io::{Read, Seek, SeekFrom};
        let mut f = std::fs::File::open(&self.tep).map_err(|e| e.to_string())?;
        let mut r = vec![0; dai];
        f.seek(SeekFrom::Start(dc as u64)).and_then(|_| f.read_exact(&mut r)).map_err(|e| e.to_string())?;
        Ok(r)
    }
    fn ghi(&mut self, dc: usize, d: &[u8]) -> Kq<()> {
        use std::io::{Seek, SeekFrom, Write};
        let n = self.dut_sau.map_or(d.len(), |c| c.min(d.len()));
        let mut f = std::fs::OpenOptions::new().write(true).open(&self.tep).map_err(|e| e.to_string())?;
        f.seek(SeekFrom::Start(dc as u64)).and_then(|_| f.write_all(&d[..n])).map_err(|e| e.to_string())?;
        if let Some(c) = &mut self.dut_sau { *c -= n; if n < d.len() { return Err("mất kết nối với máy".into()); } }
        Ok(())
    }
    fn bam(&mut self, dc: usize, dai: usize) -> Kq<[u8; 16]> { Ok(md5::Md5::digest(self.doc(dc, dai)?).into()) }
    fn khoi_dong(&mut self) -> Kq<()> { self.da_khoi_dong += 1; Ok(()) }
}

// ---------------------------------------------------------------- máy thật
use espflash::connection::{Connection, ResetAfterOperation, ResetBeforeOperation};
use espflash::flasher::{FlashSize, Flasher};
use espflash::target::{Chip, ProgressCallbacks};
use serialport::{SerialPortType, UsbPortInfo};

struct Im;
impl ProgressCallbacks for Im {
    fn init(&mut self, _: u32, _: usize) {}
    fn update(&mut self, _: usize) {}
    fn verifying(&mut self) {}
    fn finish(&mut self, _: bool) {}
}

pub struct MayThat { cong: String, usb: UsbPortInfo, ma: String, noi: Option<Flasher>, pub dut: u32 }
impl MayThat {
    pub fn mo(cong: &str) -> Kq<Self> {
        let usb = serialport::available_ports().map_err(|e| e.to_string())?.into_iter().find(|p| p.port_name == cong)
            .and_then(|p| match p.port_type { SerialPortType::UsbPort(u) => Some(u), _ => None }).ok_or("không còn thấy máy trên cổng USB")?;
        let mut m = Self { cong: cong.into(), usb, ma: String::new(), noi: None, dut: 0 };
        let (mac, co) = m.thu(|f| {
            let t = f.device_info()?;
            Ok((t.mac_address.clone(), f.flash_detect()?.unwrap_or(t.flash_size)))
        })?;
        if co != FlashSize::_16Mb { return Err(format!("flash của máy không phải 16 MB ({co})")); }
        m.ma = van_tay(&mac.ok_or("không đọc được mã máy")?);
        Ok(m)
    }
    fn ket_noi(&self) -> Result<Flasher, String> {
        let s = serialport::new(&self.cong, 115_200).flow_control(serialport::FlowControl::None).timeout(Duration::from_secs(3)).open_native()
            .map_err(|e| format!("không mở được cổng {}: {e}. Có thể chương trình khác đang dùng cổng này", self.cong))?;
        // Ở nguyên chế độ nạp giữa các bước, nên máy không bao giờ khởi động vào một ảnh ghi dở.
        let c = Connection::new(s, self.usb.clone(), ResetAfterOperation::NoResetNoStub, ResetBeforeOperation::DefaultReset, 115_200);
        Flasher::connect(c, true, true, true, Some(Chip::Esp32s31), None).map_err(|e| match e {
            espflash::Error::ChipMismatch(_, co) => format!("chip đang cắm là {co}, đây không phải Metalio E-Ink 4 Plus"),
            e => format!("không vào được chế độ nạp: {e}"),
        })
    }
    /// Làm một bước; đứt cổng thì nối lại rồi làm lại đúng bước đó.
    fn thu<T>(&mut self, mut viec: impl FnMut(&mut Flasher) -> Result<T, espflash::Error>) -> Kq<T> {
        let mut loi = String::new();
        for lan in 0..LAN_THU {
            if lan > 0 { self.dut += 1; std::thread::sleep(Duration::from_secs(2)); }
            if self.noi.is_none() {
                match self.ket_noi() { Ok(f) => self.noi = Some(f), Err(e) => { if e.contains("không phải Metalio") { return Err(e); } loi = e; continue; } }
            }
            match viec(self.noi.as_mut().expect("vừa nối")) { Ok(x) => return Ok(x), Err(e) => { loi = format!("mất kết nối giữa chừng: {e}"); self.noi = None; } }
        }
        Err(loi)
    }
}
impl Flash for MayThat {
    fn ma(&self) -> &str { &self.ma }
    fn doc(&mut self, dc: usize, dai: usize) -> Kq<Vec<u8>> {
        // Thư viện chỉ đọc ra tệp: dùng tệp tạm rồi xoá ngay, vì trong đó có thể có mật khẩu Wi-Fi.
        let t = std::env::temp_dir().join(format!("xuong_fw_{}_{dc:x}.bin", std::process::id()));
        let r = self.thu(|f| f.read_flash(dc as u32, dai as u32, 0x1000, 64, t.clone())).and_then(|()| std::fs::read(&t).map_err(|e| e.to_string()));
        let _ = std::fs::remove_file(&t);
        r.and_then(|r| if r.len() == dai { Ok(r) } else { Err(format!("khối ở {dc:#x} đọc thiếu")) })
    }
    fn ghi(&mut self, dc: usize, d: &[u8]) -> Kq<()> { self.thu(|f| f.write_bin_to_flash(dc as u32, d, &mut Im)) }
    fn bam(&mut self, dc: usize, dai: usize) -> Kq<[u8; 16]> { self.thu(|f| f.checksum_md5(dc as u32, dai as u32)).map(|x| x.to_be_bytes()) }
    fn khoi_dong(&mut self) -> Kq<()> {
        self.thu(|f| f.connection().reset())?;
        self.noi = None;
        Ok(())
    }
}

// ---------------------------------------------------------------- hai ngăn firmware
pub fn crc_seq(seq: u32) -> u32 {
    // Giống esp_rom_crc32_le(UINT32_MAX, &seq, 4) và binascii.crc32(seq, 0xFFFFFFFF).
    let mut h = crc32fast::Hasher::new_with_initial(u32::MAX);
    h.update(&seq.to_le_bytes());
    h.finalize()
}
fn muc_ota(seq: u32, tt: u32) -> Vec<u8> {
    let mut v = vec![0xff; TRANG];
    v[..4].copy_from_slice(&seq.to_le_bytes());
    v[24..28].copy_from_slice(&tt.to_le_bytes());
    v[28..32].copy_from_slice(&crc_seq(seq).to_le_bytes());
    v
}
type Muc = [Option<(u32, u32)>; 2];
/// (số thứ tự, trạng thái) của hai mục otadata; None nếu mục trống hoặc sai mã kiểm.
pub fn doc_ota(d: &[u8]) -> Muc {
    [0, TRANG].map(|o| { let (s, t, c) = (u32l(d, o), u32l(d, o + 24), u32l(d, o + 28)); (s != u32::MAX && c == crc_seq(s)).then_some((s, t)) })
}
/// (mục đang dùng, ngăn sẽ khởi động); giống cách phần khởi động chọn.
pub fn ngan_dang_chon(m: &Muc) -> (Option<usize>, usize) {
    m.iter().enumerate().filter_map(|(i, x)| x.filter(|x| x.0 > 0 && x.1 != 3 && x.1 != 4).map(|x| (x.0, i))).max().map_or((None, 0), |(s, i)| (Some(i), (s as usize - 1) % 2))
}
/// Phần cần ghi để lần tới khởi động thử `ngan`; mục đang dùng không bị đụng tới.
pub fn ghi_chon(m: &Muc, ngan: usize) -> (usize, Vec<u8>) {
    let (dang, _) = ngan_dang_chon(m);
    let mut seq = dang.and_then(|i| m[i]).map_or(0, |x| x.0) + 1;
    while (seq as usize - 1) % 2 != ngan { seq += 1; }
    (OTADATA + if dang == Some(0) { TRANG } else { 0 }, muc_ota(seq, 0))
}
/// (dự án, phiên bản) trong 512 byte đầu của ảnh firmware; None nếu ngăn trống.
pub fn phien_ban(d: &[u8]) -> Option<(String, String)> {
    if d[0] != 0xe9 || u32l(d, 32) != 0xabcd_5432 { return None; }
    let s = |o: usize| { let v = &d[o..o + 32]; String::from_utf8_lossy(&v[..v.iter().position(|c| *c == 0).unwrap_or(32)]).into_owned() };
    Some((s(80), s(48)))
}

// ---------------------------------------------------------------- lệnh
#[derive(Debug, Clone, Serialize)]
pub struct NganMay { pub ten: String, pub phu: u8, pub dc: usize, pub phien_ban: Option<String>, pub du_an: Option<String>, pub dang_chon: bool, pub trang_thai: Option<&'static str> }
#[derive(Debug, Clone, Serialize)]
pub struct TinMay {
    pub may: String, pub ngan: Vec<NganMay>,
    /// Hai ngăn đúng chỗ của EDT-OS: nạp theo ngăn được, bản đang chạy giữ nguyên.
    pub hai_ngan: bool,
    /// Phần khởi động còn đọc được không; mất phần này thì phải khôi phục hoặc nạp trọn.
    pub khoi_dong: bool,
}

/// Đọc bảng phân vùng thật trên máy, nên nhận ra firmware của mọi nhà. Không ghi gì.
pub fn xem(m: &mut dyn Flash) -> Kq<TinMay> {
    let d = m.doc(BANG, 0x8000)?;
    let ds = doc_bang(&d, 0).map(|b| b.ds).unwrap_or_default();
    let ota = ds.iter().find(|p| p.la_otadata() && p.dc >= BANG && p.dc <= 0xe000).map(|p| doc_ota(&d[p.dc - BANG..p.dc - BANG + 2 * TRANG]));
    let mut o: Vec<_> = ds.iter().filter(|p| p.la_ngan_ota()).collect();
    o.sort_by_key(|p| p.phu);
    let muc = ota.unwrap_or([None, None]);
    let (dang, _) = ngan_dang_chon(&muc);
    let chon = match dang.and_then(|i| muc[i]) {
        Some((s, _)) if !o.is_empty() => Some(o[(s as usize - 1) % o.len()].dc),
        _ => ds.iter().find(|p| p.loai == 0 && p.phu == 0).or(o.first().copied()).map(|p| p.dc),
    };
    let mut ngan = vec![];
    for p in ds.iter().filter(|p| p.loai == 0 && p.dc + 512 <= CO_FLASH) {
        let b = phien_ban(&m.doc(p.dc, 512)?);
        let tt = o.iter().position(|q| q.dc == p.dc).and_then(|k| muc.iter().flatten().filter(|x| (x.0 as usize).wrapping_sub(1) % o.len() == k).max()).map(|x| match x.1 {
            0 => "mới, chờ chạy thử", 1 => "đang chạy thử", 2 => "đã chạy tốt", 3 | 4 => "bị loại vì chạy thử hỏng", _ => "chưa đánh dấu" });
        ngan.push(NganMay { ten: p.ten.clone(), phu: p.phu, dc: p.dc, dang_chon: chon == Some(p.dc), trang_thai: tt, phien_ban: b.as_ref().map(|x| x.1.clone()), du_an: b.map(|x| x.0) });
    }
    let hai_ngan = o.len() == 2 && [0, 1].iter().all(|i| o[*i].dc == NGAN[*i] && o[*i].co == CO_NGAN) && ds.iter().any(|p| p.la_otadata() && p.dc == OTADATA);
    let kd = m.doc(BOOT, 32)?;
    Ok(TinMay { may: m.ma().into(), ngan, hai_ngan, khoi_dong: kd[0] == 0xe9 && u16::from_le_bytes([kd[12], kd[13]]) == CHIP_DUNG })
}

fn doc_dai(m: &mut dyn Flash, dc: usize, dai: usize, bao: &mut dyn Bao, tu: f64, den: f64) -> Kq<Vec<u8>> {
    let mut r = Vec::with_capacity(dai);
    while r.len() < dai {
        let n = KHOI_DOC.min(dai - r.len());
        r.extend(m.doc(dc + r.len(), n)?);
        bao.phan(tu + (den - tu) * r.len() as f64 / dai as f64);
    }
    Ok(r)
}

/// Chép toàn bộ 16 MiB ra tệp rồi bắt chính máy tính mã băm từng khối để đối chiếu. Trả về thư mục bản sao.
pub fn sao_luu(m: &mut dyn Flash, noi: &Path, bao: &mut dyn Bao) -> Kq<PathBuf> {
    bao.dong("Đọc 16 MB trong máy");
    let a = doc_dai(m, 0, CO_FLASH, bao, 0., 0.9)?;
    bao.dong("Đối chiếu với mã kiểm do máy tự tính");
    for (i, k) in a.chunks(KHOI_DOC).enumerate() {
        if m.bam(i * KHOI_DOC, k.len())? != <[u8; 16]>::from(md5::Md5::digest(k)) { return Err("bản vừa đọc không khớp với máy; đổi cáp hoặc cổng USB rồi làm lại".into()); }
        bao.phan(0.9 + 0.1 * (i + 1) as f64 / 16.);
    }
    if a.iter().all(|c| *c == 0xff) { return Err("flash đọc ra toàn trống, bản sao lưu này vô dụng".into()); }
    let luc = chrono::Local::now().format("%Y%m%d_%H%M%S").to_string();
    // Ghi vào thư mục tạm rồi mới đổi tên: bản sao lưu hoặc trọn vẹn, hoặc không có.
    let (tam, dich) = (noi.join(format!(".dang_{luc}")), noi.join(format!("{luc}_{}", m.ma())));
    let tin = serde_json::json!({ "may": m.ma(), "luc": luc, "sha256": sha256(&a) });
    std::fs::create_dir_all(&tam).and_then(|()| std::fs::write(tam.join("flash_16MB.bin"), &a)).and_then(|()| std::fs::write(tam.join("thong_tin.json"), format!("{tin:#}")))
        .map_err(|e| format!("không ghi được bản sao lưu: {e}"))?;
    if std::fs::read(tam.join("flash_16MB.bin")).map(|b| sha256(&b)).ok().as_deref() != tin["sha256"].as_str() { return Err("tệp vừa ghi ra ổ đĩa đọc lại không đúng; kiểm tra ổ đĩa".into()); }
    std::fs::rename(&tam, &dich).map_err(|e| e.to_string())?;
    bao.dong("Đã sao lưu. Tệp có thể chứa mật khẩu Wi-Fi: đừng gửi cho người khác.");
    Ok(dich)
}

#[derive(serde::Deserialize)]
struct TinSao { may: String, sha256: String }
/// Đọc một bản sao lưu, chỉ trả về khi nguyên vẹn và đúng của máy này.
pub fn doc_ban_sao(tep: &Path, ma: &str) -> Kq<Vec<u8>> {
    let d = std::fs::read(tep).map_err(|e| format!("không đọc được bản sao lưu: {e}"))?;
    if d.len() != CO_FLASH { return Err("bản sao lưu phải đúng 16 MiB".into()); }
    let t: TinSao = std::fs::read(tep.with_file_name("thong_tin.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).ok_or("không thấy tệp thông tin cạnh bản sao lưu nên không kiểm được")?;
    if sha256(&d) != t.sha256 { return Err("tệp sao lưu đã bị hỏng (sai mã băm)".into()); }
    if t.may != ma { return Err("bản sao lưu này là của máy khác".into()); }
    Ok(d)
}
/// Bản sao lưu nguyên vẹn mới nhất của đúng máy này.
pub fn ban_sao_cua(noi: &Path, ma: &str) -> Option<PathBuf> {
    let mut v: Vec<PathBuf> = std::fs::read_dir(noi).ok()?.flatten().map(|e| e.path().join("flash_16MB.bin")).collect();
    v.sort();
    v.into_iter().rev().find(|p| doc_ban_sao(p, ma).is_ok())
}

/// Ghi xong đọc lại, so từng byte. Đúng hết mới cho máy khởi động; sai thì máy ở nguyên chế độ nạp.
fn ghi_chac(m: &mut dyn Flash, dc: usize, d: &[u8], bao: &mut dyn Bao, tu: f64, den: f64) -> Kq<()> {
    let (khoi, giua) = (d.len().div_ceil(KHOI_GHI), tu + (den - tu) * 0.65);
    for (i, k) in d.chunks(KHOI_GHI).enumerate() {
        m.ghi(dc + i * KHOI_GHI, k)?;
        bao.phan(tu + (giua - tu) * (i + 1) as f64 / khoi as f64);
    }
    bao.dong("Ghi xong, đọc lại để đối chiếu");
    if doc_dai(m, dc, d.len(), bao, giua, den)? != d { return Err(format!("đọc lại vùng {dc:#x} không khớp")); }
    bao.dong("Đọc lại đúng từng byte");
    Ok(())
}

/// Ghi firmware vào ngăn đang trống, bản đang chạy giữ nguyên. `anh` là ảnh 16 MB đã kiểm định; chỉ lấy ngăn đầu của nó.
/// Firmware ghi xong mới đổi lựa chọn: đứt cáp giữa chừng thì máy vẫn vào bản cũ.
pub fn nap_ngan(m: &mut dyn Flash, anh: &[u8], bao: &mut dyn Bao) -> Kq<()> {
    let co = crate::nhan_dang::doc_anh(&anh[..NGAN[0] + CO_NGAN], NGAN[0]).filter(|a| a.hong.is_none() && a.chip == Some(CHIP_DUNG)).and_then(|a| a.co).ok_or("bản này không có firmware ở ngăn đầu")?;
    let fw = &anh[NGAN[0]..NGAN[0] + co];
    if m.doc(BANG, 0xc00)? != anh[BANG..BANG + 0xc00] { return Err("máy chưa theo bố cục hai ngăn của bản này; hãy nạp trọn máy".into()); }
    let muc = doc_ota(&m.doc(OTADATA, 2 * TRANG)?);
    let (_, ngan) = ngan_dang_chon(&muc);
    let Some(cu) = phien_ban(&m.doc(NGAN[ngan], 512)?) else { return Err("ngăn đang chọn không có firmware hợp lệ; hãy khôi phục máy trước".into()) };
    let moi = phien_ban(fw).map(|x| x.1).unwrap_or_default();
    bao.dong(&format!("Ghi {moi} vào ngăn {}, bản {} ở ngăn {} giữ nguyên", 2 - ngan, cu.1, ngan + 1));
    ghi_chac(m, NGAN[1 - ngan], fw, bao, 0.02, 0.96)?;
    let (o, d) = ghi_chon(&muc, 1 - ngan);
    m.ghi(o, &d)?;
    if m.doc(o, TRANG)? != d { return Err("không đổi được lựa chọn khởi động; máy vẫn vào bản cũ".into()); }
    m.khoi_dong()?;
    bao.dong("Xong. Máy khởi động thử bản mới; nếu nó sập trước khi ổn định thì lần bật sau tự về bản cũ.");
    Ok(())
}

/// Ghi đè toàn bộ 16 MiB bằng ảnh đã kiểm định. Bắt buộc có bản sao lưu nguyên vẹn của chính máy này.
pub fn nap_tron(m: &mut dyn Flash, anh: &[u8], noi_sao: &Path, bao: &mut dyn Bao) -> Kq<()> {
    if anh.len() != CO_FLASH || anh[BOOT] != 0xe9 || u16::from_le_bytes([anh[BOOT + 12], anh[BOOT + 13]]) != CHIP_DUNG || doc_bang(anh, BANG).is_none() { return Err("ảnh này không khởi động được trên máy".into()); }
    if ban_sao_cua(noi_sao, m.ma()).is_none() { return Err("chưa có bản sao lưu nguyên vẹn của chính máy này; hãy sao lưu trước".into()); }
    bao.dong("Ghi trọn 16 MB");
    ghi_chac(m, 0, anh, bao, 0., 1.)?;
    m.khoi_dong()?;
    bao.dong("Xong. Máy đang khởi động bản mới.");
    Ok(())
}

pub fn khoi_phuc(m: &mut dyn Flash, tep: &Path, bao: &mut dyn Bao) -> Kq<()> {
    let d = doc_ban_sao(tep, m.ma())?;
    bao.dong("Ghi lại nguyên bản sao lưu");
    ghi_chac(m, 0, &d, bao, 0., 1.)?;
    m.khoi_dong()?;
    bao.dong("Xong. Máy đã về đúng trạng thái lúc sao lưu.");
    Ok(())
}

/// Chọn lại ngăn kia cho lần khởi động tới, dùng khi bản đang chạy không vào được giao diện.
pub fn ve_truoc(m: &mut dyn Flash, bao: &mut dyn Bao) -> Kq<()> {
    if !xem(m)?.hai_ngan { return Err("máy không theo bố cục hai ngăn nên không có bản trước để về; hãy khôi phục".into()); }
    let muc = doc_ota(&m.doc(OTADATA, 2 * TRANG)?);
    let kia = 1 - ngan_dang_chon(&muc).1;
    // Đọc trọn ngăn kia và kiểm mã, để không bao giờ chuyển sang một bản hỏng.
    bao.dong("Kiểm bản trước còn nguyên không");
    let d = doc_dai(m, NGAN[kia], CO_NGAN, bao, 0., 0.9)?;
    let Some(a) = crate::nhan_dang::doc_anh(&d, 0).filter(|a| a.ung_dung) else { return Err("ngăn kia không có firmware; hãy khôi phục".into()) };
    if let Some(h) = a.hong { return Err(format!("bản ở ngăn kia bị hỏng ({h}); hãy khôi phục")); }
    let (o, b) = ghi_chon(&muc, kia);
    m.ghi(o, &b)?;
    if m.doc(o, TRANG)? != b { return Err("không đổi được lựa chọn khởi động".into()); }
    m.khoi_dong()?;
    bao.dong(&format!("Xong. Máy khởi động lại vào {} {}.", a.du_an, a.phien_ban));
    Ok(())
}

/// Chỉ cho máy chạy lại, không ghi gì: dùng khi máy còn kẹt ở chế độ nạp.
pub fn chay_lai(m: &mut dyn Flash, bao: &mut dyn Bao) -> Kq<()> { m.khoi_dong()?; bao.dong("Đã cho máy khởi động lại."); Ok(()) }

// ---------------------------------------------------------------- cổng USB
#[derive(Debug, Clone, Serialize, PartialEq)]
pub struct Cong { pub ten: String, pub ma: Option<String> }
/// Máy nào đang cắm: chỉ hỏi Windows nên không làm máy đứng màn. Số sê-ri USB của chip chính là mã phần cứng.
pub fn cong() -> Vec<Cong> {
    let la_mac = |s: &str| s.len() == 17 && s.split(':').count() == 6 && s.split(':').all(|x| x.len() == 2 && x.chars().all(|c| c.is_ascii_hexdigit()));
    serialport::available_ports().unwrap_or_default().into_iter().filter_map(|p| match p.port_type {
        SerialPortType::UsbPort(u) if u.vid == 0x303a => Some(Cong { ten: p.port_name, ma: u.serial_number.filter(|s| la_mac(s)).map(|s| van_tay(&s)) }),
        _ => None,
    }).collect()
}
/// Không có cổng nối tiếp thì tìm xem có dấu hiệu máy vẫn đang cắm không.
pub fn loi_usb() -> Option<&'static str> {
    let mut c = std::process::Command::new("pnputil");
    c.args(["/enum-devices", "/connected", "/class", "USB"]);
    #[cfg(windows)] { use std::os::windows::process::CommandExt; c.creation_flags(0x0800_0000); }
    let s = String::from_utf8_lossy(&c.output().ok()?.stdout).to_uppercase();
    if s.contains("VID_303A&PID_4002") { Some("o_dia") } else if s.contains("VID_0000&PID_000") { Some("khong_tra_loi") } else { None }
}
