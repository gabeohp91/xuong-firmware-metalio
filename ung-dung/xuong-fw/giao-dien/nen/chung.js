// Buffer và process vừa đủ cho bộ kiểm định và chip ảo khi chạy trong luồng phụ của cửa sổ.
const MA_HOA = new TextEncoder(), GIAI = new TextDecoder();
export class Buffer extends Uint8Array {
  static alloc(n) { return new Buffer(n); }
  static from(a, o, n) { if (typeof a === 'string') return Buffer.from(MA_HOA.encode(a)); if (a instanceof ArrayBuffer) return new Buffer(a, o, n); const b = new Buffer(a.length); b.set(a); return b; }
  static concat(ds) { const b = new Buffer(ds.reduce((s, d) => s + d.length, 0)); let o = 0; for (const d of ds) { b.set(d, o); o += d.length; } return b; }
  get v() { return new DataView(this.buffer, this.byteOffset, this.byteLength); }
  writeUInt32BE(x, o = 0) { this.v.setUint32(o, x); return o + 4; }
  writeUInt32LE(x, o = 0) { this.v.setUint32(o, x, true); return o + 4; }
  writeUInt16LE(x, o = 0) { this.v.setUint16(o, x, true); return o + 2; }
  readUInt32BE(o = 0) { return this.v.getUint32(o); }
  readUInt32LE(o = 0) { return this.v.getUint32(o, true); }
  readUInt16LE(o = 0) { return this.v.getUint16(o, true); }
  copy(dich, o = 0) { dich.set(this, o); return this.length; }
  toString() { return GIAI.decode(this); }
}
globalThis.Buffer = Buffer;
export class Thoat extends Error {}
globalThis.process ??= { argv: [], env: {}, exit() { throw new Thoat('thoát'); } };
