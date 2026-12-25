// Chạy firmware thật trên máy ảo qua các tình huống bình thường và hỏng hóc.
//   node kiem_may_ao.mjs <thư mục firmware | flash.bin> <ảnh thẻ SD> <thư mục kết quả> [tình huống ...]
import { createHash } from 'node:crypto';
import fs from 'fs';
import os from 'os';
import path from 'path';
import { spawn, spawnSync } from 'child_process';
import { fileURLToPath } from 'url';
import { deflateSync } from 'zlib';
import { MayAo, ghepFlash } from './may_ao.mjs';

const [fw, the, ra, ...ten] = process.argv.slice(2);
const laThuMuc = fs.statSync(fw).isDirectory();
const nap = (tuy = {}) => MayAo.tao({
  flash: tuy.flash ?? (laThuMuc ? ghepFlash(fw) : new Uint8Array(fs.readFileSync(fw))),
  theSd: tuy.the === undefined ? new Uint8Array(fs.readFileSync(the)) : tuy.the ?? undefined,  boMach: tuy.bo,
});
const coHinh = (m) => { const a = m.man.anh(); let n = 0; for (const v of a) n += v < 130; return n / a.length; };
const mau = (n) => (m) => { const d = coHinh(m); return [d > 0.003 && d < 0.6, `${n}: ${(d * 100).toFixed(1)}% điểm tối`]; };
const loiChay = (m) => [!/Guru Meditation|abort\(\) was called|assert failed|Stack canary/.test(m.log), 'không có lỗi sập trong nhật ký'];
const khongLap = (m) => [m.khoiDongLai === 0, `tự khởi động lại ${m.khoiDongLai} lần`];

/** Lần gọi I2C bị từ chối mà firmware không thử lại trong 100 ms: dữ liệu đó mất hẳn. */
const khongMat = (m, bo = []) => {
  const nk = m.bo.nhatKy, mat = {};
  nk.forEach(([ns, dc, , , , ok], i) => { if (!ok && !bo.includes(dc) && m.bo.i2c.has(dc)) { let duoc = false; for (let j = i + 1; j < nk.length && nk[j][0] - ns < 100e6; j++) if (nk[j][1] === dc && nk[j][5]) { duoc = true; break; } if (!duoc) mat[dc.toString(16)] = (mat[dc.toString(16)] ?? 0) + 1; } });
  return [!Object.keys(mat).length, `lần đọc I2C bị mất: ${Object.entries(mat).map(([a, n]) => `0x${a} ${n} lần`).join(', ') || 'không'}`];
};

/** Địa chỉ số đếm vòng lặp mà firmware tự tăng (edtNhip trong kg_chinh.cpp), 0 nếu bản đó chưa có. */
const timNhip = (m) => {
  const n = 0x80000, r = Buffer.alloc(n), dau = Buffer.alloc(12);
  [0x45445431, 0x4e484950, 0x9a3c5ef1].forEach((v, i) => dau.writeUInt32LE(v, i * 4));
  for (let o = 0; o < n; o += 4096) r.set(m.e.read_memory(0x2f000000 + o, 4096), o);
  for (let o = r.indexOf(dau); o >= 0; o = r.indexOf(dau, o + 4)) if (o % 4 === 0) return 0x2f000000 + o + 12;
  return 0;
};
/**
 * Vòng lặp chính còn chạy: chạy thêm 1,5 giây, số đếm phải tăng. Không suy từ các lần hỏi I2C vì tác vụ phụ
 * (cổng USB, cảm ứng) vẫn hỏi dù vòng lặp chính đã đứng. 1,5 giây vì lúc nguồn màn không lên firmware nháy đèn báo gần 1 giây.
 */
const conSong = (m) => {
  if (!/GUARD: running/.test(m.log)) return [false, 'firmware chưa khởi động tới nơi'];
  const dc = timNhip(m);
  if (!dc) return [null, 'bản này chưa có số đếm vòng lặp, không kiểm được'];
  const truoc = m.u32(dc); m.chay(1500); const n = (m.u32(dc) - truoc) >>> 0;
  return [n >= 5, `vòng lặp chính còn chạy (${n} vòng trong 1,5 giây)`];
};

/** Số lần đèn nền tắt rồi sáng lại. */
const nhayDen = (m) => { let n = 0, truoc = 0; for (const [, c, s] of m.denNk) if (c === 6) { n += s > 0 && truoc === 0; truoc = s; } return n; };
const khongTat = (r) => [r !== 'mat_dien', 'máy không tự tắt'];
/** Tắt vì pin cạn: tự cắt nguồn, để lại lời nhắn trên màn, tấm nền hết điện. */
const tuTat = (m, r) => [
  [r === 'mat_dien', 'firmware tự tắt máy vì pin cạn'],
  [coHinh(m) > 0.003 && coHinh(m) < 0.03, `màn chỉ còn lời nhắn: ${(coHinh(m) * 100).toFixed(2)}% điểm tối`],
  [m.bo.tuPwrup === null, 'tấm nền đã ngắt điện trước khi cắt nguồn'],
];

/** Ảnh thẻ FAT32 định dạng thẳng, không có bảng phân vùng. mformat tự ghi một mục phân vùng giả vào sector 0 nên phải thay chỗ đó. */
const theThang = (chu = '') => { const t = new Uint8Array(fs.readFileSync(the)); t.fill(0, 446, 510); t.set(Buffer.from(chu, 'latin1'), 446); return t; };
/** Ảnh thẻ exFAT có một tệp chữ. */
const theExfat = (...co) => {
  const o = fs.mkdtempSync(path.join(os.tmpdir(), 'exfat-'));
  try {
    const anh = path.join(o, 'the.img'), tep = path.join(o, 'Thu the exFAT.txt'); fs.writeFileSync(tep, 'Chương 1\n\nThẻ exFAT đọc được.\n'.repeat(40));
    const r = spawnSync(process.execPath, [fileURLToPath(new URL('./the_exfat.mjs', import.meta.url)), ...co, anh, '64', tep], { encoding: 'utf8' });
    if (r.status) throw new Error('không tạo được thẻ exFAT: ' + r.stderr); return new Uint8Array(fs.readFileSync(anh));
  } finally { fs.rmSync(o, { recursive: true, force: true }); }
};
/** Ảnh thẻ có cụm 64 KB, như thẻ FAT32 từ 64 GB trở lên: 65.536 byte một cụm không vừa số 16 bit. Dùng FAT16 cho ảnh nhỏ, đường tính trong firmware là một. */
const theCum64 = () => {
  const MB = 288, t = new Uint8Array(MB << 20), v = new DataView(t.buffer), P0 = 2048, tong = (MB << 11) - P0, sc = 128, goc = 512;
  const sf = Math.ceil((tong / sc + 2) / 256), o = P0 * 512; t[450] = 6; v.setUint32(454, P0, true); v.setUint32(458, tong, true); t[510] = 0x55; t[511] = 0xaa;
  t.set([0xeb, 0x3c, 0x90, ...Buffer.from('MSDOS5.0')], o); v.setUint16(o + 11, 512, true); t[o + 13] = sc; v.setUint16(o + 14, 1, true); t[o + 16] = 2; v.setUint16(o + 17, goc, true); t[o + 21] = 0xf8; v.setUint16(o + 22, sf, true); v.setUint32(o + 28, P0, true); v.setUint32(o + 32, tong, true); t[o + 36] = 0x80; t[o + 38] = 0x29; t.set(Buffer.from('NO NAME    FAT16   '), o + 43); t[o + 510] = 0x55; t[o + 511] = 0xaa;
  for (const f of [1, 1 + sf]) t.set([0xf8, 0xff, 0xff, 0xff], o + f * 512);
  return t;
};
/** Chạy một lệnh mtools (của MSYS2) trên ảnh thẻ. */
const mt = (anh, lenh, ...ts) => {
  const r = spawnSync('C:/msys64/ucrt64/bin/' + lenh + '.exe', ['-i', path.basename(anh), ...ts], { cwd: path.dirname(anh), encoding: 'utf8', env: { ...process.env, MTOOLS_SKIP_CHECK: '1', MTOOLSRC: '/dev/null', PATH: 'C:/msys64/ucrt64/bin;C:/msys64/usr/bin;' + process.env.PATH } });
  if (r.status) throw new Error(lenh + ' ' + ts.join(' ') + ': ' + (r.stderr || r.stdout || r.error)); return r.stdout;
};
/** Thẻ phải gắn được: firmware ghi được vào thẻ, không đụng sector 0, và màn nhận chạm (màn báo lỗi thẻ thì đứng im). */
const nhanThe = async (t) => {
  const goc = t.slice(), m = await nap({ the: t }); m.chay(9000); const kq = [mau('màn sau khi mở máy')(m)], a = m.man.anh();
  m.cham(...(process.env.CHAM ?? '342,520').split(',').map(Number)); m.chay(3000);
  let khac = 0; const b = m.man.anh(); for (let i = 0; i < a.length; i++) khac += Math.abs(a[i] - b[i]) > 60;
  const sau = m.e.sd_image(); let ghi = 0; for (let s = 0; s < goc.length; s += 512) if (Buffer.compare(goc.subarray(s, s + 512), sau.subarray(s, s + 512))) ghi++;
  if (process.env.GIU_THE) fs.writeFileSync(path.join(ra, ten[1] + '_sau.img'), sau);
  kq.push([khac > 2000, `màn đổi ${khac} điểm sau khi chạm`], [ghi > 0, `firmware ghi ${ghi} sector vào thẻ`], [!Buffer.compare(goc.subarray(0, 512), sau.subarray(0, 512)), 'sector 0 của thẻ còn nguyên'], conSong(m));
  return [m, kq];
};

const TINH_HUONG = {
  thuong: ['khởi động, chạm, lật màn', async () => {
    const m = await nap(); m.chay(6000); const kq = [mau('trang chủ')(m)], a = m.man.anh(), n = m.man.luot().length;
    m.cham(...(process.env.CHAM ?? '342,520').split(',').map(Number)); m.chay(3000);
    let khac = 0; const b = m.man.anh(); for (let i = 0; i < a.length; i++) khac += Math.abs(a[i] - b[i]) > 60;
    kq.push([khac > 2000 && m.man.luot().length > n, `màn đổi ${khac} điểm sau khi chạm`]); m.chay(3000);
    kq.push([!m.bo.manCoDien(), 'tấm nền đã ngắt điện khi rảnh'], khongMat(m)); return [m, kq];
  }],
  hong_nguon_man: ['TPS65185 không trả lời (hoặc máy lắp SY7636A)', async () => { const m = await nap({ bo: { hong: [0x68] } }); m.chay(9000); return [m, [conSong(m), [nhayDen(m) >= 3 || null, `đèn nháy ${nhayDen(m)} lần để báo màn không lên (cần từ 3)`]]]; }],
  nguon_man_lanh: ['nguồn màn hỏng lúc bật máy, sáu giây sau thì lành: phải tự vẽ lại', async () => {
    const m = await nap({ bo: { hong: [0x68] } }); m.chay(6000); const n = m.man.luot().length; m.bo.i2c.set(0x68, m.bo.tps); m.chay(20000);
    return [m, [[n === 0, 'lúc hỏng thì không có lượt quét nào'], mau('hình sau khi lành')(m), conSong(m)]];
  }],
  hong_cam_ung: ['FT6336U không trả lời', async () => { const m = await nap({ bo: { hong: [0x38] } }); m.chay(7000); return [m, [mau('trang chủ')(m)]]; }],
  hong_do_pin: ['BQ27220 không trả lời (hoặc máy lắp CX2271), không cắm sạc', async () => { const m = await nap({ bo: { hong: [0x55], pin: { usb: false } } }); const r = m.chay(14000); return [m, [mau('trang chủ')(m), khongTat(r), conSong(m)]]; }],
  hong_het_i2c: ['không linh kiện I2C nào trả lời', async () => { const m = await nap({ bo: { hong: [0x20, 0x68, 0x38, 0x55, 0x6b, 0x51, 0x19] } }); m.chay(9000); return [m, [conSong(m)]]; }],
  khong_the: ['không có thẻ nhớ', async () => { const m = await nap({ the: null }); m.chay(9000); return [m, [mau('màn báo')(m)]]; }],
  the_hong: ['thẻ nhớ không còn hệ tệp', async () => {
    const t = new Uint8Array(fs.readFileSync(the)); for (let i = 0; i < 4 << 20; i++) t[i] = (i * 197 + (i >> 7)) & 255;
    const m = await nap({ the: t }); m.chay(9000); return [m, [mau('màn báo')(m)]];
  }],
  the_thang: ['thẻ FAT32 định dạng thẳng, không có bảng phân vùng', () => nhanThe(theThang())],
  // Windows để câu báo lỗi khởi động ở đúng chỗ của bảng phân vùng, đọc nhầm thì ra một phân vùng ở ngoài thẻ.
  the_thang_chu: ['như trên, nhưng chỗ bảng phân vùng là chữ', () => nhanThe(theThang('\x80sk error\xff\r\nPress any key to restart\r\n'))],
  the_exfat: ['thẻ exFAT có bảng phân vùng', () => nhanThe(theExfat())],
  the_exfat_thang: ['thẻ exFAT định dạng thẳng, không có bảng phân vùng', () => nhanThe(theExfat('--khong-bang'))],
  the_cum64: ['thẻ có cụm 64 KB (thẻ FAT32 từ 64 GB): màn Thẻ nhớ phải ra dung lượng', async () => {
    const m = await nap({ the: theCum64() }); m.chay(9000); const kq = [mau('màn sau khi mở máy')(m)];
    m.cham(590, 1110); m.chay(2500); m.cham(...(process.env.CHAM_THE ?? '342,717').split(',').map(Number)); m.chay(4000);
    // Chỗ con số lớn: có số thì nhiều mực, "--" thì gần như trắng.
    const a = m.man.anh(); let n = 0; for (let y = 212; y < 328; y++) for (let x = 40; x < 330; x++) n += a[y * 684 + x] < 130;
    return [m, [...kq, [n > 2500, `chỗ ghi dung lượng có ${n} điểm mực (cần trên 2500)`], conSong(m)]];
  }],
  the_dung_luong: ['thẻ mẫu cụm nhỏ (đối chứng): màn Thẻ nhớ phải ra dung lượng', async () => {
    const m = await nap(); m.chay(9000); const kq = [mau('màn sau khi mở máy')(m)];
    m.cham(590, 1110); m.chay(2500); m.cham(...(process.env.CHAM_THE ?? '342,717').split(',').map(Number)); m.chay(4000);
    // Chỗ con số lớn: có số thì nhiều mực, "--" thì gần như trắng.
    const a = m.man.anh(); let n = 0; for (let y = 212; y < 328; y++) for (let x = 40; x < 330; x++) n += a[y * 684 + x] < 130;
    return [m, [...kq, [n > 2500, `chỗ ghi dung lượng có ${n} điểm mực (cần trên 2500)`], conSong(m)]];
  }],
  the_cu: ['thẻ xếp theo bố cục cũ (CongCu, Phong, TuDien ở gốc): máy tự chuyển vào CaiThem, nội dung còn nguyên', async () => {
    const o = fs.mkdtempSync(path.join(os.tmpdir(), 'thecu-'));
    try {
      const anh = path.join(o, 'the.img'); fs.copyFileSync(the, anh);
      const ma = (f) => { const r = path.join(o, 'ra.bin'); fs.rmSync(r, { force: true }); mt(anh, 'mcopy', '::' + f, 'ra.bin'); return createHash('sha256').update(fs.readFileSync(r)).digest('hex'); };
      const T = ['CongCu/Sudoku.lua', 'CongCu/2048.lua', 'Phong/Bitter-Regular.ttf', 'TuDien/thu.dict'];
      const truoc = T.map((f) => ma('CaiThem/' + f));
      for (const d of ['CongCu', 'Phong']) mt(anh, 'mmove', '::CaiThem/' + d, '::/');   // hai thư mục chuyển nguyên
      mt(anh, 'mmd', '::TuDien'); mt(anh, 'mmove', '::CaiThem/TuDien/thu.dict', '::TuDien/');  // một thư mục phải gộp
      const m = await nap({ the: new Uint8Array(fs.readFileSync(anh)) }); m.chay(9000);
      fs.writeFileSync(anh, m.e.sd_image()); const goc = mt(anh, 'mdir', '-b', '::/');
      const sau = T.map((f) => { try { return ma('CaiThem/' + f); } catch { return ''; } }), dung = sau.filter((x, i) => x === truoc[i]).length;
      return [m, [mau('màn sau khi mở máy')(m), [dung === T.length, `${dung}/${T.length} tệp nằm trong CaiThem, nội dung không đổi`], [!/\/(CongCu|Phong|TuDien)\//i.test(goc), 'gốc thẻ không còn thư mục cũ'], conSong(m)]];
    } finally { fs.rmSync(o, { recursive: true, force: true }); }
  }],
  the_gpt: ['thẻ exFAT chia kiểu GPT, có phân vùng EFI đứng trước (thẻ định dạng trên máy Mac)', () => nhanThe(theExfat('--gpt'))],
  pin_can: ['bật máy khi pin 0%, 3,0 V, không cắm sạc (firmware hãng tắt máy ở 3,1 V)', async () => {
    const m = await nap({ bo: { pin: { phanTram: 0, mV: 3000, usb: false } } }); const r = m.chay(15000); return [m, tuTat(m, r)];
  }],
  pin_tut: ['đang dùng thì pin tụt xuống 3,05 V; tắt rồi cắm sạc bật lại', async () => {
    const m = await nap({ bo: { pin: { usb: false } } }); m.chay(7000); const kq = [mau('trang chủ')(m)];
    m.bo.pin.mV = 3050; m.bo.pin.phanTram = 1; const t0 = m.bo.ns, r = m.chay(15000); kq.push(...tuTat(m, r), [true, `tắt sau ${((m.bo.ns - t0) / 1e9).toFixed(1)} giây`]);
    fs.writeFileSync(path.join(ra, 'pin_tut_luc_tat.png'), png(m.man.anh(), 684, 1216));
    const b = await nap({ flash: m.e.flash_state(), the: m.e.sd_image(), bo: { pin: { phanTram: 1, mV: 3050, usb: true, sac: true } } }), r2 = b.chay(12000);
    return [b, [...kq, khongTat(r2), mau('trang chủ khi bật lại')(b), conSong(b)]];
  }],
  pin_can_sac: ['pin 3,0 V nhưng đang cắm sạc: không được tắt', async () => {
    const m = await nap({ bo: { pin: { phanTram: 0, mV: 3000, usb: true, sac: true } } }); const r = m.chay(15000); return [m, [khongTat(r), mau('trang chủ')(m), conSong(m)]];
  }],
  pin_nhay: ['điện áp chỉ sụt thoáng qua (0,9 giây, năm lần) hoặc đọc ra số vô lý: không được tắt', async () => {
    const m = await nap({ bo: { pin: { usb: false } } }); let r = m.chay(6000); const n0 = m.bo.nhatKy.length;
    for (let i = 0; i < 5 && r !== 'mat_dien'; i++) { m.bo.pin.mV = 2950; r = m.chay(900); if (r !== 'mat_dien') { m.bo.pin.mV = 3700; r = m.chay(2300); } }
    if (r !== 'mat_dien') { m.bo.pin.mV = 0; r = m.chay(8000); }
    const doc = m.bo.nhatKy.slice(n0).filter((k) => k[1] === 0x55 && k[2] === 8).length;
    return [m, [khongTat(r), [doc >= 5, `firmware có đọc điện áp pin (${doc} lần)`], conSong(m)]];
  }],
  dong_ho: ['đồng hồ từ chối hai lần trước mỗi lần đọc được', async () => {
    const m = await nap({ bo: { dongHoTuChoi: 2 } }); m.chay(14000);
    // Từng cụm hỏi giờ (thanh ghi 2, 7 byte): firmware phải hỏi lại tới khi được.
    const hoi = m.bo.nhatKy.filter((k) => k[1] === 0x51 && k[2] === 2 && k[4] === 7), cum = [];
    for (const k of hoi) { const c = cum.at(-1); if (c && !c.duoc && k[0] - c.cuoi < 100e6) { c.cuoi = k[0]; c.duoc = k[5]; } else cum.push({ cuoi: k[0], duoc: k[5] }); }
    const mat = cum.filter((c) => !c.duoc).length;
    return [m, [[cum.length > 0 && mat === 0, `đọc giờ ${cum.length} đợt, mất ${mat} đợt`], mau('trang chủ')(m), conSong(m)]];
  }],
  den: ['đèn nền ở mức sáng nhất (cài đặt 100%)', async () => {
    const m = await nap({ the: new Uint8Array(fs.readFileSync(the.replace(/\.img$/, '_den.img'))) }); m.chay(7000);
    const [l, a] = [m.den[6] ?? 0, m.den[7] ?? 0], pt = (x) => (x * 100).toFixed(2) + '%';
    return [m, [[Math.max(l, a) > 0.09, `đèn có sáng: lạnh ${pt(l)}, ấm ${pt(a)}`], [Math.max(l, a) <= 0.1, 'mỗi dây đèn không quá 10% công suất, như hãng'], conSong(m)]];
  }],
  mat_dien: ['rút điện đúng lúc đang vẽ, hai lần, rồi bật lại', async () => {
    let flash, the, kq = []; for (const moc of [3, 25]) {
      const m = await nap({ flash, the }); m.chay(8000, () => m.man.khung.length >= moc && m.man.k); flash = m.e.flash_state(); the = m.e.sd_image();
      kq.push([!!m.man.k && m.bo.manCoDien(), `cắt đúng giữa lượt quét, ở khung thứ ${m.man.khung.length}`]);
    }
    const m = await nap({ flash, the }); m.chay(8000); return [m, [...kq, mau('trang chủ')(m), conSong(m)]];
  }],
  tat_may: ['giữ nút nguồn', async () => {
    const m = await nap(); m.chay(6000); m.bo.phim.nguon = true; m.bo.capNhatInt(); let r = m.chay(2500); m.bo.phim.nguon = false; m.bo.capNhatInt(); if (r !== 'mat_dien') r = m.chay(9000);
    return [m, [[r === 'mat_dien', 'máy tự cắt nguồn'], [m.bo.tuPwrup === null, 'tấm nền đã ngắt điện trước khi cắt nguồn']]];
  }],
  doi_chung: ['bản sao lưu dpReader của máy thật: mốc khởi động phải khớp nhật ký máy thật', async () => {
    const m = await nap({ bo: { i2cNhanh: false } }); m.chay(8000);
    const moc = (t) => { const r = m.log.match(new RegExp(`\\((\\d+)\\) ${t}`)); return r ? +r[1] : NaN; };
    // Máy thật 23/12/2026: PowerHw 1035 ms, "no fvar" 3395 ms. Đoạn trước PowerHw là nạp từ flash, chip ảo nạp nhanh hơn nên không so.
    const ao = moc('ttf_font: no fvar') - moc('PowerHw'), that = 3395 - 1035, lech = Math.abs(ao - that) / that;
    return [m, [mau('trang chủ')(m), [lech < 0.05, `từ PowerHw tới lúc nạp phông: máy ảo ${ao} ms, máy thật ${that} ms, lệch ${(lech * 100).toFixed(1)}%`]]];
  }],
};

function png(a, w, h) {
  const bang = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
  const crc = (b) => { let c = ~0; for (const x of b) c = bang[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
  const khoi = (t, d) => { const o = Buffer.alloc(12 + d.length); o.writeUInt32BE(d.length); o.write(t, 4, 'latin1'); d.copy(o, 8); o.writeUInt32BE(crc(o.subarray(4, 8 + d.length)), 8 + d.length); return o; };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w); ih.writeUInt32BE(h, 4); ih[8] = 8;
  const d = Buffer.alloc((w + 1) * h); for (let y = 0; y < h; y++) a.copy(d, y * (w + 1) + 1, y * w, (y + 1) * w);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), khoi('IHDR', ih), khoi('IDAT', deflateSync(d)), khoi('IEND', Buffer.alloc(0))]);
}

if (ten[0] === '--mot') {
  const t = ten[1], [moTa, chay] = TINH_HUONG[t], t0 = Date.now(); let kq, m;
  try {
    [m, kq] = await chay();
    kq.push(loiChay(m), khongLap(m), [m.man.canhBao.length === 0, `cảnh báo tấm nền: ${m.man.canhBao.map((c) => c[1]).join('; ') || 'không'}`], [m.bo.loi.length === 0, `thao tác nguy hiểm: ${m.bo.loi.map((c) => c.join(' ms ')).join('; ') || 'không'}`], [m.dem.matDong === 0, `máy ảo lấy mẫu sót ${m.dem.matDong} dòng quét`]);
    fs.writeFileSync(path.join(ra, t + '.png'), png(m.man.anh(), 684, 1216)); fs.writeFileSync(path.join(ra, t + '.log'), m.log);
  } catch (e) { kq = [[false, 'máy ảo dừng: ' + String(e).slice(0, 400)]]; }
  let lech = 0; if (m) for (const v of m.man.netDc) lech = Math.max(lech, Math.abs(v));
  const o = { ten: t, moTa, dat: kq.every((k) => k[0] !== false), kiem: kq, luot: m?.man.luot(), lechXung: lech, den: m?.den, ghiSac: m?.bo.ghiSac, giayAo: m ? m.bo.ns / 1e9 : 0, giay: (Date.now() - t0) / 1000 };
  fs.writeFileSync(path.join(ra, t + '.json'), JSON.stringify(o, null, 1)); process.exit(0);
}
fs.mkdirSync(ra, { recursive: true });
const cho = (ten.length ? ten : Object.keys(TINH_HUONG).filter((t) => (t === 'doi_chung') === !laThuMuc)).filter((t) => TINH_HUONG[t] || (console.error('Không có tình huống ' + t), process.exitCode = 2, false)); let hong = 0, thieu = 0;
const mot = () => new Promise((xong) => {
  const t = cho.shift(); if (!t) return xong();
  fs.rmSync(path.join(ra, t + '.json'), { force: true });
  const p = spawn(process.execPath, [fileURLToPath(import.meta.url), fw, the, ra, '--mot', t], { stdio: 'ignore', windowsHide: true }), hen = setTimeout(() => p.kill(), 240e3);
  p.on('exit', () => {
    clearTimeout(hen); let o; try { o = JSON.parse(fs.readFileSync(path.join(ra, t + '.json'))); } catch { o = { ten: t, moTa: TINH_HUONG[t][0], dat: false, kiem: [[false, 'quá giờ hoặc tiến trình chết']] }; }
    if (!o.dat) hong++; thieu += o.kiem.filter((k) => k[0] === null).length;
    console.log(`${o.dat ? 'ĐẠT ' : 'HỎNG'} ${o.ten}: ${o.moTa} (${(o.giay ?? 0).toFixed(0)} s)`); for (const [d, c] of o.kiem) if (!d || process.env.CHI_TIET) console.log(`       ${d ? '+' : d === null ? '! CÒN THIẾU:' : '-'} ${c}`);
    mot().then(xong);
  });
});
await Promise.all(Array.from({ length: Math.min(6, Math.max(1, os.cpus().length >> 1), Math.max(1, os.freemem() / 1.2e9 | 0)) }, mot));
console.log((hong ? `${hong} tình huống hỏng` : 'Mọi tình huống đạt') + (thieu ? `, ${thieu} chỗ firmware còn thiếu` : '')); process.exitCode ||= hong ? 1 : 0;
