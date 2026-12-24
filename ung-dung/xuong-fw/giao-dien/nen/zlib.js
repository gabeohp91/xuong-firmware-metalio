// PNG chỉ cần dòng zlib hợp lệ: dùng khối không nén, ảnh nhỏ và máy chủ ở ngay trên máy.
import './chung.js';
const BANG = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ n >>> 1 : n >>> 1; return n >>> 0; });
export const crc32 = (b) => { let c = 0xffffffff; for (const x of b) c = BANG[(c ^ x) & 255] ^ c >>> 8; return (c ^ 0xffffffff) >>> 0; };
export const deflateSync = (d) => {
  const n = Math.max(1, Math.ceil(d.length / 65535)), r = Buffer.alloc(2 + d.length + n * 5 + 4); r[0] = 0x78; r[1] = 1; let o = 2, a = 1, b = 0;
  for (let i = 0; i < n; i++) { const k = d.subarray(i * 65535, (i + 1) * 65535); r[o] = i === n - 1 ? 1 : 0; r.writeUInt16LE(k.length, o + 1); r.writeUInt16LE(~k.length & 0xffff, o + 3); r.set(k, o + 5); o += 5 + k.length; }
  for (const x of d) { a = (a + x) % 65521; b = (b + a) % 65521; } r.writeUInt32BE((b * 65536 + a) >>> 0, o); return r;
};
export default { crc32, deflateSync };
