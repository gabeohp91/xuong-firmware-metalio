// node kg_chay.mjs <thư mục fw> <ảnh thẻ> <ra> <lệnh...>: chạy firmware trên máy ảo chip theo chuỗi lệnh ngắn.
//   chay:<ms>  cham:x,y  giu:x,y  phim:<tên>[,ms]  vuot:x,y,x2,y2  anh:<tên>
import fs from 'fs'; import path from 'path'; import { deflateSync } from 'zlib';
import { MayAo, ghepFlash } from './may_ao.mjs';
const [fw, the, ra, ...lenh] = process.argv.slice(2);
const m = await MayAo.tao({ flash: ghepFlash(fw), theSd: new Uint8Array(fs.readFileSync(the)), boMach: JSON.parse(process.env.BO ?? '{}') });
const bang = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
const crc = (b) => { let c = ~0; for (const x of b) c = bang[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
const khoi = (t, d) => { const o = Buffer.alloc(12 + d.length); o.writeUInt32BE(d.length); o.write(t, 4, 'latin1'); d.copy(o, 8); o.writeUInt32BE(crc(o.subarray(4, 8 + d.length)), 8 + d.length); return o; };
const png = (a, w, h) => { const ih = Buffer.alloc(13); ih.writeUInt32BE(w); ih.writeUInt32BE(h, 4); ih[8] = 8; const d = Buffer.alloc((w + 1) * h); for (let y = 0; y < h; y++) a.copy(d, y * (w + 1) + 1, y * w, (y + 1) * w); return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), khoi('IHDR', ih), khoi('IDAT', deflateSync(d)), khoi('IEND', Buffer.alloc(0))]); };
fs.mkdirSync(ra, { recursive: true });
for (const l of lenh) {
  const [t, g = ''] = l.split(/:(.*)/s), s = g.split(',').map(Number); m.log += `\n[[${(m.bo.ns / 1e6).toFixed(0)} ms: ${l}]]\n`;
  if (t === 'chay') m.chay(+g); else if (t === 'cham') m.cham(s[0], s[1]); else if (t === 'giu') m.cham(s[0], s[1], 900); else if (t === 'vuot') m.vuot(...s);
  else if (t === 'phim') m.phim(g.split(',')[0], +(g.split(',')[1] ?? 120)); else if (t === 'anh') fs.writeFileSync(path.join(ra, g + '.png'), png(m.man.anh(), 684, 1216));
  else if (t === 'loan') {                                             // loan:<hạt>,<số thao tác>
    let x = s[0]; const ng = (n) => (x = (x * 1103515245 + 12345) & 0x7fffffff) % n, D = [[103, 1110], [262, 1110], [421, 1110], [580, 1110], [71, 138], [613, 138], [342, 608]];
    for (let i = 0; i < s[1] && !m.khoiDongLai && !m.bo.matDien; i++) {
      const k = ng(100), [a, b] = ng(100) < 35 ? D[ng(7)] : [10 + ng(664), 10 + ng(1196)];
      if (k < 62) m.cham(a, b); else if (k < 68) m.cham(a, b, 900); else if (k < 74) m.vuot(560, b, 120, b); else if (k < 78) m.vuot(a, 1000, a, 250); else if (k < 94) m.cham([100, 200, 300, 300][ng(4)], 1600); else m.phim(['tang', 'giam', 'boot'][ng(3)]);
      m.chay(150 + ng(700));
    }
  } else throw new Error('lệnh lạ ' + l);
}
fs.writeFileSync(path.join(ra, 'chay.log'), m.log);
console.log(JSON.stringify({ khoiDongLai: m.khoiDongLai, canhBao: m.man.canhBao, nguyHiem: m.bo.loi, luot: m.man.luot().map((l) => [l.luc_ms, l.khung, l.ms]) }));
