// Một phép thử kiểm định trong luồng phụ: chạy nguyên kiem_dinh.mjs, trả về dòng JSON cuối, ảnh và nhật ký.
import { Thoat } from '/chip/nen/chung.js';
const KD = '/chip/.source/xuong/kiem_dinh.mjs';
onmessage = async ({ data: { flash, the, ma } }) => {
  globalThis.TEP = new Map([['/flash', new Uint8Array(flash)], ['/the', new Uint8Array(the)]]);
  globalThis.daGhi = (t, b) => postMessage({ phan: t.split('.').at(-1), b: typeof b === 'string' ? new TextEncoder().encode(b) : new Uint8Array(b) });
  process.argv = ['', KD, '/flash', '/the', '/ra', ma];
  let kq = null; const ghi = console.log; console.log = (s) => { try { kq = JSON.parse(String(s).trim()); } catch { ghi(s); } };
  try { await import(KD); } catch (e) { if (!(e instanceof Thoat)) return postMessage({ phan: 'loi', b: String(e?.stack ?? e) }); }
  postMessage({ phan: 'kq', b: JSON.stringify(kq) });
};
