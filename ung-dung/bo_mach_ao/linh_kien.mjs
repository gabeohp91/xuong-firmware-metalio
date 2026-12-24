// Các linh kiện trên bo mạch Metalio E-Ink 4 Plus (đời 1.3/1.4), nói chuyện với chip ESP32-S31 ảo qua I2C và GPIO.
// Nguồn từng thanh ghi: .research/research_phan_cung/evidence/khao_sat_ma_hang.md
// Giá trị thanh ghi và cách phản ứng ghi "đo" là số lấy từ máy thật: evidence/do_may_that_1..3*.txt (23/12/2026).
// Thời gian là ns của đồng hồ ảo. Linh kiện không biết gì về firmware.

export const CHAN = { SDA: 0, SCL: 1, EXP_INT: 2, TOUCH_INT: 5, COOL: 6, WARM: 7, USB_SW: 36, BOOT: 61 };
const MS = 1_000_000;
const bcd = (n) => ((n / 10 | 0) << 4) | (n % 10);

/** Bộ mở rộng chân TCA9555, 0x20. Cổng 0 là bit 0-7, cổng 1 là bit 8-15. */
class Tca9555 {
  constructor(bo) { this.bo = bo; this.out = 0xffff; this.pol = 0; this.cfg = 0xffff; this.reg = 0; this.daDoc = null; }
  muc() {                                    // mức điện thật ở 16 chân
    let v = 0xffff;                          // phím và INT kéo lên
    const b = this.bo;
    if (b.tpsThuc() && !b.pwrGood()) v &= ~(1 << 7);              // đo: TPS ngủ thì chân PWR_GOOD đọc ra 1, chỉ về 0 khi TPS thức mà chưa lên nguồn
    if (b.phim.tang) v &= ~(1 << 8);
    if (b.phim.giam) v &= ~(1 << 9);
    if (b.phim.nguon) v &= ~(1 << 15);
    return ((this.out & ~this.cfg) | (v & this.cfg)) & 0xffff;
  }
  ra(bit) { return !((this.cfg >> bit) & 1) && !!((this.out >> bit) & 1); }
  bus(w, n) {
    if (w.length) {
      this.reg = w[0] & 7;
      for (let i = 1; i < w.length; i++) {
        const r = this.reg ^ ((i - 1) & 1), hi = r & 1, d = w[i];
        const dat = (x) => hi ? (x & 0x00ff) | (d << 8) : (x & 0xff00) | d;
        if (r >> 1 === 1) this.out = dat(this.out);
        else if (r >> 1 === 2) this.pol = dat(this.pol);
        else if (r >> 1 === 3) this.cfg = dat(this.cfg);
      }
      if (w.length > 1) this.bo.doiChan();
    }
    const ra = [];
    for (let i = 0; i < n; i++) {
      const r = this.reg ^ (i & 1);
      let v = [this.muc() ^ this.pol, this.out, this.pol, this.cfg][r >> 1];
      if (r >> 1 === 0) this.daDoc = this.muc();
      ra.push((r & 1 ? v >> 8 : v) & 0xff);
    }
    this.reg ^= n & 1;
    if (n) this.bo.capNhatInt();
    return ra;
  }
}

/** Nguồn màn hình TPS65185, 0x68. Chỉ trả lời khi có điện vô tuyến (P1.4) và WAKEUP cao. */
class Tps65185 {
  constructor(bo) { this.bo = bo; this.r = new Uint8Array(32); this.datLai(); }
  datLai() { this.r.fill(0); this.r.set([0, 0, 3, 0x7d, 0, 0x7f, 0xfe, 0, 0, 0xe4, 0x55, 0x1e, 0xe0, 0x20, 0x78, 0, 0x65]); /* đo */ }
  bus(w, n) {
    if (!this.bo.tpsThuc()) { this.daNgu = true; return null; }
    if (w.length) {
      this.reg = w[0];
      for (let i = 1; i < w.length; i++) {
        const r = (this.reg + i - 1) & 31; this.r[r] = w[i];
        if (r === 13 && w[i] & 0x80) { this.r[13] = 0x20; this.r[0] = this.bo.pin.nhietDo; }
        if (r === 4 && w[i] & 0x40) this.bo.nguyHiem('ghi VCOM vào EEPROM của TPS65185 (chỉ chịu được 100 lần)');
      }
      if (this.reg <= 4 && this.reg + w.length - 1 > 4 && this.r[4] & 0x80) this.doTu = this.bo.ns;      // bắt đầu đo VCOM
    }
    if (this.doTu != null && this.bo.ns - this.doTu >= this.bo.t.doVcomMs * MS) {                         // đo xong: trả mã VCOM, báo ACQC
      const ma = Math.round(-this.bo.vcomTam / 10); this.doTu = null;
      this.r[3] = ma & 255; this.r[4] = (this.r[4] & 0x7e) | (ma >> 8 & 1); this.r[7] |= 0x02;
    }
    this.r[0x0f] = this.bo.pwrGood() && (this.r[1] & 0x3f) === 0x3f ? 0xfa : 0;
    const ra = Array.from({ length: n }, (_, i) => this.r[(this.reg + i) & 31]);
    if (n && this.reg <= 7 && this.reg + n > 7) this.r[7] = 0;                                              // đọc INT1 thì xoá cờ
    this.reg += n;
    return ra;
  }
  get vcom() { return -(((this.r[4] & 1) << 8) | this.r[3]) * 10; }
}

/** Cảm ứng FT6336U, 0x38. Toạ độ dọc 684x1216; ba phím dưới kính ở y=1600. Tài liệu chip: 300 ms sau khi thả reset mới bắt đầu báo điểm; bus thì trả lời sớm hơn (100 ms là giả định, chưa đo). */
class Ft6336u {
  constructor(bo) { this.bo = bo; this.r = new Uint8Array(256); this.r[0x9f] = 0x26; this.r.set([0x0f, 0, 0x0c, 0, 0, 0xa0, 1, 4, 0x0a, 0x28], 0x80); this.r.set([2, 0x30, 0x0e, 0x64, 0, 1, 4, 0, 0x11, 0x0f], 0xa0); /* đo */ this.cham = []; }
  bus(w, n) {
    if (!this.bo.camUngSong()) return null;
    if (w.length) { this.reg = w[0]; for (let i = 1; i < w.length; i++) this.r[(this.reg + i - 1) & 255] = w[i]; }
    const cham = this.bo.camUngBaoDiem() ? this.cham : [];
    this.r.fill(0, 1, 15); this.r[2] = cham.length;
    cham.forEach((c, i) => {
      const o = 3 + i * 6;
      this.r[o] = (c.bat ? 0 : 2) << 6 | c.x >> 8; this.r[o + 1] = c.x & 255;
      this.r[o + 2] = i << 4 | c.y >> 8; this.r[o + 3] = c.y & 255; this.r[o + 4] = 40; this.r[o + 5] = 0x10;
    });
    const o = this.reg; this.reg += n; return Array.from({ length: n }, (_, i) => this.r[(o + i) & 255]);
  }
}

/** Đo pin BQ27220, 0x55: thanh ghi 16 bit, byte thấp trước. */
class Bq27220 {
  constructor(bo) { this.bo = bo; this.cmd = 0; }
  gia(r) {
    const p = this.bo.pin;
    switch (r) {                                               // đo: bản chụp 0x00-0x3D khi đầy pin, đang cắm sạc
      case 0x06: case 0x28: return Math.round((p.nhietDo + 273.15) * 10);
      case 0x08: return p.mV;
      case 0x0a: return p.sac || p.usb ? 0x4028 : 0x4029;      // có pin; bit 0 là đang xả
      case 0x0c: case 0x14: return p.mA & 0xffff;
      case 0x10: return Math.round(p.dungLuong * p.phanTram / 100);
      case 0x12: case 0x3c: return p.dungLuong;
      case 0x04: case 0x0e: case 0x16: case 0x26: case 0x38: return 0xffff;
      case 0x2c: return p.phanTram; case 0x2e: return 100;
      case 0x30: return 0x1068; case 0x32: return 0xc8; case 0x34: return 0x96; case 0x36: return 0xaf;
      case 0x3a: return 0x00a6;
      default: return 0;
    }
  }
  bus(w, n) {
    if (w.length) this.cmd = w[0];
    const o = this.cmd; this.cmd += n;
    return Array.from({ length: n }, (_, i) => { const a = o + i; return (this.gia(a & ~1) >> (a & 1 ? 8 : 0)) & 255; });
  }
}

/** Sạc CX25601N, 0x6B. */
class Cx25601n {
  constructor(bo) {
    this.bo = bo; this.r = new Uint8Array(256); this.r[0x38] = 2;
    this.r.set([0xff, 0xff, 0, 3, 0xc0, 0x0d, 0, 3, 0x60, 0x0e, 0x20, 3, 0xc0, 0x0f, 0, 0x0b, 0xc0, 0, 0x30, 0, 7, 0x1c, 0xa0, 0x4f, 0, 0xc0, 0xbd, 0x25, 0x3f, 0, 0x10, 0, 0, 0, 0, 0x1c, 8, 0]);   // đo, sau khi dpReader cấu hình
  }
  bus(w, n) {
    if (w.length) { this.reg = w[0]; for (let i = 1; i < w.length; i++) this.r[(this.reg + i - 1) & 255] = w[i]; }
    const p = this.bo.pin;
    if (w.length > 1 && w[0] === 0x70) { this.mo = [...(this.mo ?? []), w[1]].slice(-3); if (this.mo.join() === '80,87,68') this.r[0x70] = 3; }   // 50 57 44: mở khoá
    if (w.length > 1) this.bo.ghiSac++;
    if (w.length > 1 && w[0] === 0x18 && w[1] & 1) { this.bo.suKien.push([this.bo.ns, 'ngat_pin']); if (!this.bo.pin.usb) this.bo.matDien = true; }      // cách tắt máy của vài firmware (Monoleaf, MOGO) khi pin cạn; đang cắm sạc thì máy vẫn có điện
    this.r[0x1e] = p.sac ? 1 << 3 : 0; this.r[0x1f] = p.usb ? 0 : 0x80;
    const o = this.reg; this.reg += n; return Array.from({ length: n }, (_, i) => this.r[(o + i) & 255]);
  }
}

/** Đồng hồ PCF8563, 0x51. Đo ở 400 kHz: lần truy cập đầu sau khi bus nghỉ bị từ chối (nghỉ 500 ms: 18/18, 50 ms: khoảng một nửa,
 *  5 ms ngay sau khi đọc chip pin: 6/6); lần thử lại luôn được. Ở 100 kHz không lần nào hỏng. */
class Pcf8563 {
  constructor(bo) { this.bo = bo; this.r = new Uint8Array(16); this.lech = 0; }
  bus(w, n) {
    if (this.bo.dongHoTuChoi) { this.tuChoi = (this.tuChoi ?? 0) + 1; if (this.tuChoi <= this.bo.dongHoTuChoi) return null; this.tuChoi = 0; }
    if (this.bo.i2cNhanh && this.bo.nghiMs >= (this.bo.chipTruoc === 0x55 ? 5 : 50)) return null;
    if (w.length) {
      this.reg = w[0] & 15;
      for (let i = 1; i < w.length; i++) this.r[(this.reg + i - 1) & 15] = w[i];
      if (w.length >= 7 && this.reg <= 3) {
        const d = (v, m) => (v & 15) + ((v & m) >> 4) * 10, r = this.r;
        this.lech = Date.UTC(2000 + d(r[8], 0xf0), d(r[7], 0x10) - 1, d(r[5], 0x30), d(r[4], 0x30), d(r[3], 0x70), d(r[2], 0x70)) - this.bo.gio0 - this.bo.ns / MS;
      }
    }
    const t = new Date(this.bo.gio0 + this.bo.ns / MS + this.lech);
    this.r.set([bcd(t.getUTCSeconds()), bcd(t.getUTCMinutes()), bcd(t.getUTCHours()), bcd(t.getUTCDate()), t.getUTCDay(), bcd(t.getUTCMonth() + 1), bcd(t.getUTCFullYear() % 100)], 2);
    const o = this.reg; this.reg += n; return Array.from({ length: n }, (_, i) => this.r[(o + i) & 15]);
  }
}

/** Gia tốc SC7A20H, 0x19: đọc nhiều byte khi bit 7 của địa chỉ bật. */
class Sc7a20h {
  constructor(bo) { this.bo = bo; this.r = new Uint8Array(128); this.r[0x0f] = 0x11; }
  bus(w, n) {
    if (w.length) { this.reg = w[0] & 127; this.tang = w[0] >> 7; for (let i = 1; i < w.length; i++) this.r[(this.reg + (this.tang ? i - 1 : 0)) & 127] = w[i]; }
    const [x, y, z] = this.bo.nghieng.map((g) => Math.round(g * 16384) & 0xffff);
    this.r[0x27] = 0x0f; this.r.set([x & 255, x >> 8, y & 255, y >> 8, z & 255, z >> 8], 0x28);
    const o = this.reg; if (this.tang) this.reg += n; return Array.from({ length: n }, (_, i) => this.r[(o + (this.tang ? i : 0)) & 127]);
  }
}

export class BoMach {
  constructor(tuyChon = {}) {
    this.ns = 0;
    // Thời gian lên điện: PWR_GOOD sau PWRUP, hiệu chỉnh theo máy thật khi có số đo.
    this.t = { pwrGoodMs: 20, camUngMs: 100, camUngDiemMs: 299, doVcomMs: 60, wakeupMs: 2, soXungTat: 15, ...tuyChon.thoiGian };
    this.phim = { nguon: false, tang: false, giam: false };
    this.pin = { phanTram: 80, mV: 3950, mA: -60, dungLuong: 1870, nhietDo: 27, sac: false, usb: true, ...tuyChon.pin };
    this.vcomTam = tuyChon.vcomTam ?? -1200;                                   // VCOM thật của tấm nền, mV
    this.i2cNhanh = tuyChon.i2cNhanh ?? true;                                  // firmware chạy bus 400 kHz (firmware hãng: 100 kHz)
    this.dongHoTuChoi = tuyChon.dongHoTuChoi ?? 0;                             // đồng hồ từ chối n lần trước mỗi lần đọc được
    this.nghieng = [0, 0, 1];
    this.gio0 = tuyChon.gio ?? Date.UTC(2026, 0, 15, 8, 30, 0);
    this.exp = new Tca9555(this); this.tps = new Tps65185(this); this.camUng = new Ft6336u(this);
    this.i2c = new Map([[0x20, this.exp], [0x68, this.tps], [0x38, this.camUng], [0x55, new Bq27220(this)], [0x6b, new Cx25601n(this)], [0x51, new Pcf8563(this)], [0x19, new Sc7a20h(this)]]);
    for (const a of tuyChon.hong ?? []) this.i2c.set(a, { bus: () => null });
    this.tuPwrup = null; this.tuReset = null; this.matDien = false; this.xungTat = 0; this.suKien = [];
    this.nhatKy = []; this.loi = []; this.ghiSac = 0;
    this.int = true; this.onInt = () => {};
  }
  tpsThuc() { return this.tuWake != null && this.ns - this.tuWake >= this.t.wakeupMs * MS; }
  pwrGood() { return this.tpsThuc() && this.tuPwrup !== null && this.ns - this.tuPwrup >= this.t.pwrGoodMs * MS; }
  camUngSong() { return this.exp.ra(5) && this.tuReset !== null && this.ns - this.tuReset >= this.t.camUngMs * MS; }
  camUngBaoDiem() { return this.camUngSong() && this.ns - this.tuReset >= this.t.camUngDiemMs * MS; }
  /** Điện áp đang đặt lên tấm nền: có nguồn, có VCOM. */
  manCoDien() { return this.pwrGood() && (this.tps.r[1] & 0x3f) === 0x3f && this.exp.ra(0); }
  doiChan() {
    if (this.tuPwrup !== null && this.exp.ra(1) && !this.exp.ra(12)) this.nguyHiem('hạ P1.4 khi nguồn tấm nền đang bật');
    if (this.tuPwrup !== null && this.exp.ra(1) && !this.exp.ra(2)) this.nguyHiem('hạ WAKEUP trước PWRUP');
    if (!(this.exp.ra(2) && this.exp.ra(12))) this.tuWake = null; else this.tuWake ??= this.ns;
    const pw = this.exp.ra(1) && this.tuWake != null;
    if (pw && this.tuPwrup === null) { this.tuPwrup = this.ns; this.suKien.push([this.ns, 'nguon_man_bat']); }
    if (!pw && this.tuPwrup !== null) { this.suKien.push([this.ns, 'nguon_man_tat', (this.ns - this.tuPwrup) / MS]); this.tuPwrup = null; }
    if (this.tuWake == null) this.tps.r[1] = 0;
    const rs = this.exp.ra(10);
    if (rs && this.tuReset === null) this.tuReset = this.ns;
    if (!rs) this.tuReset = null;
    const xung = this.exp.ra(11);                      // chip công tắc nguồn ngắt điện sau chuỗi xung P1.3
    if (xung && !this.xungCu && ++this.xungTat >= this.t.soXungTat) this.matDien = true;
    this.xungCu = xung;
  }
  nguyHiem(t) { this.loi.push([this.ns / MS | 0, t]); }
  capNhatInt() {
    const len = this.exp.daDoc === null || this.exp.muc() === this.exp.daDoc;
    if (len !== this.int) { this.int = len; this.onInt(len); }
  }
  giaoDich(addr, w, n) {
    const d = this.i2c.get(addr);
    this.nghiMs = (this.ns - (this.nsTruoc ?? -1e12)) / MS; this.nsTruoc = this.ns;
    const kq = d ? d.bus(w, n) : null;
    this.chipTruoc = addr;
    this.nhatKy.push([this.ns, addr, w[0], w.length, n, kq !== null]);
    return kq;
  }
}
