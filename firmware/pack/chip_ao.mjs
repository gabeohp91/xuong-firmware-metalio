// Chạy ảnh flash 16 MB trên chip ESP32-S31 ảo (esp-emulator của Espressif).
// node chip_ao.mjs <thư mục esp-emu> <flash.bin> <giây thật tối đa> <log> [dừng khi log khớp regex]
import fs from 'fs';
import { pathToFileURL } from 'url';

const [, , emu, flash, giay, tepLog, dungKhi] = process.argv;
const m = await import(pathToFileURL(emu + '/esp_emu.js').href);
m.initSync({ module: fs.readFileSync(emu + '/esp_emu_bg.wasm') });
const e = new m.WasmEmulator('esp32s31');
e.load_default_rom();
e.load_firmware(new Uint8Array(fs.readFileSync(flash)));
const mau = dungKhi ? new RegExp(dungKhi) : null;
const t0 = Date.now();
let log = '', loi = '', khoiDongLai = 0, khop = false;
try {
  while (Date.now() - t0 < giay * 1000 && !khop) {
    const r = e.run_batch(1000000);
    log += typeof r === 'string' ? r : (r?.output ?? '');
    if (e.faulted()) { loi = 'chip ảo dừng: ' + e.fault_report(); break; }
    if (e.needs_restart()) { log += '\n[[CHIP KHOI DONG LAI]]\n'; khoiDongLai++; e.restart(); }
    khop = !!mau && mau.test(log);
  }
} catch (x) { loi = String(x); }
fs.writeFileSync(tepLog, log);
console.log(JSON.stringify({ khop, khoiDongLai, giayAo: Number(e.emulated_us()) / 1e6, giayThat: (Date.now() - t0) / 1000, loi }));
