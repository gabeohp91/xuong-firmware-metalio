// Tạo ảnh thẻ exFAT nhỏ có vài tệp ở gốc: node the_exfat.mjs <ảnh ra.img> [MiB] <tệp> [tệp…]
// Dùng để thử firmware có nhận thẻ exFAT không: thẻ từ 64 GB bán sẵn thường được định dạng kiểu này.
import fs from 'fs';
import path from 'path';
const [ra, mb, ...tep] = process.argv.slice(2), CO = +mb << 20, P0 = 2048, TONG = CO / 512 - P0, CUM = 64, FAT0 = 128, SFAT = 128, HEAP = 256, SOCUM = Math.floor((TONG - HEAP) / CUM);
const d = Buffer.alloc(CO), o = (s) => (P0 + s) * 512, cum = (n) => o(HEAP + (n - 2) * CUM);
// bảng phân vùng: một phân vùng kiểu 07
d[446 + 4] = 7; d.writeUInt32LE(P0, 454); d.writeUInt32LE(TONG, 458); d.writeUInt16LE(0xaa55, 510);
// bản đồ cụm: 2 = bitmap, 3 = bảng chữ hoa, 4 = thư mục gốc, 5.. = tệp
let tiep = 5; const ds = tep.map((f) => { const n = fs.readFileSync(f), so = Math.max(1, Math.ceil(n.length / (CUM * 512))), c = tiep; tiep += so; n.copy(d, cum(c)); return { ten: path.basename(f), n: n.length, c, so }; });
const fat = (i, v) => d.writeUInt32LE(v >>> 0, o(FAT0) + i * 4); fat(0, 0xfffffff8); for (const i of [1, 2, 3, 4]) fat(i, 0xffffffff);
for (const t of ds) for (let i = 0; i < t.so; i++) fat(t.c + i, i === t.so - 1 ? 0xffffffff : t.c + i + 1);
for (let i = 2; i < tiep; i++) d[cum(2) + (i - 2 >> 3)] |= 1 << (i - 2 & 7);
const hoa = []; for (let i = 0; i < 0x7b; i++) hoa.push(i >= 0x61 ? i - 32 : i); hoa.push(0xffff, 0x10000 - 0x7b); const bh = Buffer.from(Uint16Array.from(hoa).buffer); bh.copy(d, cum(3));
const tong32 = (b, bo = () => false) => { let s = 0; b.forEach((v, i) => { if (!bo(i)) s = ((s >>> 1 | s << 31) + v) >>> 0; }); return s; }, tong16 = (b, bo) => { let s = 0; b.forEach((v, i) => { if (!bo(i)) s = ((s >>> 1 | s << 15) + v) & 0xffff; }); return s; };
let e = cum(4); const muc = (b) => { b.copy(d, e); e += b.length; };
{ const b = Buffer.alloc(32); b[0] = 0x81; b.writeUInt32LE(2, 20); b.writeUInt32LE(Math.ceil(SOCUM / 8), 24); muc(b); }
{ const b = Buffer.alloc(32); b[0] = 0x82; b.writeUInt32LE(tong32(bh), 4); b.writeUInt32LE(3, 20); b.writeUInt32LE(bh.length, 24); muc(b); }
for (const t of ds) {
  const ten = Buffer.from(t.ten, 'utf16le'), k = Math.ceil(t.ten.length / 15), b = Buffer.alloc(32 * (2 + k)), gio = (2026 - 1980 << 25 | 12 << 21 | 24 << 16) >>> 0;
  b[0] = 0x85; b[1] = 1 + k; b.writeUInt16LE(0x20, 4); for (const q of [8, 12, 16]) b.writeUInt32LE(gio, q);
  b[32] = 0xc0; b[33] = 1; b[35] = t.ten.length; b.writeUInt16LE(tong16(Buffer.from(t.ten.toUpperCase(), 'utf16le'), () => false), 36); b.writeUInt32LE(t.n, 40); b.writeUInt32LE(t.c, 52); b.writeUInt32LE(t.n, 56);
  for (let i = 0; i < k; i++) { b[64 + i * 32] = 0xc1; ten.copy(b, 66 + i * 32, i * 30, Math.min(ten.length, i * 30 + 30)); }
  b.writeUInt16LE(tong16(b, (i) => i === 2 || i === 3), 2); muc(b);
}
// vùng khởi động và bản dự phòng
const v = Buffer.alloc(12 * 512); Buffer.from('\xEB\x76\x90EXFAT   ', 'latin1').copy(v);
v.writeBigUInt64LE(BigInt(P0), 64); v.writeBigUInt64LE(BigInt(TONG), 72); [FAT0, SFAT, HEAP, SOCUM, 4, 0x4d455431].forEach((x, i) => v.writeUInt32LE(x, 80 + i * 4)); v.writeUInt16LE(0x100, 104); v[108] = 9; v[109] = Math.log2(CUM); v[110] = 1; v[111] = 0x80; v.writeUInt16LE(0xaa55, 510);
for (let i = 1; i < 9; i++) v.writeUInt32LE(0xaa550000, i * 512 + 508); const s = tong32(v.subarray(0, 11 * 512), (i) => i === 106 || i === 107 || i === 112); for (let i = 0; i < 128; i++) v.writeUInt32LE(s, 11 * 512 + i * 4);
v.copy(d, o(0)); v.copy(d, o(12)); fs.writeFileSync(ra, d); console.log(`${ra}: exFAT ${mb} MiB, ${ds.length} tệp`);
