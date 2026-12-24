// Máy ảo: chip ESP32-S31 (esp-emulator của Espressif) + bo mạch (linh_kien.mjs) + tấm nền (tam_nen.mjs).
// Chạy đúng tệp firmware sẽ nạp vào máy thật.
import fs from 'fs';
import path from 'path';
import { createRequire } from 'module';
import { pathToFileURL, fileURLToPath } from 'url';
import { BoMach, CHAN } from './linh_kien.mjs';
import { TamNen } from './tam_nen.mjs';

const GOC = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const EMU = path.join(GOC, '1_input/cong_cu/esp-emu-1.6.0');
export const CO_FLASH = 16 << 20;

/** Ghép bốn tệp firmware thành ảnh flash 16 MB. */
export function ghepFlash(dir) {
  const f = new Uint8Array(CO_FLASH).fill(0xff);
  for (const [ten, o] of [['bootloader.bin', 0x2000], ['partitions.bin', 0x8000], ['boot_app0.bin', 0xe000], ['firmware.bin', 0x10000]]) {
    const t = path.join(dir, ten);
    f.set(fs.readFileSync(fs.existsSync(t) ? t : path.join(GOC, '3_output/ban_tot/1/firmware', ten)), o);
  }
  return f;
}

let pb, M;
async function nap() {
  if (M) return;
  M = await import(pathToFileURL(path.join(EMU, 'esp_emu.js')).href);
  M.initSync({ module: fs.readFileSync(path.join(EMU, 'esp_emu_bg.wasm')) });
  const m = await import(pathToFileURL(path.join(EMU, 'esp_cosim_pb.js')).href);
  pb = (m.default ?? m).esp_cosim.v1;
}

const LCD_CAM = 0x20396000, AXI_DMA = 0x20348138;                 // thanh ghi bộ phát LCD; kênh xuất đầu tiên của AXI-DMA

export class MayAo {
  static async tao({ flash, theSd, boMach = {}, onLog = () => {} }) {
    await nap();
    const m = new MayAo();
    m.bo = new BoMach(boMach); m.man = new TamNen(); m.log = ''; m.onLog = onLog; m.khoiDongLai = 0; m.dem = { giaoDich: 0, khung: 0, dong: 0, matDong: 0 };
    const e = m.e = new M.WasmEmulator('esp32s31');
    e.load_default_rom();
    e.cosim_attach(1000);
    if (theSd) e.sd_attach(theSd, '');
    m.gui({ register: { protoVersion: pb.ProtoVersion.PROTO_VERSION_CURRENT, name: 'metalio-plus', claims: [
      ...[...m.bo.i2c.keys()].map((addr) => ({ i2c: { addr, sclPin: CHAN.SCL, sdaPin: CHAN.SDA } })),
      { gpio: { drivePins: { low: (1 << CHAN.EXP_INT) | (1 << CHAN.TOUCH_INT), high: 1 << (CHAN.BOOT - 32), unsigned: true }, watchPins: 0, pwmPins: (1 << CHAN.COOL) | (1 << CHAN.WARM) } },
    ] } });
    e.cosim_service(); m.nhan();
    if (!m.daNhan) throw new Error('chip ảo không nhận bo mạch: ' + m.tuChoi);
    m.bo.onInt = (len) => m.chan(CHAN.EXP_INT, len);
    m.chan(CHAN.EXP_INT, true); m.chan(CHAN.TOUCH_INT, true); m.chan(CHAN.BOOT, true);
    m.den = {}; m.denNk = [];
    e.load_firmware(flash);
    return m;
  }
  gui(p) { this.e.cosim_push_inbound('bo', pb.EmulatorMessage.encode(pb.EmulatorMessage.create({ simTimeNs: Math.round(this.bo.ns), ...p })).finish()); }
  chan(pin, level) { this.gui({ gpioDrive: { pin, level } }); }
  nhan() {
    for (;;) {
      const f = this.e.cosim_take_outbound();
      if (!f || !f.length) return;
      const n = f[0] | f[1] << 8;
      if (f[2] !== 0x40) continue;                                  // bản tin chung: không cần
      const t = pb.EmulatorMessage.decode(f.subarray(2 + n));
      if (t.registerAck) { this.daNhan = t.registerAck.accepted; this.tuChoi = t.registerAck.rejectReason; }
      else if (t.busRequest) {
        const r = t.busRequest, i = r.i2c;
        this.bo.ns = Number(t.simTimeNs) || this.bo.ns; this.dem.giaoDich++;
        const d = this.bo.giaoDich(i.addr, i.write, i.readLen);
        this.gui({ busReply: { correlationId: r.correlationId, ack: d !== null, data: Uint8Array.from(d ?? []), op: pb.BusOp.BUS_OP_I2C } });
      } else if (t.pwmState) { const s = Number(t.pwmState.periodNs) ? Number(t.pwmState.highNs) / Number(t.pwmState.periodNs) : 0; this.den[t.pwmState.pin] = s; this.denNk.push([this.bo.ns, t.pwmState.pin, s]); }
    }
  }
  u32(a) { const b = this.e.read_memory(a, 4); return (b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24) >>> 0; }
  /** Kênh AXI-DMA đang cấp dữ liệu cho bộ phát LCD (PERI_SEL = 0 và đã có hàng đợi); null nếu chưa có. */
  kenhLcd() {
    for (let c = 0; c < 3; c++) { const b = AXI_DMA + c * 0x68; if ((this.u32(b + 0x44) & 63) === 0 && this.u32(b + 0x24)) return b; }
    return null;
  }
  /**
   * Đọc dữ liệu lái tấm nền ngay tại bộ phát LCD của chip, nên không phụ thuộc firmware viết bằng thư viện nào:
   * bit START mở và đóng một khung; thanh ghi định thời cho số dòng và số byte mỗi dòng; DMA cho biết khối đang phát.
   * Khối đang phát thì chắc chắn đã được nạp xong.
   */
  batKhung() {
    const chay = this.u32(LCD_CAM + 0x14) >>> 27 & 1, k = this.kh;
    if (!chay) { if (k) this.dongKhung(); return; }
    if (!k) {
      const b = this.kenhLcd(); if (b === null) return;
      const cao = (this.u32(LCD_CAM + 0x1c) & 0x3ff) + 1, rong = (this.u32(LCD_CAM + 0x20) & 0xfff) + 1;
      if (rong < 304 || rong > 306 || cao > 700) { this.laLung = `${rong} byte x ${cao} dòng`; return; }          // không phải tấm nền này
      const dau = this.u32(b + 0x24), y0 = cao < 684 ? this.dongDau(dau, cao) : 0;
      this.kh = { b, cao, rong, y0, d: dau, nhom: [], tiep: 0, byte: 0, dem: new Uint8Array(rong * cao + 8192), dong: 0, tu: this.bo.ns };
      this.dem.khung++; this.man.batDauKhung(this.bo.ns, y0, Math.min(cao, 684 - y0), this.bo.manCoDien(), this.bo.tps.vcom);
      return this.layKhoi(dau);
    }
    const d = this.u32(k.b + 0x34); if (d === k.d) return;
    k.d = d; if (k.nhom.includes(d)) return;
    // Lấy mẫu thưa quá thì đi theo hàng đợi tới đệm đang phát; đệm đã qua có thể đã bị nạp đè nên ghi lại là đáng ngờ.
    for (let i = 0, n = k.tiep; i < 6 && n; i++, n = k.tiep) { this.layKhoi(n); if (k.nhom.includes(d)) break; this.dem.matDong++; }
  }
  /** Đọc trọn một đệm: các mảnh nối nhau tới mảnh có cờ EOF. */
  layKhoi(d) {
    const k = this.kh; k.nhom = [];
    for (let i = 0; i < 40 && d; i++) {
      const w = this.u32(d), n = w >>> 12 & 0xfff, a = this.u32(d + 4); k.nhom.push(d); d = k.tiep = this.u32(d + 8);
      if (n && k.byte < k.rong * k.cao) { k.dem.set(this.e.read_memory(a, n), k.byte); k.byte += n; }
      if (w & 0x40000000) break;
    }
    const le = k.rong - 304 & 1;                                      // 305 byte: byte đầu là phần đệm trước dòng
    for (; (k.dong + 1) * k.rong <= k.byte && k.dong < Math.min(k.cao, 684 - k.y0); k.dong++) { this.man.dong(k.dong, k.dem.subarray(k.dong * k.rong + le, k.dong * k.rong + le + 304)); this.dem.dong++; }
  }
  dongKhung() { const k = this.kh; this.kh = null; if (k.dong < Math.min(k.cao, 684 - k.y0)) this.dem.thieu = (this.dem.thieu ?? 0) + 1; this.man.ketKhung(this.bo.ns); }
  /** Vẽ một dải: chip không cho biết dải bắt đầu ở dòng nào, phải tìm cặp (dòng đầu, số dòng) cạnh biến giữ hai đệm phát. */
  dongDau(dau, cao) {
    if (this.oDong) { const y = this.u32(this.oDong), l = this.u32(this.oDong + 4); if (l === cao && y + l <= 688) return y; }
    const n = 0x80000, r = Buffer.alloc(n); for (let o = 0; o < n; o += 4096) r.set(this.e.read_memory(0x2f000000 + o, 4096), o);
    const b0 = this.u32(dau + 4);
    for (let i = 0; i + 4 < n; i += 4) {
      if (r.readUInt32LE(i) !== b0 || r.readUInt32LE(i + 4) >>> 20 !== 0x2f0) continue;
      for (let j = i; j < i + 400 && j + 8 < n; j += 4) { const y = r.readUInt32LE(j), l = r.readUInt32LE(j + 4); if (l === cao && y > 0 && y + l <= 688) { this.oDong = 0x2f000000 + j; return y; } }
    }
    this.dem.khongRoDai = (this.dem.khongRoDai ?? 0) + 1; return 0;
  }
  /** Chạy thêm `ms` mili giây ảo. */
  chay(ms, dungKhi) {
    const dich = this.bo.ns + ms * 1e6, e = this.e, lan0 = this.khoiDongLai;
    while (this.bo.ns < dich) {
      const buoc = this.bo.tuPwrup !== null || this.kh ? 60 : 1000;                // µs; đệm 8 dòng quay vòng mỗi ~130 µs
      const cuoi = Number(e.cycles()) + Math.max(1, Math.round(buoc * Number(e.cycles_per_us())));
      for (let c; (c = Number(e.cycles())) < cuoi;) {
        const s = e.run_until(cuoi - c);
        if (s) { this.log += s; this.onLog(s); }
        this.nhan();
        if (e.faulted()) throw new Error('chip ảo dừng: ' + e.fault_report());
        if (e.needs_restart()) { this.khoiDongLai++; this.log += '\n[[CHIP KHOI DONG LAI]]\n'; e.restart(); break; }
      }
      const us = Number(e.emulated_us());
      this.bo.ns = us * 1000; if (us * 1000 < dich - ms * 1e6 - 1e6) return 'khoi_dong_lai';
      if (this.khoiDongLai - lan0 > 2) return 'khoi_dong_lai';                       // sập ngay từ đầu, lặp mãi: đồng hồ về 0 nên không bao giờ tới đích
      this.bo.capNhatInt();
      if (this.bo.tuPwrup !== null || this.kh) this.batKhung();
      // SDK giữ nguồn 1 giây sau mỗi lượt vẽ; quá 1,5 giây không lái mà tấm nền vẫn có điện là lỗi.
      const cuoi2 = this.man.khung.at(-1);
      if (cuoi2 && this.bo.manCoDien() && this.bo.ns - (cuoi2.xong ?? cuoi2.ns) > 1.5e9 && this.bo.ns - this.bo.tuPwrup > 1.5e9 && this.daBaoDien !== this.bo.tuPwrup) { this.daBaoDien = this.bo.tuPwrup; this.bo.nguyHiem('để điện trên tấm nền quá 1,5 giây mà không vẽ'); }
      if (this.bo.matDien) return 'mat_dien';
      if (dungKhi?.(this)) return 'khop';
    }
    return 'het_gio';
  }
  phim(ten, ms = 120) {
    if (ten === 'boot') { this.chan(CHAN.BOOT, false); this.chay(ms); this.chan(CHAN.BOOT, true); }
    else { this.bo.phim[ten] = true; this.bo.capNhatInt(); this.chay(ms); this.bo.phim[ten] = false; this.bo.capNhatInt(); }
  }
  cham(x, y, ms = 80) {
    this.bo.camUng.cham = [{ x, y, bat: true }]; this.chan(CHAN.TOUCH_INT, false); this.chay(15);
    this.bo.camUng.cham = [{ x, y }]; this.chay(ms); this.bo.camUng.cham = []; this.chan(CHAN.TOUCH_INT, true); this.chay(20);
  }
  vuot(x0, y0, x1, y1, ms = 200) {
    this.chan(CHAN.TOUCH_INT, false);
    for (let i = 0; i <= 10; i++) { this.bo.camUng.cham = [{ x: Math.round(x0 + (x1 - x0) * i / 10), y: Math.round(y0 + (y1 - y0) * i / 10), bat: !i }]; this.chay(ms / 10); }
    this.bo.camUng.cham = []; this.chan(CHAN.TOUCH_INT, true); this.chay(20);
  }
}
