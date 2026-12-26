// Thử trọn Xưởng firmware (bản .exe) trong một dự án giả, với một chiếc máy giả là tệp flash. Không đụng máy thật.
//   node thu_ung_dung.mjs <xuong-firmware.exe> <thư mục nháp>
// Trình duyệt chạy ẩn nên không chiếm chuột hay cửa sổ của người dùng. Ảnh chụp nằm trong thư mục nháp.
import fs from 'fs';
import path from 'path';
import { createHash } from 'crypto';
import { spawn } from 'child_process';
import { fileURLToPath } from 'url';

const DAY = path.dirname(fileURLToPath(import.meta.url)), GOC = path.resolve(DAY, '../../..'), [exe, nhap] = process.argv.slice(2);
const T = path.join(nhap, 'du_an'), nghi = (ms) => new Promise((r) => setTimeout(r, ms)), bam = (f) => createHash('sha256').update(fs.readFileSync(f)).digest('hex');
let hong = 0; const ghi = (ten, dat, them = '') => { hong += !dat; console.log(`${dat ? 'ĐẠT ' : 'HỎNG'} ${ten}${them ? `  [${them}]` : ''}`); };

// ---- dự án giả: chỉ có hai bản firmware tốt gần nhất, một bản cố tình làm hỏng, và thẻ mẫu
fs.rmSync(nhap, { recursive: true, force: true }); fs.mkdirSync(T, { recursive: true });
const BT = path.join(GOC, '3_output/ban_tot'), so = fs.readdirSync(BT).map(Number).filter(Boolean).sort((a, b) => b - a), [MOI, CU] = so, HONG = 99;
for (const n of [MOI, CU]) fs.cpSync(path.join(BT, `${n}`), path.join(T, '3_output/ban_tot', `${n}`), { recursive: true });
fs.cpSync(path.join(GOC, '2_process/kg_the'), path.join(T, '2_process/kg_the'), { recursive: true });
/** Phá firmware kiểu lập trình viên hay gây ra: mã máy sai nhưng tệp vẫn hợp lệ (tổng kiểm và SHA đều đúng). */
{
  const b = fs.readFileSync(path.join(BT, `${CU}/firmware/firmware.bin`)); let o = 24, x = 0xef; const doan = [];
  for (let i = 0; i < b[1]; i++) { const dc = b.readUInt32LE(o), n = b.readUInt32LE(o + 4); doan.push([dc, o + 8, n]); o += 8 + n; }
  const ma = doan.filter((d) => d[0] >= 0x40000000 && d[0] < 0x4f000000).sort((p, q) => q[2] - p[2])[0]; b.fill(0, ma[1] + (ma[2] >> 2), ma[1] + (ma[2] >> 1));
  for (const [, tu, n] of doan) for (let i = tu; i < tu + n; i++) x ^= b[i];
  o = (o + 16) & ~15; b[o - 1] = x; createHash('sha256').update(b.subarray(0, o)).digest().copy(b, o);
  const d = path.join(T, `3_output/ban_tot/${HONG}/firmware`); fs.cpSync(path.join(BT, `${CU}/firmware`), d, { recursive: true }); fs.writeFileSync(path.join(d, 'firmware.bin'), b);
}
// Máy giả đang chạy bản cũ ở ngăn đầu, ngăn kia trống.
const may = path.join(nhap, 'may_gia.bin'), flash = Buffer.alloc(16 << 20, 255);
for (const [f, dc] of [['bootloader', 0x2000], ['partitions', 0x8000], ['boot_app0', 0xe000], ['firmware', 0x10000]]) { const t = [path.join(BT, `${CU}/firmware/${f}.bin`)].find(fs.existsSync); if (t) fs.readFileSync(t).copy(flash, dc); else console.log(`     (thiếu ${f}.bin)`); }
fs.writeFileSync(may, flash); const bamDau = bam(may);

const theThat = path.join(nhap, 'the_that'); fs.mkdirSync(path.join(theThat, 'Truyen'), { recursive: true });
const sv = spawn(exe, ['--khong-cua-so', '--goc', T], { env: { ...process.env, XUONG_MAY_GIA: may, XUONG_O_THE: theThat }, stdio: ['ignore', 'pipe', 'inherit'], windowsHide: true });
const U = await new Promise((ok, no) => { sv.stdout.on('data', (c) => { const m = /XUONG (\S+)/.exec(c); if (m) ok(m[1]); }); setTimeout(() => no(new Error('ứng dụng không mở được')), 15000); });
const ed = spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', ['--headless=new', '--inprivate', '--no-first-run', '--disable-sync', '--remote-debugging-port=0', `--user-data-dir=${path.join(nhap, 'edge')}`, '--window-size=1360,960', 'about:blank'], { stdio: 'ignore' });
try {
  const MA = async () => /name="ma" content="(\w+)"/.exec(await (await fetch(U)).text())[1], ma = await MA();
  const goi = async (d, t = {}, post, body, dau = { 'x-xuong': ma }) => { const r = await fetch(`${U}api/${d}?${new URLSearchParams(t)}`, { method: post ? 'POST' : 'GET', body, headers: post ? dau : {} }), j = await r.json().catch(() => ({})); return { ma: r.status, j, loi: j?.loi }; };
  const id = async (ten) => (await goi('thu-vien')).j.find((x) => x.ten === ten)?.id;

  // ---- chốt chặn của máy chủ nội bộ
  ghi('lệnh không kèm mã phiên bị từ chối', (await goi('may', { lenh: 'do' }, true, undefined, {})).ma === 403);
  ghi('chỉ nhận .bin và .zip', (await goi('them', { ten: 'a.exe' }, true, 'x')).ma === 400);
  const rac = await goi('them', { ten: '../../rac.bin' }, true, Buffer.alloc(3000, 7)), racCt = await goi('fw', { id: rac.j.id });
  ghi('tệp không phải firmware bị chặn, không ghi ra ngoài thư mục', racCt.j.nhan.loi.length > 0 && !fs.existsSync(path.join(T, 'rac.bin')), racCt.j.nhan.loi[0]);
  ghi('không cho kiểm thử tệp hỏng', (await goi('kiem', { id: rac.j.id }, true)).ma === 409);
  const cam = await Promise.all(['main.rs', 'chip/.source/pack/may.py', 'chip/../README.md', 'chip/1_input/sao_luu_may/x'].map(async (d) => (await fetch(U + d)).status)); ghi('tệp ngoài danh sách không được phục vụ', cam.every((x) => x === 404), cam.join(' '));
  const moi = await id(`Bản tốt ${MOI}`), cu = await id(`Bản tốt ${CU}`), hu = await id(`Bản tốt ${HONG}`);
  for (const l of ['nap-ngan', 'nap-anh']) { const r = await goi('may', { lenh: l, id: moi }, true); ghi(`chưa kiểm thử thì không nạp (${l})`, r.ma === 409, r.loi); }

  // ---- trình duyệt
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
  const xongViec = async (lenh) => { for (let i = 0; i < 400; i++) { const v = (await goi('may')).j.viec; if (v?.xong && (!lenh || v.lenh === lenh)) return (await goi('may')).j; await nghi(150); } throw new Error(`việc ${lenh} không xong`); };
  const hop = (q) => js(`(()=>{const r=document.querySelector('${q}').getBoundingClientRect();return [r.x,r.y,r.width,r.height]})()`), chuot = (type, x, y) => cdp('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: 1 });
  const cham = async (X, Y) => { const h = await hop('#c'), x = h[0] + X / 684 * h[2], y = h[1] + Y / 1216 * h[3]; await chuot('mousePressed', x, y); await nghi(90); await chuot('mouseReleased', x, y); };
  for (const m of ['Runtime.enable', 'Page.enable', 'DOM.enable']) await cdp(m); await cdp('Emulation.setDeviceMetricsOverride', { width: 1360, height: 960, deviceScaleFactor: 1, mobile: false }); await cdp('Page.navigate', { url: U });
  ghi('mở ra là phần Giả lập', await doi("typeof tab!=='undefined'&&tab==='ao'&&kho.length===4&&document.querySelectorAll('nav [data-tab]').length===7"));

  // ---- giả lập, cả hai kiểu chạy
  await js(`document.getElementById('aochon').value='${moi}'`); await nut('Bật'); ghi('chạy nhanh: lên hình', await doi("!!anh&&document.getElementById('tb').textContent==='Đang chạy'", 30));
  const doiHinh = async (viec, s = 12) => { const v0 = await js('String(v)'); await viec(); return doi(`String(v)!=='${v0}'`, s); };
  await nghi(2500); ghi('chạy nhanh: chạm là màn đổi', await doiHinh(() => cham(540, 1080))); await chup('1_nhanh');
  { const h = await hop('.home'); ghi('chạy nhanh: phím Home trên vỏ máy', await doiHinh(async () => { await chuot('mousePressed', h[0] + h[2] / 2, h[1] + h[3] / 2); await nghi(90); await chuot('mouseReleased', h[0] + h[2] / 2, h[1] + h[3] / 2); })); }
  await nut('Công cụ'); await nut('Đúng chip', '#congcu'); ghi('đúng chip: lên hình', await doi("!!tho&&document.getElementById('tb').textContent==='Đang chạy'", 40)); await js('dongNgan()');
  const giay = async () => js("hoiAo('/trang-thai').then(r=>JSON.parse(chuCua(r.b)).giay)"), den = async (g) => { for (let i = 0; i < 400 && await giay() < g; i++) await nghi(200); };
  await den(4); ghi('đúng chip: chạm là màn đổi', await doiHinh(() => cham(540, 1080), 40)); await nghi(2500); await chup('2_chip');
  ghi('ảnh thẻ tự tạo có mục phân vùng cho firmware gắn', (() => { const b = fs.readFileSync(path.join(T, '2_process/xuong/the_may_ao.img')).subarray(446, 462); return b[0] === 0x80 && b[4] === 0x0c && b.readUInt32LE(12) === 147456; })());
  const the = path.join(T, '2_process/xuong/the_may_ao.img'), the0 = fs.statSync(the).mtimeMs; await nut('Tắt'); ghi('đúng chip: tắt thì cất lại ảnh thẻ', await doi("document.getElementById('tb').textContent==='Đã tắt'") && fs.statSync(the).mtimeMs > the0 && fs.statSync(the).size > 60e6);

  // ---- tệp thử: thả firmware, thả công cụ .lua, sửa tệp thì tự nạp lại, đổi nơi cất, thử lỗi tự động
  const tha = async (...f) => { const { root } = await cdp('DOM.getDocument'), { nodeId } = await cdp('DOM.querySelector', { nodeId: root.nodeId, selector: '#tepthuo' }); await cdp('DOM.setFileInputFiles', { nodeId, files: f }); };
  const L = path.join(nhap, 'lua'), ngoai = path.join(T, '1_input/firmware_ngoai'), log = () => js("hoiAo('/trang-thai').then(r=>JSON.parse(chuCua(r.b)).log)"); fs.mkdirSync(L);
  const lua = (t, than) => { const f = path.join(L, t + '.lua'); fs.writeFileSync(f, `-- ten: ${t}\n-- phu: để thử\n${than}\n`); return f; };
  const tot = lua('Đếm bước', 'local n = 0\nfunction ve() may.chu(40, 300, "Đếm " .. n); may.nut(40, 400, 604, 700, function() n = n + 1; may.velai() end, {chu = "Bấm"}) end'), loiBam = lua('Lỗi khi bấm', 'function ve() may.nut(40, 200, 604, 900, function() local x; x.y = 1 end, {chu = "Bấm"}) end'), chop = lua('Tự chớp', 'local n = 0\nlocal function nhip() n = n + 1; may.velai(); may.hen(400, nhip) end\nfunction ve() may.chu(40, 300, n); if n == 0 then n = 1; may.hen(400, nhip) end end');
  await js("kieuAo='nhanh'"); await js(`document.getElementById('aochon').value='${moi}'`); await nut('Tệp thử'); await tha(loiBam, chop, tot); ghi('thả .lua: tự bật máy ảo và mở công cụ', await doi("bat&&luaDang?.tep==='Đếm bước.lua'", 20) && await (async () => { for (let i = 0; i < 40; i++) { if (/mo cong cu \/CaiThem\/CongCu\/Đếm bước\.lua[\s\S]*man lua/.test(await log())) return true; await nghi(250); } return false; })());
  ghi('công cụ được cất vào nơi thử và thẻ của máy ảo', ['Đếm bước', 'Lỗi khi bấm', 'Tự chớp'].every((t) => fs.existsSync(path.join(ngoai, t + '.lua'))) && fs.existsSync(path.join(T, '2_process/the_kg/CaiThem/CongCu/Đếm bước.lua')) && !fs.existsSync(path.join(T, '2_process/the_kg/CongCu'))); await nghi(900); await chup('2b_lua');
  { const dem = async () => ((await log()).match(/mo cong cu/g) ?? []).length, n0 = await dem(); fs.appendFileSync(path.join(ngoai, 'Đếm bước.lua'), '-- sửa\n'); let n = n0; for (let i = 0; i < 30 && n === n0; i++) { await nghi(300); n = await dem(); } ghi('sửa tệp thì máy ảo tự nạp lại', n === n0 + 1 && fs.readFileSync(path.join(T, '2_process/the_kg/CaiThem/CongCu/Đếm bước.lua'), 'utf8').endsWith('-- sửa\n')); }
  const thuLua = async (t) => (await goi('thu/kiem', { ten: t + '.lua' }, true)).j; let q1 = await thuLua('Đếm bước'); ghi('thử lỗi: công cụ tốt thì đạt', q1.ket === 'dat', JSON.stringify(q1.y)); q1 = await thuLua('Lỗi khi bấm'); ghi('thử lỗi: bắt được lỗi khi bấm, có số dòng', q1.ket === 'hong' && /Dòng 3/.test(q1.y[0][1]), q1.y[0]?.[1]); q1 = await thuLua('Tự chớp'); ghi('thử lỗi: báo công cụ tự vẽ lại hoài', q1.ket === 'luu_y', q1.y.at(-1)?.[1]);
  ghi('tên tệp .lua lạ bị từ chối', (await goi('thu/kiem', { ten: '../../x.lua' }, true)).ma === 400 && (await goi('thu/chay', { ten: 'khong_co.lua' }, true)).ma === 404);
  const noi2 = path.join(nhap, 'Nơi thử của tôi'); fs.mkdirSync(noi2); await goi('thu/noi', { noi: noi2 }, true); const day = path.join(nhap, 'ban_day_du.bin'); fs.writeFileSync(day, Buffer.concat([flash.subarray(0, 0x7c0000), Buffer.alloc((16 << 20) - 0x7c0000, 255)])); await tha(day); ghi('đổi nơi cất rồi thả firmware: cất đúng chỗ mới và chạy luôn', await doi("bat&&kho.find(x=>x.id===may.ao?.id)?.ten==='ban_day_du.bin'&&!!tho", 40) && fs.readdirSync(noi2).length === 1);
  fs.copyFileSync(tot, path.join(noi2, 'Chép thẳng.lua')); ghi('chép thẳng tệp vào thư mục thì hiện trong danh sách, tệp ở chỗ cũ vẫn còn', await doi("khoThu.lua.length===4&&khoThu.lua.some(x=>x.tep==='Chép thẳng.lua')&&document.querySelectorAll('#luads .tepthu').length===4", 10)); await nghi(500); await chup('2c_tep_thu');
  await js("chayLua('Chép thẳng.lua')"); ghi('đúng chip: công cụ được ghi vào ảnh thẻ rồi bật lại', await js("bat&&!!tho") && (() => { const b = fs.readFileSync(the); return b.includes(Buffer.from('Đếm bước\n-- phu: để thử')); })()); await nut('Tắt'); await doi("document.getElementById('tb').textContent==='Đã tắt'"); await js('dongNgan()'); await js("goi('/api/thu')");
  { const b = (await goi('thu-vien')).j.find((x) => x.ten === 'ban_day_du.bin'); await goi('bo', { id: b.id }, true); await goi('thu/bo', { ten: 'Chép thẳng.lua' }, true); const d = fs.readdirSync(path.join(T, '_Delete'))[0]; ghi('bỏ tệp thử là dời vào _Delete, không xoá hẳn', !fs.readdirSync(noi2).length && fs.readdirSync(path.join(T, '_Delete', d)).length === 3); }

  // ---- đưa công cụ vào thẻ của máy thật (dùng thư mục thay thẻ)
  { const r = await goi('thu/vao-may', { ten: 'Đếm bước.lua' }, true); ghi('chép công cụ vào thẻ, đúng từng byte', r.ma === 200 && fs.readFileSync(path.join(theThat, 'CongCu/Đếm bước.lua')).equals(fs.readFileSync(path.join(ngoai, 'Đếm bước.lua')))); }

  // ---- kiểm thử
  await mo('fw'); await nghi(500); await js(`kiemDinh('${cu}')`); await js(`kiemDinh('${hu}')`); await js(`kiemRoiXem('${moi}')`); const t0 = Date.now();
  const kiem = async (i) => (await goi('fw', { id: i })).j.kiem; for (let i = 0; i < 1800; i++) { const q = await Promise.all([moi, cu, hu].map(kiem)); if (q.every((x) => x?.xong)) break; await nghi(500); }
  const [k1, k2, k3] = await Promise.all([moi, cu, hu].map(kiem)), vuong = (q) => Object.values(q.muc).filter((m) => m.ket !== 'dat').map((m) => `${m.ma}:${m.ket}`).join(' '); console.log(`     ba bản, ${Object.keys(k1.muc).length} phép mỗi bản, ${Math.round((Date.now() - t0) / 1000)} giây`);
  ghi(`bản ${MOI} và ${CU} qua kiểm thử`, [k1, k2].every((k) => ['dat', 'luu_y'].includes(k.ket)), `${k1.ket} ${vuong(k1)} | ${k2.ket} ${vuong(k2)}`); ghi('firmware cố tình làm sập bị bắt', k3.ket === 'hong', vuong(k3)); await nghi(1800); await chup('3_kiem');
  for (const l of ['nap-ngan', 'nap-anh']) ghi(`gọi thẳng cũng không nạp được bản hỏng (${l})`, (await goi('may', { lenh: l, id: hu }, true)).ma === 409);

  // ---- nạp, bấm trên giao diện; nút chính dẫn từng bước
  await goi('may', { lenh: 'nap-anh', id: moi }, true); let r = await xongViec('nap-anh'); ghi('ghi trọn máy khi chưa sao lưu thì bị từ chối, máy nguyên vẹn', r.viec.ma !== 0 && bam(may) === bamDau, r.viec.dong.at(-1));
  await mo('nap'); await nghi(1700); await nut('Đổi bản'); await nghi(250); ghi('chỉ liệt kê bản nạp được', await js("[...document.querySelectorAll('#hop .muc b')].map(e=>e.textContent).join()") === `Bản tốt ${MOI},Bản tốt ${CU}`); await js(`[...document.querySelectorAll('#hop .muc')][0].click()`);
  ghi('nút chính: đọc máy', await doiNut('Đọc máy')); r = await xongViec('do'); ghi('đọc đúng firmware trong máy', r.may.hai_ngan && r.may.ngan.find((n) => n.dang_chon)?.phien_ban === (await goi('fw', { id: cu })).j.nhan.ung.phienBan && !r.may.sao_luu);
  await nghi(1800); await chup('4_can_sao_luu'); ghi('nút chính đổi thành sao lưu', await doiNut('Sao lưu trước')); await nghi(200); ghi('hỏi trước khi sao lưu', await nut('Sao lưu', '#hop')); await xongViec('sao-luu');
  const saoO = path.join(T, '1_input/sao_luu_may'), sao = fs.readdirSync(saoO).filter((x) => !x.startsWith('.')); ghi('bản sao lưu đúng từng byte', sao.length === 1 && bam(path.join(saoO, sao[0], 'flash_16MB.bin')) === bamDau);
  ghi('sao lưu xong thì hỏi nạp luôn', await doi("document.getElementById('hop').open&&/giữ nguyên để quay về/.test(document.getElementById('hop').textContent)", 30)); await chup('5_hoi_nap'); await nut('Nạp vào máy', '#hop'); r = await xongViec('nap-ngan');
  const sau = fs.readFileSync(may), giong = (a, b, tu, den2) => a.subarray(tu, den2).equals(b.subarray(tu, den2)), anhMoi = fs.readFileSync(path.join(T, '2_process/xuong', moi, 'flash.bin')), fwMoi = fs.statSync(path.join(BT, `${MOI}/firmware/firmware.bin`)).size;
  ghi('nạp theo ngăn: bản cũ, phần khởi động, cài đặt không đổi một byte', r.viec.ma === 0 && giong(sau, flash, 0, 0xe000) && giong(sau, flash, 0x10000, 0x7c0000)); ghi('nạp theo ngăn: ngăn kia đúng bản mới', sau.subarray(0x7c0000, 0x7c0000 + fwMoi).equals(anhMoi.subarray(0x10000, 0x10000 + fwMoi)));
  await nghi(1800); await chup('6_da_nap');

  // ---- cứu máy
  await mo('cuu'); await nghi(1800); await chup('7_cuu'); ghi('về bản trước', await nut('Về bản trước') && (await nghi(200), await nut('Về bản trước', '#hop'))); r = await xongViec('ve-truoc'); await nghi(1700); await goi('may', { lenh: 'do' }, true); r = await xongViec('do'); ghi('máy chạy lại bản cũ, bản mới vẫn còn', r.may.ngan.find((n) => n.dang_chon)?.dc === 0x10000 && r.may.ngan.every((n) => n.phien_ban));
  await nghi(1700); ghi('khởi động lại', await nut('Khởi động lại')); r = await xongViec('chay-lai'); ghi('khởi động lại không báo lỗi', r.viec.ma === 0);
  { const x = Buffer.from(fs.readFileSync(may)); x.fill(0, 0x2000, 0x40000); fs.writeFileSync(may, x); } await nghi(1700); await nut('Khôi phục'); await nghi(200); ghi('khôi phục phải gõ chữ', !(await nut('Khôi phục', '#hop'))); await go('khoi phuc'); await nut('Khôi phục', '#hop'); r = await xongViec('khoi-phuc'); ghi('máy hỏng nặng khôi phục đúng từng byte', r.viec.ma === 0 && bam(may) === bamDau, r.viec.dong.at(-1));
  await mo('sao'); await nghi(1800); await chup('8_sao'); ghi('phần sao lưu liệt kê bản vừa có', await js("document.querySelectorAll('#saoct .viec h3').length") === 1);
  { const f = path.join(saoO, sao[0], 'flash_16MB.bin'), x = fs.readFileSync(f); x[5000] ^= 1; fs.writeFileSync(f, x); const i = (await goi('thu-vien')).j.find((y) => y.loai === 'sao_luu').id; await goi('may', { lenh: 'khoi-phuc', sao: i }, true); r = await xongViec('khoi-phuc'); ghi('bản sao lưu bị hỏng thì không ghi vào máy', r.viec.ma !== 0 && bam(may) === bamDau, r.viec.dong.at(-1)); }
  fs.appendFileSync(path.join(T, '2_process/xuong', cu, 'flash.bin'), 'x'); const bt = await goi('may', { lenh: 'nap-ngan', id: cu }, true); ghi('tệp bị đổi sau khi kiểm thử thì không nạp', bt.ma === 409 && bam(may) === bamDau, bt.loi);

  // ---- cỡ cửa sổ, tay trái, các mục phụ
  await mo('doi'); await nghi(500); await chup('9_doi'); await mo('chuan'); ghi('chuẩn thiết kế', await doi("document.querySelectorAll('#chuanct .muc').length>=8")); await js("document.getElementById('tay').click()"); await mo('cuu');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 560, height: 760, deviceScaleFactor: 1, mobile: false }); await nghi(400); await chup('10_hep_tay_trai'); const tran = []; for (const p of ['ao', 'fw', 'nap', 'sao', 'cuu', 'doi', 'chuan']) { await mo(p); await nghi(350); if (await js(`(()=>{const s=document.getElementById('${p}');return s.scrollWidth>s.clientWidth+1})()`)) tran.push(p); } ghi('cửa sổ hẹp nhất không phần nào tràn ngang', !tran.length, tran.join(' '));
  // ---- dọn bản cũ
  await cdp('Emulation.setDeviceMetricsOverride', { width: 1360, height: 960, deviceScaleFactor: 1, mobile: false }); await js('dongNgan()'); await mo('fw'); await js('taiKho()'); await nut('Dọn bản cũ'); await nghi(700); await chup('11_don');
  ghi('danh sách dọn không có bản mới nhất', !(await js("[...document.querySelectorAll('.dsbo b')].map(b=>b.textContent).join()")).includes('Bản tốt 99'));
  await js("document.querySelectorAll('.dsbo input').forEach(o=>{if(!o.checked)o.click()})"); await nghi(200); await js("[...document.querySelectorAll('#hop button')].find(b=>/^Xoá \\d+ bản$/.test(b.textContent)).click()");
  ghi('bỏ bản cũ: chỉ còn bản mới nhất, bản bỏ nằm trong _Delete', await doi("kho.filter(x=>x.loai==='cua_toi').length===1", 15) && fs.readdirSync(path.join(T, '3_output/ban_tot')).join() === '99' && fs.readdirSync(path.join(T, '_Delete')).some((d) => d.endsWith('_ban_tot_cu')));
  { const b99 = (await goi('thu-vien')).j.find((x) => x.ten === 'Bản tốt 99'), sao = (await goi('thu-vien')).j.find((x) => x.loai === 'sao_luu'); ghi('bản mới nhất và bản sao lưu không xoá được', (await goi('bo', { id: b99.id }, true)).ma === 409 && (await goi('bo', { id: sao.id }, true)).ma === 409); }
  fs.mkdirSync(path.join(T, '_Delete/viec_khac')); fs.writeFileSync(path.join(T, '_Delete/viec_khac/giu.txt'), 'x'); await goi('thung/xoa', {}, true); ghi('xoá hẳn chỉ đụng thứ ứng dụng đã bỏ', fs.readdirSync(path.join(T, '_Delete')).join() === 'viec_khac');
  await js("document.getElementById('gioithieu').click()"); await nghi(300); ghi('giới thiệu có tác giả', (await js("document.getElementById('hop').textContent")).includes('Nguyễn Duy Tùng')); await chup('12_gioi_thieu');
  // ---- kiểm tra cập nhật: thay câu trả lời của GitHub ngay trong trang, không gọi ra mạng
  const hopChu = () => js("document.getElementById('capnhat').textContent"), hoi = async (x) => { await js(`window.goc_fetch??=window.fetch;window.soHoi=0;window.fetch=(u,o)=>String(u).startsWith('https://')?(window.soHoi++,${x}):window.goc_fetch(u,o)`); await js("document.getElementById('kiemban').click()"); await nghi(400); return hopChu(); };
  const nayBan = (await goi('ung-dung')).j.phienBan, tl = (o, ma = 200) => `Promise.resolve(new Response(${JSON.stringify(JSON.stringify(o))},{status:${ma}}))`;
  ghi('mở Giới thiệu không tự hỏi mạng, ô tự kiểm tra đang tắt', (await hopChu()).includes('Chưa kiểm tra') && !(await js("document.getElementById('tuban').checked")));
  ghi('đang ở bản mới nhất thì nói vậy', (await hoi(tl({ tag_name: `v${nayBan}` }))).includes('đang dùng bản mới nhất')); ghi('bản trên mạng cũ hơn thì không mời tải', (await hoi(tl({ tag_name: 'v1.0.9' }))).includes('đang dùng bản mới nhất'));
  ghi('mất mạng thì báo rõ', (await hoi("Promise.reject(new TypeError('Failed to fetch'))")).includes('Không nối được GitHub')); ghi('hết lượt hỏi thì báo rõ', (await hoi(tl({}, 403))).includes('giới hạn lượt hỏi')); ghi('trả lời lạ thì không nhận', (await hoi(tl({ tag_name: 'v9.9.9/../x' }))).includes('chưa trả lời được'));
  const cm = await hoi(tl({ tag_name: 'v9.10.0', published_at: '2027-01-03T02:00:00Z', body: '### Tải tệp nào\n- không lấy dòng này\n### Có gì mới ở ứng dụng 9.10.0\n- **Đậm** và [liên kết](https://x) <img src=x onerror=alert(1)>\n### Hướng dẫn\n- cũng không lấy' })); await chup('13_co_ban_moi');
  ghi('có bản mới thì hiện số bản và thay đổi, không chèn mã', cm.includes('Có bản 9.10.0') && cm.includes('Đậm và liên kết <img') && !cm.includes('không lấy') && !(await js("!!document.querySelector('#capnhat img')")), cm.slice(0, 90)); ghi('menu báo có bản mới', (await js("document.getElementById('gioithieu').textContent")) === 'Có bản 9.10.0');
  ghi('số bản bậy không mở trình duyệt', (await goi('ban-moi', { ban: '1.0.0/../x' }, true)).ma === 400 && (await goi('ban-moi', { ban: '1.0.0' }, true, undefined, {})).ma === 403);
  // Tự kiểm tra: hỏi một lần rồi thôi trong ngày; tắt thì không hỏi.
  await js("window.soHoi=0;localStorage.tuban=0;tuKiemBan()"); const d0 = await js('window.soHoi'); await js("localStorage.tuban=1;localStorage.removeItem('luctuban');tuKiemBan()"); await nghi(300); await js('tuKiemBan()'); await nghi(200); ghi('tự kiểm tra: tắt thì không hỏi, bật thì mỗi ngày một lần', d0 === 0 && (await js('window.soHoi')) === 1, `${d0}, ${await js('window.soHoi')}`);
  // Chính sách trang cho gọi đúng một địa chỉ ngoài.
  await js("window.fetch=window.goc_fetch"); const soLoi = loi.length, csp = await js("new Promise(ok=>{const v=[];document.addEventListener('securitypolicyviolation',e=>v.push(e.blockedURI));Promise.allSettled([fetch('https://api.github.com/'),fetch('https://example.com/')]).then(()=>setTimeout(()=>ok(v.length),200))})"); ghi('trang không gọi được địa chỉ ngoài nào khác', csp === 2, `${csp}`); loi.length = soLoi;
  await js("localStorage.tuban=0;localStorage.removeItem('banmoi');document.getElementById('hop').close()");

  ghi('không có chữ rác trên trang', !chuRac.length, chuRac.join('; ')); ghi('trang không báo lỗi', !loi.length, loi.slice(0, 4).join(' | ')); w.close();
} catch (e) { ghi('chạy hết các bước', false, e.stack); } finally { ed.kill(); sv.kill(); }
console.log(hong ? `CÓ ${hong} MỤC HỎNG` : 'TẤT CẢ ĐẠT'); process.exit(hong ? 1 : 0);
