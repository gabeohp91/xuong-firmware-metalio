// Thử chính bộ linh kiện ảo: nó phải bắt được thao tác nguy hiểm và cư xử như số đo trên máy thật.
import assert from 'assert/strict';
import { BoMach } from './linh_kien.mjs';
import { TamNen, RONG } from './tam_nen.mjs';
const MS = 1e6;
const moi = () => { const b = new BoMach(); b.ghi = (a, ...w) => b.giaoDich(a, w, 0); b.doc = (a, r, n) => b.giaoDich(a, [r], n); b.cho = (ms) => { b.ns += ms * MS; }; b.ghi(0x20, 6, 0xc0, 0xe3); return b; };
const len = (b) => { b.ghi(0x20, 2, 0x24, 0x14); b.cho(5); b.ghi(0x20, 2, 0x27, 0x14); b.cho(30); b.ghi(0x68, 1, 0x3f); };
const thu = {
  'nguồn màn lên đúng trình tự thì không báo lỗi': () => { const b = moi(); len(b); assert(b.manCoDien()); b.ghi(0x20, 2, 0x24, 0x14); b.ghi(0x20, 2, 0x20, 0x14); assert.equal(b.loi.length, 0); assert(!b.manCoDien()); },
  'PWR_GOOD: ngủ = 1, chỉ WAKEUP = 0, có nguồn = 1 (đo)': () => { const b = moi(), pg = () => b.doc(0x20, 0, 1)[0] >> 7; b.ghi(0x20, 2, 0x20, 0x14); assert.equal(pg(), 1); b.ghi(0x20, 2, 0x24, 0x14); b.cho(5); assert.equal(pg(), 0); len(b); assert.equal(pg(), 1); },
  'bắt được: hạ P1.4 khi màn có điện': () => { const b = moi(); len(b); b.ghi(0x20, 2, 0x27, 0x04); assert.match(b.loi[0][1], /P1\.4/); },
  'bắt được: hạ WAKEUP trước PWRUP': () => { const b = moi(); len(b); b.ghi(0x20, 2, 0x23, 0x14); assert.match(b.loi[0][1], /WAKEUP/); },
  'bắt được: ghi VCOM vào EEPROM': () => { const b = moi(); len(b); b.ghi(0x68, 4, 0x40); assert.match(b.loi[0][1], /EEPROM/); },
  'lệnh ngắt pin: đang dùng pin thì tắt máy, đang cắm sạc thì không': () => { const b = moi(); b.pin.usb = true; b.ghi(0x6b, 0x18, 1); assert(!b.matDien); b.pin.usb = false; b.ghi(0x6b, 0x18, 1); assert(b.matDien && !b.loi.length); },
  'bắt được: lái tấm nền khi chưa có điện': () => { const t = new TamNen(); t.batDauKhung(0, 0, 1, false, 0); t.dong(0, Buffer.alloc(RONG / 4, 0x55)); t.ketKhung(1); assert.equal(t.canhBao.length, 1); assert.equal(t.sang[0], 1); },
  'lái đen thì tối dần, lái trắng thì sáng lại': () => { const t = new TamNen(), l = (v, n) => { for (let i = 0; i < n; i++) { t.batDauKhung(0, 0, 1, true, 0); t.dong(0, Buffer.alloc(RONG / 4, v)); t.ketKhung(1); } }; l(0x55, 40); assert(t.sang[0] < .05); assert.equal(t.netDc[0], 40); l(0xaa, 40); assert(t.sang[0] > .95); assert.equal(t.netDc[0], 0); },
  'đồng hồ từ chối lần đầu sau khi bus nghỉ ở 400 kHz, lần sau được (đo)': () => { const b = moi(); b.cho(500); assert.equal(b.doc(0x51, 2, 7), null); assert.equal(b.doc(0x51, 2, 7).length, 7); b.i2cNhanh = false; b.cho(500); assert(b.doc(0x51, 2, 7)); },
  'cảm ứng trả lời bus trước, đủ 300 ms sau khi thả reset mới báo điểm': () => { const b = moi(); b.ghi(0x20, 2, 0x20, 0x10); b.ghi(0x20, 2, 0x20, 0x14); b.camUng.cham = [{ x: 10, y: 20 }]; b.cho(50); assert.equal(b.doc(0x38, 0xa3, 1), null); b.cho(150); assert.deepEqual(b.doc(0x38, 0xa3, 1), [0x64]); assert.deepEqual(b.doc(0x38, 2, 1), [0]); b.cho(150); assert.deepEqual(b.doc(0x38, 2, 1), [1]); },
  'tắt nguồn cần đủ 15 xung': () => { const b = moi(); for (let i = 0; i < 14; i++) { b.ghi(0x20, 3, 0x1c); b.ghi(0x20, 3, 0x14); } assert(!b.matDien); b.ghi(0x20, 3, 0x1c); assert(b.matDien); },
  'đọc dài bị cắt khúc vẫn nối tiếp': () => { const b = moi(), a = b.doc(0x55, 8, 32), c = b.giaoDich(0x55, [], 22), d = b.doc(0x55, 8, 54); assert.deepEqual([...a, ...c], d); },
};
let hong = 0; for (const [t, f] of Object.entries(thu)) { try { f(); console.log('ĐẠT ', t); } catch (e) { hong++; console.log('HỎNG', t, '\n    ', String(e.message).split('\n').slice(0, 6).join(' ')); } }
process.exit(hong ? 1 : 0);
