// Máy ảo đúng chip trong luồng phụ: chạy nguyên cua_so.mjs, nhận yêu cầu của trang qua postMessage.
import { Thoat } from '/chip/nen/chung.js';
let the = null;
globalThis.daGhi = (t, b) => { if (t === '/the') the = b; };
process.exit = () => {};
onmessage = async ({ data: q }) => {
  if (q.mo) {
    globalThis.TEP = new Map([['/flash', new Uint8Array(q.flash)], ['/the', new Uint8Array(q.the)]]);
    process.argv = ['', '/x', '/flash', '/the', '0'];
    try { await import('/chip/.source/bo_mach_ao/cua_so.mjs'); postMessage({ san: true }); } catch (e) { if (!(e instanceof Thoat)) postMessage({ loi: String(e?.message ?? e) }); }
    return;
  }
  nhanYeuCau(q.duong, q.than, (ma, dau, b) => {
    // Lệnh dừng: cất ảnh thẻ về trang để lần bật sau còn nguyên những gì firmware đã ghi.
    if (q.duong === '/dung') { const b2 = the && Uint8Array.from(the); return postMessage({ so: q.so, ma, the: b2 }, b2 ? [b2.buffer] : []); }
    const d = b === undefined ? null : typeof b === 'string' ? b : Uint8Array.from(b); postMessage({ so: q.so, ma, dau, b: d }, d instanceof Uint8Array ? [d.buffer] : []);
  });
};
