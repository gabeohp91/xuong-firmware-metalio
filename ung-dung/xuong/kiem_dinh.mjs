// Kiểm định một firmware bất kỳ trên máy ảo: không cần mã nguồn, không dựa vào nhật ký riêng của firmware nào.
//   node kiem_dinh.mjs <flash 16 MB> <ảnh thẻ SD> <thư mục kết quả> <tên phép thử>
// Mỗi phép thử là một tiến trình riêng, in một dòng JSON {ma, ten, ket, y:[[mức, câu]], so:{...}, anh}.
// Mức: dat | luu_y | hong | khong_ro. "khong_ro" là máy ảo chưa đủ sức kết luận, không phải lỗi của firmware.
import fs from 'fs';
import path from 'path';
import { deflateSync, crc32 } from 'zlib';
import { fileURLToPath } from 'url';
import { MayAo } from '../bo_mach_ao/may_ao.mjs';

export const PHEP_THU = {
  khoi_dong: 'Khởi động và lên màn hình',
  cham_loan: 'Chạm, vuốt liên tục khắp màn',
  phim: 'Các phím bấm',
  khong_the: 'Không có thẻ nhớ',
  the_hong: 'Thẻ nhớ bị hỏng',
  rut_dien: 'Mất điện đột ngột rồi bật lại',
  hong_cam_ung: 'Hỏng cảm ứng',
  hong_do_pin: 'Hỏng chip đo pin',
  hong_nguon_man: 'Hỏng nguồn màn hình',
  dong_ho: 'Đồng hồ trả lời chập chờn',
  pin_can: 'Pin cạn, không cắm sạc',
};

const SAP = /Guru Meditation[^\r\n]*|abort\(\) was called[^\r\n]*|assert failed[^\r\n]*|Stack canary[^\r\n]*|CORRUPT HEAP[^\r\n]*|Backtrace:|rst:0x[0-9a-f]+ \((?:RTC_)?(?:SW_)?(?:TG\d)?WDT[^\r\n]*/i;
export const png = (a, w = 684, h = 1216) => {
  const khoi = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(crc32(b)); return Buffer.concat([l, b, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8;
  const r = Buffer.alloc((w + 1) * h); for (let y = 0; y < h; y++) Buffer.from(a.buffer, a.byteOffset + y * w, w).copy(r, y * (w + 1) + 1);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), khoi('IHDR', ih), khoi('IDAT', deflateSync(r)), khoi('IEND', Buffer.alloc(0))]);
};

async function kiem(ma, flash, the) {
  const y = [], so = {}, ghi = (muc, cau) => y.push([muc, cau]);
  let m;
  const tao = (t = {}) => MayAo.tao({ flash: t.flash ?? flash, theSd: t.the === undefined ? the : t.the ?? undefined, boMach: { i2cNhanh: false, ...t.bo } });
  const toi = () => { const a = m.man.anh(); let n = 0; for (const v of a) n += v < 130; return n / a.length; };
  const lenMan = () => m.man.khung.some((k) => k.den + k.trang > 1000);
  /** Chạy tới khi màn đứng yên 1,5 giây, tối đa `s` giây. */
  const yen = (s) => { const t0 = m.bo.ns; let r; while (m.bo.ns - t0 < s * 1e9) { r = m.chay(200); if (r === 'mat_dien' || m.khoiDongLai > 2) return r; if (m.laLung && m.bo.ns - t0 > 8e9) return 'la_lung'; const k = m.man.khung.at(-1); if (k && m.bo.ns - (k.xong ?? k.ns) > 1.5e9 && m.bo.ns - t0 > 1.5e9 && lenMan()) return 'yen'; } return r; };
  const docChip = (dc, tu) => m.bo.nhatKy.some((k) => k[1] === dc && k[0] >= tu);
  /** Chạm một cái: firmware có đến đọc chip cảm ứng không. */
  const nghe = () => { const t = m.bo.ns; m.cham(342, 608); m.chay(700); return docChip(0x38, t); };
  // Linh kiện chết hẳn là chuyện hiếm, firmware sập lúc đó chưa phải lý do để cấm nạp. Đồng hồ chập chờn thì có thật trên máy này.
  const giaHong = ['hong_cam_ung', 'hong_do_pin', 'hong_nguon_man'].includes(ma), xau = giaHong ? 'luu_y' : 'hong', neu = giaHong ? 'Khi linh kiện này hỏng: ' : '';
  /** Trả về false khi firmware đã sập, không kiểm tiếp được. */
  const khongSap = () => {
    const s = SAP.exec(m.log), lan = m.log.indexOf('[[CHIP KHOI DONG LAI]]');
    // Khởi động lại mà không có dấu sập thường là firmware chủ ý (ngủ rồi thức, đổi chế độ). Chip ảo không giả lập ngủ sâu, nên sập ngay sau đó thì chưa kết luận được.
    if (s && lan >= 0 && lan < s.index) { ghi('khong_ro', `Firmware tự khởi động lại rồi mới sập (${s[0].slice(0, 100)}); máy ảo chưa mô phỏng ngủ sâu nên chưa kết luận được`); return false; }
    // Chip ảo không giả lập ngủ nhẹ: firmware khoá máy bằng ngủ nhẹ thì bộ canh giờ ngắt báo treo ngay sau khi bấm nguồn.
    if (s && m.daBamNguon && /Interrupt wdt/i.test(s[0])) { ghi('khong_ro', 'Bấm phím nguồn thì firmware vào chế độ ngủ mà chip ảo chưa giả lập, phần khoá máy phải thử trên máy thật'); return false; }
    if (s) { ghi(xau, `${neu}firmware bị sập: ${s[0].slice(0, 140)}`.replace(/^f/, 'F')); return false; }
    if (m.khoiDongLai > 2) { ghi(xau, `${neu}máy tự khởi động lại liên tục`.replace(/^m/, 'M')); return false; }
    if (m.khoiDongLai && !m.daGhiKdl) { m.daGhiKdl = true; ghi('luu_y', `Máy tự khởi động lại ${m.khoiDongLai} lần mà không báo sập, có thể firmware chủ ý`); }
    return true;
  };
  const xemMan = (cau = 'Màn hình có nội dung') => {
    if (lenMan()) { const t = toi(); if (t > 0.0015 && t < 0.97) ghi('dat', cau); else ghi('luu_y', 'Màn hình trống trơn'); return true; }
    if (m.bo.suKien.some((s) => s[1] === 'nguon_man_bat')) ghi('khong_ro', 'Firmware này lái màn theo kiểu riêng, máy ảo chưa hiện được hình. Các phần khác vẫn kiểm được');
    else ghi('hong', 'Màn hình không lên');
    return false;
  };
  const lau = () => +(Math.max(0, ...m.bo.suKien.filter((s) => s[1] === 'nguon_man_tat').map((s) => s[2])) / 1000).toFixed(1);
  const anToan = () => {
    const giu = 'để điện trên tấm nền quá 1,5 giây mà không vẽ';
    if (['khoi_dong', 'cham_loan'].includes(ma) && m.bo.loi.some((l) => l[1] === giu) && lenMan()) ghi('luu_y', `Giữ điện trên tấm nền lâu sau khi vẽ xong${lau() ? ` (tới ${lau()} giây)` : ''}: tốn pin hơn`);
    for (const c of new Set(m.bo.loi.map((l) => l[1]).filter((c) => c !== giu))) ghi('hong', `Thao tác có thể làm hại máy: ${c}`);
    for (const c of new Set(m.man.canhBao.map((l) => l[1]))) ghi('luu_y', `Màn hình: ${c}`);
    if (m.dem.khongRoDai) ghi('khong_ro', 'Có lượt vẽ một phần màn mà máy ảo không rõ vị trí, hình có thể lệch');
  };

  const VIEC = {
    khoi_dong: async () => {
      m = await tao(); const r = yen(25);
      if (r === 'mat_dien') { ghi('hong', 'Firmware tự tắt máy ngay sau khi bật'); return; }
      const k = m.man.khung.find((q) => q.den + q.trang > 1000); if (k) so.lenManGiay = +(k.ns / 1e9).toFixed(1);
      khongSap(); if (xemMan()) m.chay(2500);
      const l = m.man.luot(); if (l.length) so.luot = l.slice(-6).map((q) => [q.khung, q.ms]);
      const den = Math.max(m.den[6] ?? 0, m.den[7] ?? 0); so.den = +(den * 100).toFixed(1);
      if (den > 0.105) ghi('luu_y', `Đèn nền đang chạy ${so.den}%, hãng giới hạn 10%`);
      const c = m.bo.i2c.get(0x6b).r; so.sacV = ((c[5] & 15) << 5 | c[4] >> 3) / 100; so.dungSac = m.bo.ghiSac;
      if (so.dungSac && so.sacV > 4.3) ghi('luu_y', `Firmware đặt mức sạc ${so.sacV.toFixed(2)} V; tài liệu hãng ghi pin mới được thử tới 4,30 V`);
      if (so.sacV > 4.45) ghi('hong', `Mức sạc ${so.sacV.toFixed(2)} V vượt ngưỡng của pin`);
      so.vcom = m.bo.tps.vcom; if (lenMan() && (so.vcom < -2600 || so.vcom > -500)) ghi('luu_y', `Điện áp VCOM của màn đặt ${(so.vcom / 1000).toFixed(2)} V, xa mức thường gặp: chữ có thể nhạt hoặc nhiều bóng mờ`);
      m.anhChup = m.man.anh();
      const n = nghe(); ghi(n ? 'dat' : 'luu_y', n ? 'Có nghe cảm ứng' : 'Firmware không đọc cảm ứng khi chạm');
    },
    cham_loan: async () => {
      m = await tao(); yen(20); const n0 = m.man.khung.length, het = m.bo.ns + 35e9; let i = 0, x = 12345;
      const ng = (n) => (x = (x * 1103515245 + 12345) & 0x7fffffff) % n;
      while (m.bo.ns < het && i < 60 && m.khoiDongLai < 3 && !SAP.test(m.log.slice(-6000)) && !m.bo.matDien) {
        const k = i++ % 6;
        if (k < 3) m.cham(20 + ng(644), 20 + ng(1176)); else if (k === 3) m.vuot(560, 300 + ng(600), 120, 300 + ng(600)); else if (k === 4) m.vuot(342, 1000, 342, 250); else m.cham([100, 200, 300][ng(3)], 1600);
        m.chay(250 + ng(700));
      }
      so.thaoTac = i; if (!khongSap()) return;
      if (m.bo.matDien) { ghi('luu_y', 'Máy tắt trong lúc chạm (có thể đã bấm trúng nút tắt)'); return; }
      if (lenMan()) ghi(m.man.khung.length > n0 ? 'dat' : 'luu_y', m.man.khung.length > n0 ? `Chịu được ${i} lần chạm và vuốt, màn vẫn đổi` : `Chạm ${i} lần mà màn không đổi`); else xemMan();
    },
    phim: async () => {
      m = await tao(); yen(20); const co = [];
      for (const [t, n] of [['tang', 'tăng'], ['giam', 'giảm'], ['boot', 'AI']]) { const a = m.man.khung.length, d = { ...m.den }; m.phim(t, 150); yen(4); if (m.man.khung.length > a || d[6] !== m.den[6] || d[7] !== m.den[7]) co.push(n); }
      if (!khongSap()) return; ghi('dat', co.length ? `Phím có phản hồi ở màn đầu: ${co.join(', ')}` : 'Bấm các phím không gây lỗi (màn đầu không dùng phím nào)');
      const a = m.man.khung.length; m.daBamNguon = true; let r = m.phim('nguon', 200) ?? m.chay(4000); khongSap(); so.nguonNgan = r === 'mat_dien' || m.bo.matDien ? 'tắt máy' : m.man.khung.length > a ? 'có phản hồi' : 'không phản hồi';
      if (so.nguonNgan !== 'không phản hồi') { ghi('dat', `Bấm nhanh phím nguồn: ${so.nguonNgan}`); return; }
      // Nhiều firmware cố ý bỏ qua lần bấm nhanh, nên phải thử giữ phím rồi mới nhận xét.
      const b = m.man.khung.length; r = m.phim('nguon', 3500) ?? m.chay(5000); if (!khongSap()) return;
      const giu = r === 'mat_dien' || m.bo.matDien ? 'tắt máy' : m.man.khung.length > b ? 'có phản hồi' : null; so.nguonGiu = giu;
      ghi(giu ? 'dat' : 'luu_y', giu ? `Bấm nhanh phím nguồn không làm gì, giữ phím thì ${giu}` : 'Bấm hay giữ phím nguồn đều không phản hồi');
    },
    khong_the: async () => { m = await tao({ the: null }); yen(20); if (khongSap()) xemMan('Vẫn lên màn khi không có thẻ'); },
    the_hong: async () => { const t = Uint8Array.from(the); for (let i = 0; i < Math.min(t.length, 4 << 20); i++) t[i] = (i * 197 + (i >> 7)) & 255; m = await tao({ the: t }); yen(25); if (khongSap()) xemMan('Vẫn lên màn khi thẻ hỏng'); },
    rut_dien: async () => {
      m = await tao(); const lan = [1.2, 3.1, 6.4]; let f = flash, t = the;
      for (const s of lan) { m = await tao({ flash: f, the: t }); m.chay(s * 1000); if (s > 5) { m.cham(342, 608); m.chay(90); } f = m.e.flash_state(); t = m.e.sd_image(); }
      m = await tao({ flash: f, the: t }); yen(25); if (khongSap()) xemMan(`Rút điện ${lan.length} lần (lúc khởi động, lúc đang vẽ) rồi vẫn lên lại bình thường`);
    },
    hong_cam_ung: async () => { m = await tao({ bo: { hong: [0x38] } }); yen(20); if (khongSap()) xemMan('Vẫn lên màn khi cảm ứng hỏng'); },
    hong_do_pin: async () => { m = await tao({ bo: { hong: [0x55], pin: { usb: false } } }); const r = yen(20) === 'mat_dien' ? 'mat_dien' : m.chay(6000); if (r === 'mat_dien') { ghi('luu_y', 'Không đọc được pin thì firmware tự tắt máy'); return; } if (khongSap()) xemMan('Vẫn chạy khi không đọc được pin'); },
    hong_nguon_man: async () => { m = await tao({ bo: { hong: [0x68] } }); for (let i = 0; i < 12 && m.khoiDongLai < 3; i++) m.chay(1000); if (!khongSap()) return; const n = nghe(); ghi(n ? 'dat' : 'luu_y', n ? 'Không sập, vẫn nghe cảm ứng' : 'Không sập nhưng máy không còn phản hồi'); },
    dong_ho: async () => { m = await tao({ bo: { dongHoTuChoi: 2 } }); yen(20); if (khongSap()) xemMan('Vẫn chạy khi đồng hồ từ chối trả lời'); },
    pin_can: async () => {
      m = await tao({ bo: { pin: { phanTram: 0, mV: 3000, usb: false, mA: -120 } } }); let r; while (m.bo.ns < 40e9 && r !== 'mat_dien' && m.khoiDongLai < 3) r = m.chay(500);
      if (!khongSap()) return;
      if (r === 'mat_dien') { so.tatSauGiay = +(m.bo.ns / 1e9).toFixed(0); ghi('dat', `Pin 3,0 V thì tự tắt sau ${so.tatSauGiay} giây${m.bo.suKien.some((s) => s[1] === 'ngat_pin') ? ', ngắt hẳn pin nên phải cắm sạc mới bật lại' : ''}`); } else ghi('luu_y', 'Pin 3,0 V mà firmware không tự tắt: để lâu có thể làm chai pin');
    },
  };
  try { await VIEC[ma](); if (m) anToan(); }
  catch (e) { const s = String(e?.message ?? e); ghi('khong_ro', `Máy ảo không chạy tiếp được: ${s.slice(0, 200)}`); }
  const bac = { hong: 3, luu_y: 2, khong_ro: 1, dat: 0 }, co = y.map((q) => q[0]);
  const ket = co.length ? co.reduce((a, b) => bac[b] > bac[a] ? b : a) : 'khong_ro';
  return { kq: { ma, ten: PHEP_THU[ma], ket, y, so }, m };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [f, the, ra, ma] = process.argv.slice(2), t0 = performance.now();
  const { kq, m } = await kiem(ma, new Uint8Array(fs.readFileSync(f)), new Uint8Array(fs.readFileSync(the)));
  fs.mkdirSync(ra, { recursive: true });
  if (m) { fs.writeFileSync(path.join(ra, ma + '.png'), png(m.anhChup ?? m.man.anh())); fs.writeFileSync(path.join(ra, ma + '.log'), m.log); kq.anh = ma + '.png'; }
  kq.thoiGian = Math.round((performance.now() - t0) / 1000);
  console.log('\n' + JSON.stringify(kq)); process.exit(0);
}
