// Tệp trong bộ nhớ (cấp sẵn bằng globalThis.TEP), còn lại hỏi máy chủ nội bộ bằng yêu cầu đồng bộ.
import './chung.js';
const TEP = globalThis.TEP ??= new Map(), ten = (p) => p instanceof URL ? decodeURIComponent(p.pathname) : String(p);
const tai = (p) => { const x = new XMLHttpRequest(); x.open('GET', encodeURI(p), false); x.responseType = 'arraybuffer'; x.send(); if (x.status !== 200) throw new Error(`không có tệp ${p}`); return new Uint8Array(x.response); };
export const readFileSync = (p, kieu) => { const t = ten(p), b = TEP.get(t) ?? tai(t); return kieu ? new TextDecoder().decode(b) : Buffer.from(b.buffer, b.byteOffset, b.byteLength); };
export const existsSync = (p) => TEP.has(ten(p));
export const statSync = () => ({ isDirectory: () => false });
export const mkdirSync = () => {};
export const writeFileSync = (p, b) => { const t = ten(p); TEP.set(t, b); globalThis.daGhi?.(t, b); };
export default { readFileSync, existsSync, statSync, mkdirSync, writeFileSync };
