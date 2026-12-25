// Thử màn Kho firmware (thêm, xoá, lấy lại, cài vào máy) trong một dự án giả với một máy giả. Không đụng máy thật, mất chưa tới một phút.
//   node thu_kho.mjs <xuong-firmware.exe> <thư mục nháp>
import fs from 'fs';
import path from 'path';
import { createHash } from 'crypto';
import { execFileSync, spawn } from 'child_process';
import { fileURLToPath } from 'url';

const DAY = path.dirname(fileURLToPath(import.meta.url)), GOC = path.resolve(DAY, '../../..'), [exe, nhap] = process.argv.slice(2);
const T = path.join(nhap, 'du_an'), nghi = (ms) => new Promise((r) => setTimeout(r, ms)), bam = (f) => createHash('sha256').update(fs.readFileSync(f)).digest('hex');
let hong = 0; const ghi = (ten, dat, them = '') => { hong += !dat; console.log(`${dat ? 'ĐẠT ' : 'HỎNG'} ${ten}${them ? `  [${them}]` : ''}`); };

fs.rmSync(nhap, { recursive: true, force: true, maxRetries: 20, retryDelay: 500 }); fs.mkdirSync(T, { recursive: true });
const BT = path.join(GOC, '3_output/ban_tot'), so = fs.readdirSync(BT).map(Number).filter(Boolean).sort((a, b) => b - a);
// Hai bản phải khác số phiên bản, vì ứng dụng nhận bản trong máy theo số đó.
const soBan = (n) => fs.readFileSync(path.join(BT, `${n}/firmware/firmware.bin`)).toString('latin1', 48, 80).split('\0')[0], MOI = so[0], [CU, KHAC] = so.filter((n) => soBan(n) !== soBan(MOI));
for (const n of [MOI, CU]) fs.cpSync(path.join(BT, `${n}`), path.join(T, '3_output/ban_tot', `${n}`), { recursive: true, preserveTimestamps: true });
fs.cpSync(path.join(GOC, '2_process/kg_the'), path.join(T, '2_process/kg_the'), { recursive: true });
// Máy giả: bản cũ ở ngăn đầu và đang chạy, bản mới ở ngăn kia.
const may = path.join(nhap, 'may_gia.bin'), flash = Buffer.alloc(16 << 20, 255);
for (const [n, f, dc] of [[CU, 'bootloader', 0x2000], [CU, 'partitions', 0x8000], [CU, 'boot_app0', 0xe000], [CU, 'firmware', 0x10000], [MOI, 'firmware', 0x7c0000]]) fs.readFileSync(path.join(BT, `${n}/firmware/${f}.bin`)).copy(flash, dc);
fs.writeFileSync(may, flash); const bamDau = bam(may);

const sv = spawn(exe, ['--khong-cua-so', '--goc', T], { env: { ...process.env, XUONG_MAY_GIA: may }, stdio: ['ignore', 'pipe', 'inherit'], windowsHide: true });
const U = await new Promise((ok, no) => { sv.stdout.on('data', (c) => { const m = /XUONG (\S+)/.exec(c); if (m) ok(m[1]); }); setTimeout(() => no(new Error('ứng dụng không mở được')), 15000); });
const ed = spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', ['--headless=new', '--inprivate', '--no-first-run', '--disable-sync', '--remote-debugging-port=0', `--user-data-dir=${path.join(nhap, 'edge')}`, '--window-size=1360,960', 'about:blank'], { stdio: 'ignore' });
try {
  const MA = async () => /name="ma" content="(\w+)"/.exec(await (await fetch(U)).text())[1], ma = await MA();
  const goi = async (d, t = {}, post, body, dau = { 'x-xuong': ma }) => { const r = await fetch(`${U}api/${d}?${new URLSearchParams(t)}`, { method: post ? 'POST' : 'GET', body, headers: post ? dau : {} }), j = await r.json().catch(() => ({})); return { ma: r.status, j, loi: j?.loi }; };
  let t; for (let i = 0; i < 80 && !t; i++) { await nghi(300); try { const c = fs.readFileSync(path.join(nhap, 'edge/DevToolsActivePort'), 'utf8').split('\n')[0]; t = (await (await fetch(`http://127.0.0.1:${c}/json`)).json()).find((x) => x.type === 'page'); } catch { /* chờ */ } }
  const w = new WebSocket(t.webSocketDebuggerUrl); await new Promise((ok) => { w.onopen = ok; }); let stt = 0; const cho = {}, loi = [];
  w.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id) { cho[m.id]?.(m.result ?? m); delete cho[m.id]; } else if (m.method === 'Runtime.exceptionThrown') loi.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text); else if (m.method === 'Runtime.consoleAPICalled' && m.params.type === 'error') loi.push(m.params.args.map((a) => a.value ?? a.description).join(' ')); };
  const cdp = (method, params = {}) => new Promise((ok) => { cho[++stt] = ok; w.send(JSON.stringify({ id: stt, method, params })); });
  const js = async (x) => { const q = await cdp('Runtime.evaluate', { expression: x, returnByValue: true, awaitPromise: true, userGesture: true }); if (q.exceptionDetails) throw new Error(`${x.slice(0, 80)}: ${q.exceptionDetails.exception?.description}`); return q.result.value; };
  const chuRac = [], chup = async (f) => { const c = await js("/\\[object|undefined|null|NaN/.exec(document.body.innerText)?.[0]"); if (c) chuRac.push(`${f}: ${c}`); const q = await cdp('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(path.join(nhap, f + '.png'), Buffer.from(q.data, 'base64')); };
  const doi = async (x, s = 20) => { for (let i = 0; i < s * 5; i++) { if (await js(x)) return true; await nghi(200); } return false; };
  const nut = (chu, trong = 'main') => js(`(()=>{const b=[...document.querySelectorAll('${trong} button')].find(b=>b.offsetParent&&b.textContent.trim()===${JSON.stringify(chu)}&&!b.disabled);b?.click();return !!b})()`);
  const doiNut = async (chu, trong, s = 20) => { for (let i = 0; i < s * 5; i++) { if (await nut(chu, trong)) return true; await nghi(200); } return false; };
  const mo = (p) => js(`document.querySelector('[data-tab=${p}]').click()`), go = (s) => js(`(()=>{const o=document.querySelector('#hop input');o.value='${s}';o.oninput()})()`);
  for (const m of ['Runtime.enable', 'Page.enable', 'DOM.enable']) await cdp(m); await cdp('Emulation.setDeviceMetricsOverride', { width: 1360, height: 960, deviceScaleFactor: 1, mobile: false }); await cdp('Page.navigate', { url: U });
  // bấm sang phần khác ngay lúc trang còn đang nạp: phải ở yên phần vừa bấm. Giữ câu trả lời của /api/doi lại một giây cho chắc là còn đang nạp.
  ghi('danh sách bản ghi tên EDT-OS ngay lần mở đầu', await doi("typeof tab!=='undefined'&&kho.length===2") && await doi("/EDT-OS/.test(document.getElementById('aochon').textContent)&&!/crosspoint/i.test(document.body.textContent)", 5));
  await cdp('Page.addScriptToEvaluateOnNewDocument', { source: "{const f=window.fetch;let mot=true;window.fetch=async(...a)=>{if(mot&&String(a[0]).startsWith('/api/doi')){mot=false;await new Promise(r=>setTimeout(r,1200))}return f(...a)}}" }); await cdp('Page.navigate', { url: 'about:blank' }); await cdp('Page.navigate', { url: U });
  await doi("typeof tab!=='undefined'&&kho.length===2"); await js("document.querySelector('[data-tab=nap]').click()"); await nghi(2200); ghi('bấm sang phần khác lúc đang nạp thì ở yên đó', await js("tab==='nap'"));
  const the = (ten) => `[...document.querySelectorAll('.thefw')].find(e=>e.querySelector('.chufw').textContent.includes(${JSON.stringify(ten)}))`, nutThe = (ten, chu) => js(`(()=>{const b=[...(${the(ten)}?.querySelectorAll('button')??[])].find(b=>b.textContent.trim()===${JSON.stringify(chu)}&&!b.disabled);b?.click();return !!b})()`);
  const co = (d, r = '') => fs.readdirSync(d, { withFileTypes: true }).flatMap((e) => e.isDirectory() ? co(path.join(d, e.name), r + e.name + '/') : [r + e.name + ':' + bam(path.join(d, e.name))]).sort().join('|'), moiTen = `Bản tốt ${MOI}`, cuTen = `Bản tốt ${CU}`, dCu = path.join(T, `3_output/ban_tot/${CU}`), ngoai = path.join(T, '1_input/firmware_ngoai');
  ghi('trang sẵn sàng', await doi("typeof tab!=='undefined'&&kho.length===2")); await mo('fw');
  ghi('mỗi bản một thẻ', await doi("document.querySelectorAll('.thefw').length===2"));

  // ---- trong máy có gì
  ghi('chưa đọc thì mời đọc máy', await doiNut('Đọc máy', '#khomay')); ghi('hiện hai ngăn của máy', await doi("document.querySelectorAll('.onganmay').length===2&&!document.querySelector('.onganmay button').disabled", 30));
  const p = async (n) => (await goi('thu-vien')).j.find((x) => x.ten === n); const pMoi = (await p(moiTen)).phienBan, pCu = (await p(cuTen)).phienBan, ongan = await js("[...document.querySelectorAll('.onganmay')].map(e=>e.innerText.replace(/\\s+/g,' ')).join(' | ')");
  ghi('đúng bản đang chạy và bản để quay về', ongan.startsWith(`Đang chạy EDT-OS ${pCu}`) && ongan.includes(`Để quay về EDT-OS ${pMoi}`), ongan);
  ghi('thẻ ghi rõ bản nào có trong máy', await js(`${the(cuTen)}.textContent.includes('Đang chạy trong máy')&&${the(moiTen)}.textContent.includes('Có trong máy')`)); await chup('1_kho');

  // ---- thêm nhiều tệp một lúc
  const A = path.join(nhap, 'Thu ngoai.bin'), B = path.join(nhap, 'rac.bin'); if (KHAC) fs.copyFileSync(path.join(BT, `${KHAC}/firmware/firmware.bin`), A); else { const g = fs.readdirSync(path.join(GOC, '3_output')).find((f) => /^EDT-OS-.*-firmware\.zip$/.test(f)); if (!g) throw new Error('Cần một bản tốt thứ ba hoặc gói EDT-OS-*-firmware.zip trong 3_output'); const d = path.join(nhap, 'goi'); fs.mkdirSync(d); execFileSync('C:/Windows/System32/tar.exe', ['-xf', path.join(GOC, '3_output', g), '-C', d]); const f = fs.readdirSync(d, { recursive: true }).find((x) => path.basename(x) === 'firmware.bin'); fs.copyFileSync(path.join(d, f), A); } fs.writeFileSync(B, Buffer.alloc(3000, 7));
  const { root } = await cdp('DOM.getDocument'), { nodeId } = await cdp('DOM.querySelector', { nodeId: root.nodeId, selector: '#tep' }); await cdp('DOM.setFileInputFiles', { nodeId, files: [A, B] });
  ghi('thêm hai tệp một lúc', await doi("document.querySelectorAll('.thefw').length===4")); await nghi(400); ghi('tệp không dùng được thì chỉ có nút Xoá', await js(`[...${the('rac.bin')}.querySelectorAll('.hang button')].map(b=>b.textContent.trim()).join()==='Xoá'`)); await chup('2_them');

  // ---- xoá rồi lấy lại ngay
  const idA = await js(`${the('Thu ngoai.bin')}.dataset.fw`), tepA = fs.readdirSync(ngoai).find((f) => f.endsWith('Thu ngoai.bin')); ghi('xoá ngay trên thẻ', await nutThe('Thu ngoai.bin', 'Xoá') && await doi("document.querySelectorAll('.thefw').length===3") && !fs.existsSync(path.join(ngoai, tepA)));
  await chup('3_da_xoa'); ghi('lấy lại từ dòng báo', await doiNut('Lấy lại', '#bao') && await doi(`document.querySelectorAll('.thefw').length===4&&!!document.querySelector('[data-fw="${idA}"]')`) && bam(path.join(ngoai, tepA)) === bam(A));

  // ---- xoá bản đang nằm trong máy: phải hỏi; bản mới nhất thì không xoá được
  ghi('bản mới nhất không xoá được', !(await nutThe(moiTen, 'Xoá'))); const dau = co(dCu); await nutThe(cuTen, 'Xoá'); await nghi(200); ghi('bản đang ở trong máy thì hỏi trước', await js("document.getElementById('hop').open") && fs.existsSync(dCu)); await chup('4_hoi_xoa');
  await nut('Xoá', '#hop'); ghi('xoá bản cũ', await doi("document.querySelectorAll('.thefw').length===3") && !fs.existsSync(dCu) && bam(may) === bamDau); ghi('xoá rồi, ngăn trong máy vẫn gọi đúng tên', await js("document.querySelector('.onganmay.chay').textContent").then((t) => t.includes(`EDT-OS ${pCu}`))); await nutThe('rac.bin', 'Xoá'); await doi("thungBo.muc===2");
  await js("[...document.querySelectorAll('.phukho summary')].find(e=>e.textContent.startsWith('Đã xoá')).click()"); await nghi(300); await chup('5_muc_da_xoa');
  ghi('lấy lại từ mục Đã xoá', await js(`(()=>{const b=[...document.querySelectorAll('.phukho .tepthu')].find(e=>e.textContent.includes(${JSON.stringify(cuTen)}))?.querySelector('button');b?.click();return !!b})()`) && await doi(`!!${the(cuTen)}`) && co(dCu) === dau);
  ghi('chỉ lấy lại được thứ có trong danh sách', (await goi('thung/tra', { muc: '../3_output/ban_tot/' + MOI }, true)).ma === 404 && (await goi('thung/tra', { muc: '' }, true)).ma === 404);
  fs.writeFileSync(path.join(ngoai, 'rac_moi.bin'), 'x'); { const m = (await goi('thung')).j.ds[0], g = path.join(T, '_Delete', path.dirname(m.muc), '_nguon.txt'); const cho = /<- (.*)$/m.exec(fs.readFileSync(g, 'utf8'))[1].trim(); fs.writeFileSync(cho, 'khác'); const r = await goi('thung/tra', { muc: m.muc }, true); ghi('chỗ cũ có tệp khác thì không ghi đè', r.ma === 409 && fs.readFileSync(cho, 'utf8') === 'khác', r.loi); }

  // ---- cài vào máy: giả kết quả đã kiểm thử để khỏi chờ, phần nạp thật do thu_ung_dung.mjs thử
  await js(`(()=>{const x=kho.find(x=>x.ten===${JSON.stringify(cuTen)});x.ket='dat';veKho()})()`); ghi('đã đạt thì có nút cài, bấm là sang Nạp với đúng bản', await js(`(()=>{const e=${the(cuTen)},b=[...e.querySelectorAll('.hang button')][0],ok=/^Cài/.test(b.textContent);b.click();return ok&&tab==='nap'&&dangChon().ten===${JSON.stringify(cuTen)}})()`));
  await mo('fw'); await nghi(600); ghi('bản chưa kiểm thì không có nút cài', await js(`![...${the(moiTen)}.querySelectorAll('button')].some(b=>/^Cài/.test(b.textContent))`));
  await cdp('Emulation.setDeviceMetricsOverride', { width: 560, height: 860, deviceScaleFactor: 1, mobile: false }); await nghi(500); await chup('6_hep'); ghi('cửa sổ hẹp không tràn ngang', await js("(()=>{const s=document.getElementById('fw');return s.scrollWidth<=s.clientWidth+1})()"));
  ghi('trang không có lỗi chạy', !loi.length, loi.slice(0, 3).join(' | ')); ghi('không có chữ rác trên màn', !chuRac.length, chuRac.join(' | ')); w.close();
} catch (e) { ghi('chạy hết kịch bản', false, String(e).slice(0, 300)); } finally { ed.kill(); sv.kill(); }
console.log(hong ? `CÓ ${hong} MỤC HỎNG` : 'TẤT CẢ ĐẠT'); process.exit(hong ? 1 : 0);
