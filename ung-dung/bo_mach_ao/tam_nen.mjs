// Tấm nền E0470A14-AF 1216x684: nhận đúng dòng lái 2 bit/điểm của từng khung quét và tính lại độ sáng từng điểm.
// Mô hình quang học và tham số: khop_tam_nen.py. Chưa mô phỏng: nhiệt độ khác 25 °C, nền trắng sậm dần khi bị quét mà
// không được lái, và khác biệt giữa các tấm.
import fs from 'fs';
export const RONG = 1216, CAO = 684;
const T = JSON.parse(fs.readFileSync(new URL('./tam_nen.json', import.meta.url)));
const GIAY = 235, MUC = 30;                                    // độ sáng nền giấy và mực khi xuất ảnh
export class TamNen {
  constructor() {
    this.sang = new Float32Array(RONG * CAO).fill(1);          // 0 đen .. 1 trắng
    this.netDc = new Int16Array(RONG * CAO);                   // xung đen trừ xung trắng cộng dồn: lệch lâu dài thì hại tấm nền
    this.khung = []; this.k = null; this.canhBao = [];
  }
  batDauKhung(ns, y0, dong, dien, vcom) {
    if (this.k) this.canhBao.push([ns, 'khung trước bị cắt ngang']);
    this.k = { ns, y0, dong, dien, vcom, den: 0, trang: 0, xoaDong: 0 }; this.khung.push(this.k);
  }
  dong(i, d) {
    const k = this.k; if (!k) return;
    const o = (k.y0 + i) * RONG, s = this.sang, { kt, et, kd, ed } = T;
    for (let b = 0; b < d.length; b++) {
      const v = d[b]; if (!v) continue;
      for (let j = 0; j < 4; j++) {
        const m = (v >> (6 - 2 * j)) & 3; if (m !== 1 && m !== 2) continue;
        const p = o + b * 4 + j, x = s[p];
        if (m === 1) { k.den++; this.netDc[p]++; if (k.dien) s[p] = Math.max(0, x - kd * x * (1 - x + ed)); }
        else { k.trang++; this.netDc[p]--; if (k.dien) s[p] = Math.min(1, x + kt * (1 - x) * (x + et)); }
      }
    }
  }
  ketKhung(ns) {
    const k = this.k; if (!k) return;
    k.xong = ns; this.k = null;
    if (!k.dien && k.den + k.trang) this.canhBao.push([ns, 'có dữ liệu lái nhưng tấm nền chưa có điện']);
  }
  /** Ảnh 684x1216 như người dùng nhìn thấy, mỗi điểm một byte. */
  anh() {
    const o = Buffer.alloc(RONG * CAO);
    for (let y = 0; y < CAO; y++) for (let x = 0; x < RONG; x++) o[x * CAO + (CAO - 1 - y)] = MUC + (GIAY - MUC) * this.sang[y * RONG + x];
    return o;
  }
  /** Các lượt làm tươi: khung liền nhau cách dưới 40 ms. */
  luot() {
    const r = [];
    for (const k of this.khung) {
      if (!(k.den + k.trang)) continue;
      const c = r.at(-1);
      if (c && k.ns - c.het < 40e6) { c.khung++; c.den += k.den; c.trang += k.trang; c.het = k.xong ?? k.ns; } else r.push({ tu: k.ns, het: k.xong ?? k.ns, khung: 1, den: k.den, trang: k.trang });
    }
    return r.map((c) => ({ luc_ms: c.tu / 1e6 | 0, khung: c.khung, ms: Math.round((c.het - c.tu) / 1e6), den: c.den, trang: c.trang }));
  }
}
