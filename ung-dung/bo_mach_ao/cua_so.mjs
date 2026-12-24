// Máy chủ của một máy ảo đang chạy; giao diện nằm ở .source/xuong. node cua_so.mjs <thư mục firmware | flash.bin> <ảnh thẻ SD> [cổng]
import fs from 'fs';
import path from 'path';
import http from 'http';
import { MayAo, ghepFlash } from './may_ao.mjs';

const [fw, the, cong = '8731', cham] = process.argv.slice(2);       // --cham: firmware chạy bus I2C 100 kHz
const doc = () => fs.statSync(fw).isDirectory() ? ghepFlash(fw) : new Uint8Array(fs.readFileSync(fw));
let m, flash = doc(), chay = true, tat = false, thongBao = '', phienBan = 0, soKhung = -1, cho = [], hangDoi = [], tocDo = 0, khoaToi = 0;
const luuThe = () => { const a = m?.e.sd_image?.(); if (a?.length) fs.writeFileSync(the, a); };

async function bat() {
  const cu = m?.man, pin = m?.bo.pin;
  m = await MayAo.tao({ flash, theSd: fs.existsSync(the) ? new Uint8Array(fs.readFileSync(the)) : undefined, boMach: { gio: Date.now(), pin, i2cNhanh: cham !== '--cham' } });
  if (cu) { m.man.sang = cu.sang; m.man.netDc = cu.netDc; }                       // mất điện thì hình trên giấy điện tử vẫn còn
  tat = false; thongBao = 'đang chạy'; khoaToi = 0;
}
const LENH = {
  // Mọi ngón đang chạm; ngón mới xuống mang cờ bat. Kính FT6336U nhận tối đa hai ngón.
  cham: (q) => { const cu = m.bo.camUng.cham.length; m.bo.camUng.cham = q.diem.slice(0, 2).map((d, i) => ({ x: d.x | 0, y: d.y | 0, bat: i >= cu })); m.chan(5, !q.diem.length); },
  xuong: (q) => { m.bo.camUng.cham = [{ x: q.x, y: q.y, bat: true }]; m.chan(5, false); },
  re: (q) => { if (m.bo.camUng.cham.length) m.bo.camUng.cham = [{ x: q.x, y: q.y }]; },
  len: () => { m.bo.camUng.cham = []; m.chan(5, true); },
  phim: (q) => { if (q.ten === 'boot') m.chan(61, !q.bat); else { m.bo.phim[q.ten] = q.bat; m.bo.capNhatInt(); } },
  pin: (q) => { Object.assign(m.bo.pin, q.pin); },
  hong: (q) => { const d = m.bo.i2c; if (q.bat) d.set(q.dc, { bus: () => null }); else thongBao = 'bật lại nguồn để linh kiện hoạt động lại'; },
  rut: () => { luuThe(); flash = m.e.flash_state?.()?.length === flash.length ? m.e.flash_state() : flash; tat = true; thongBao = 'đã rút pin'; },
  bat: async () => { await bat(); },
};
async function vong() {
  if (chay && m && !tat) {
    // Chạm hay bấm nhanh vẫn phải kéo dài ít nhất 40 ms giờ ảo, nếu không firmware (hỏi mỗi 10 ms) có thể không kịp thấy.
    while (hangDoi.length) {
      const q = hangDoi[0], doi = q.lenh === 'phim' || (q.lenh === 'cham' && q.diem.length !== m.bo.camUng.cham.length);
      if (doi && m.bo.ns < khoaToi) break;
      hangDoi.shift(); await LENH[q.lenh]?.(q); if (doi) khoaToi = m.bo.ns + 40e6;
    }
    const t0 = performance.now(); let r;
    try { r = m.chay(16); } catch (e) { tat = true; thongBao = String(e).slice(0, 300); }
    if (r === 'mat_dien') { luuThe(); tat = true; thongBao = 'firmware đã tắt nguồn máy'; }
    if (m.man.khung.length !== soKhung) { soKhung = m.man.khung.length; phienBan++; cho.splice(0).forEach((f) => f()); }
    if (m.man.khung.length > 4000) m.man.khung.splice(0, 2000);
    if (m.bo.nhatKy.length > 50000) m.bo.nhatKy.splice(0, 40000);
    const dt = performance.now() - t0; tocDo = tocDo * .95 + 16 / Math.max(dt, 16) * .05;
    setTimeout(vong, Math.max(0, 16 - dt));
  } else {
    while (hangDoi.length) { const q = hangDoi.shift(); if (q.lenh === 'bat') await bat(); }
    setTimeout(vong, 50);
  }
}
const sv = http.createServer((q, r) => {
  const u = new URL(q.url, 'http://x');
  // Chỉ nhận yêu cầu từ chính trang này, để trang web khác trong trình duyệt không điều khiển được.
  if (!/^(127\.0\.0\.1|localhost):\d+$/.test(q.headers.host ?? '') || (q.headers.origin && !/^http:\/\/(127\.0\.0\.1|localhost):/.test(q.headers.origin))) { r.writeHead(403).end(); return; }
  if (u.pathname === '/anh') {
    const gui = () => { r.setHeader('x-ban', phienBan); r.end(m.man.anh()); };
    if (+u.searchParams.get('v') !== phienBan) gui(); else { const h = setTimeout(() => { cho = cho.filter((f) => f !== g); r.writeHead(204).end(); }, 5000), g = () => { clearTimeout(h); gui(); }; cho.push(g); }
  } else if (u.pathname === '/trang-thai') {
    r.setHeader('content-type', 'application/json');
    r.end(JSON.stringify({ tat, thongBao, giay: m.bo.ns / 1e9, tocDo, pin: m.bo.pin, den: m.den, luot: m.man.luot().slice(-6), canhBao: m.man.canhBao.slice(-3).map((c) => c[1]), khoiDongLai: m.khoiDongLai, dienMan: m.bo.manCoDien(), rung: m.bo.exp.ra(3), loa: m.bo.exp.ra(4), ngon: m.bo.camUng.cham.length, log: m.log.slice(-3000) }));
  } else if (u.pathname === '/lenh' && q.method === 'POST') { let s = ''; q.on('data', (c) => { s += c; }); q.on('end', () => { try { hangDoi.push(JSON.parse(s)); r.writeHead(204).end(); } catch { r.writeHead(400).end(); } }); }
  else if (u.pathname === '/dung' && q.method === 'POST') { luuThe(); r.end('ok'); setTimeout(() => process.exit(0), 100); }
  else r.writeHead(404).end();
});
sv.listen(+cong, '127.0.0.1', () => console.log(`Máy ảo: http://127.0.0.1:${sv.address().port}`));
await bat(); vong();
