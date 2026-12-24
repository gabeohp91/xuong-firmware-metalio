// Cho firmware mở một tệp sách trên máy ảo rồi lật vài trang: mở được, từ chối hay sập?
//   node thu_tep.mjs <thư mục firmware | flash.bin> <ảnh thẻ SD chỉ có một sách> <tệp ảnh ra .png> [minh|dp] [giây ảo tối đa]
// Thời gian ở đây là giờ ảo, chỉ để so các tệp với nhau; máy thật chậm hơn vì PSRAM thật chậm hơn nhiều.
import fs from 'fs';
import path from 'path';
import { deflateSync, crc32 } from 'zlib';
import { MayAo, ghepFlash } from './may_ao.mjs';
const [fw, the, ra, loai = 'minh', toiDa = '45'] = process.argv.slice(2);
const png = (a, w, h) => {
  const khoi = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(crc32(b)); return Buffer.concat([l, b, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8;
  const r = Buffer.alloc((w + 1) * h); for (let y = 0; y < h; y++) Buffer.from(a.buffer, a.byteOffset + y * w, w).copy(r, y * (w + 1) + 1);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), khoi('IHDR', ih), khoi('IDAT', deflateSync(r)), khoi('IEND', Buffer.alloc(0))]);
};
const thuMuc = fs.statSync(fw).isDirectory();
const m = await MayAo.tao({ flash: thuMuc ? ghepFlash(fw) : new Uint8Array(fs.readFileSync(fw)), theSd: new Uint8Array(fs.readFileSync(the)), boMach: { i2cNhanh: loai !== 'dp' } });
const that0 = performance.now(), hetGio = () => performance.now() - that0 > 170e3;
/** Chờ tới khi màn đứng yên `yen` ms sau ít nhất một lượt vẽ mới; trả về giây ảo tới lượt vẽ cuối. */
const cho = (giay, yen = 3500) => {
  const t0 = m.bo.ns, n0 = m.man.khung.length; let r;
  while (m.bo.ns - t0 < giay * 1e9 && !hetGio()) { r = m.chay(250); if (r === 'mat_dien' || m.khoiDongLai) break; const k = m.man.khung.at(-1); if (m.man.khung.length > n0 && m.bo.ns - (k.xong ?? k.ns) > yen * 1e6) break; }
  return m.man.khung.length > n0 ? ((m.man.khung.at(-1).ns - t0) / 1e9).toFixed(1) : null;
};
const kq = { tep: path.basename(the, '.img'), fw: loai };
const sap = () => /Guru Meditation|abort\(\) was called|assert failed|Stack canary|CORRUPT HEAP/.exec(m.log)?.[0];
try {
  m.chay(loai === 'dp' ? 9000 : 6000);
  if (loai === 'dp') m.cham(476, 430); else { m.cham(342, 520); cho(6, 1200); m.cham(300, 204); }
  kq.mo = cho(+toiDa); fs.writeFileSync(ra, png(m.man.anh(), 684, 1216)); kq.lat = [];
  for (let i = 0; i < 3 && !m.khoiDongLai && !hetGio(); i++) { m.cham(...(loai === 'dp' ? [640, 640] : [300, 1600])); kq.lat.push(cho(20, 2000)); fs.writeFileSync(ra.replace('.png', `_${i + 1}.png`), png(m.man.anh(), 684, 1216)); }
} catch (e) { kq.loi = String(e).slice(0, 200); }
kq.khoiDongLai = m.khoiDongLai; kq.sap = sap() ?? null; kq.hetGioThat = hetGio(); kq.giay = +(m.bo.ns / 1e9).toFixed(1);
kq.nhatKy = m.log.split(/\r?\n/).filter((l) => /large|memory|alloc|OOM|heap|fail|too |E \(\d+\)|\[E\]/i.test(l) && !/i2c|nvs|Preferences|Wire/i.test(l)).slice(-5).map((l) => l.slice(0, 200));
console.log(JSON.stringify(kq));
