'use strict';
const MA = document.querySelector('meta[name=ma]').content, $ = (i) => document.getElementById(i);
/** Tạo phần tử; chữ luôn đi qua textContent nên tên tệp lạ không chèn được mã vào trang. */
const h = (the, tt = {}, ...con) => { const e = document.createElement(the); for (const [k, v] of Object.entries(tt)) if (v === undefined || v === false || v === null) continue; else if (k.startsWith('on')) e[k] = v; else if (k === 'class') e.className = v; else e.setAttribute(k, v === true ? '' : v); e.append(...con.flat(9).filter((c) => c !== null && c !== undefined && c !== false).map((c) => c instanceof Node ? c : String(c))); return e; };
/** Thay ruột một phần tử; bỏ qua mục rỗng và trải mảng lồng nhau, điều mà replaceChildren không làm. Giữ nguyên chỗ đang cuộn. */
const thay = (i, ...con) => { const e = $(i), y = e.scrollTop; e.replaceChildren(...h('div', {}, ...con).childNodes); if (y) e.scrollTop = y; };
let henBao; const bao = (s, nut, lam) => { const b = $('bao'); b.replaceChildren(s, ...(nut ? [h('button', { onclick: () => { b.replaceChildren(); lam(); } }, nut)] : [])); clearTimeout(henBao); henBao = setTimeout(() => { b.replaceChildren(); }, nut ? 12000 : 7000); };
const goi = async (duong, tham = {}, o = {}) => { const r = await fetch(`${duong}?${new URLSearchParams(tham)}`, { ...o, headers: o.method === 'POST' ? { 'x-xuong': MA } : {} }), j = await r.json().catch(() => ({})); if (!r.ok) throw new Error(j.loi ?? 'Có lỗi'); return j; };
const gui = (d, t, body) => goi(d, t, { method: 'POST', body });
const thu = (f) => async (...a) => { try { return await f(...a); } catch (e) { bao(e.message === 'Failed to fetch' ? 'Ứng dụng đã dừng, hãy mở lại' : e.message); } };
const KET = { dat: 'Đạt', luu_y: 'Đạt, có lưu ý', hong: 'Hỏng', khong_ro: 'Chưa kết luận' };
const mb = (n) => (n / 1048576).toFixed(1).replace('.', ',') + ' MB';
const dong = (a, b) => b === null || b === undefined || b === '' ? null : h('div', {}, h('dt', {}, a), h('dd', {}, b));

// ---------------------------------------------------------------- chuyển phần, mở ngăn chi tiết
const PHAN = ['ao', 'fw', 'nap', 'sao', 'cuu', 'doi', 'chuan'], PHAN_MAY = ['nap', 'sao', 'cuu'];
let tab = '', chon = localStorage.chon ?? '', kho = [], may = {}, ngan = '', nguonMo = null;
const dangChon = () => kho.find((x) => x.id === chon), duocNap = (x) => !!x && !x.chan && !!x.ket && x.ket !== 'hong', chonBan = (id) => { chon = localStorage.chon = id; };
function mo(t) { if (t !== tab) dongNgan(); tab = t; for (const s of document.querySelectorAll('main>section')) s.hidden = s.id !== t; for (const b of document.querySelectorAll('nav button')) b.toggleAttribute('aria-current', false), b.dataset.tab === t && b.setAttribute('aria-current', 'page'); history.replaceState(null, '', '#' + t); if (t === 'fw') taiKho(); if (PHAN_MAY.includes(t)) veMay(true); if (t === 'doi') taiDoi(); if (t === 'chuan') veChuan(); if (t === 'ao') { co(); chonAo(); taiThu(); } }
/** Ngăn không khoá phần còn lại: vẫn bấm được danh sách hay máy ảo khi ngăn đang mở. Esc hoặc Đóng để cất. */
function moNgan(id, nguon) { if (ngan && ngan !== id) $(ngan).hidden = true; ngan = id; nguonMo = nguon ?? document.activeElement; $(id).hidden = false; $(id).querySelector('[data-dong]').focus({ preventScroll: true }); veNgan(); if (id === 'tepthu') { thuCu = ''; veThu(); taiThu(); } }
function dongNgan() { if (!ngan) return; $(ngan).hidden = true; ngan = ''; veNgan(); (nguonMo?.isConnected ? nguonMo : document.querySelector(`#${tab} [aria-pressed=true]`))?.focus({ preventScroll: true }); if (tab === 'fw') veKho(); }
function veNgan() { document.querySelector('main').classList.toggle('mo_ngan', !!ngan); for (const b of document.querySelectorAll('[data-ngan]')) b.setAttribute('aria-expanded', b.dataset.ngan === ngan); bo(); }
for (const b of document.querySelectorAll('nav [data-tab]')) b.onclick = () => mo(b.dataset.tab);
for (const b of document.querySelectorAll('[data-ngan]')) b.onclick = () => ngan === b.dataset.ngan ? dongNgan() : moNgan(b.dataset.ngan, b);
for (const b of document.querySelectorAll('[data-dong]')) b.onclick = dongNgan;
addEventListener('keydown', (e) => { if (e.key === 'Escape' && ngan && !$('hop').open) { e.preventDefault(); dongNgan(); } });
$('usb').onclick = () => mo('nap');
const lienKet = (toi, chu) => h('button', { onclick: () => gui('/api/lien-ket', { toi }) }, chu);
$('gioithieu').onclick = () => { hienHop(h('div', { class: 'gtieu' }, h('img', { src: '/bieu_tuong.svg', alt: '' }), h('div', {}, h('h2', {}, 'Xưởng firmware'), h('p', { class: 'mo' }, $('banung').textContent))),
  h('p', {}, 'Chạy thử, kiểm, nạp, sao lưu và cứu máy đọc sách Metalio E-Ink. Hiện hỗ trợ bản 4 Plus. Kèm sẵn firmware EDT-OS.'), h('dl', {}, dong('Tác giả', 'Nguyễn Duy Tùng'), dong('Trang', 'duytung.vn')), h('div', { id: 'capnhat' }),
  h('p', { class: 'mo nho' }, 'EDT-OS dựa trên CrossPoint Reader (MIT). Chip ảo là esp-emu của Espressif. Ứng dụng độc lập, không thuộc Metalio hay CloudZao.'), h('div', { class: 'hang' }, lienKet('tac-gia', 'Mở duytung.vn'), lienKet('ma-nguon', 'Mã nguồn'), nutDong())); veCapNhat(); };

// ---------------------------------------------------------------- bản mới của ứng dụng: chỉ hỏi GitHub khi người dùng bấm, hoặc đã bật tự kiểm tra (mỗi ngày nhiều nhất một lần)
const NOI_BAN = 'https://api.github.com/repos/gabeohp91/xuong-firmware-metalio/releases/latest', NGAY = 864e5;
let ungDung = { phienBan: '', kieu: 'khac' }, banUd = null, hoiBan = { dang: false, chu: 'Chưa kiểm tra bản mới.', kieu: 'mo' };
const moiHon = (a, b) => { const [x, y] = [a, b].map((s) => s.split('.').map(Number)), i = x.findIndex((v, k) => v !== y[k]); return i >= 0 && x[i] > y[i]; };
/** Lấy vài dòng nói về ứng dụng trong ghi chú phát hành, bỏ dấu định dạng. */
const docGhiChu = (s) => { const ra = []; let lay = false; for (const d of String(s ?? '').split(/\r?\n/)) { if (/^#/.test(d)) lay = /ứng dụng|sửa lỗi/i.test(d); else if (lay && /^[-*] /.test(d)) ra.push(d.slice(2).replace(/\[([^\]]*)\]\([^)]*\)/g, '$1').replace(/[*`]/g, '').trim()); } return ra.slice(0, 5); };
function datBanMoi(b) { banUd = b && moiHon(b.so, ungDung.phienBan) ? b : null; if (banUd) localStorage.banmoi = JSON.stringify(banUd); else localStorage.removeItem('banmoi'); const n = $('gioithieu'), c = banUd ? `Có bản ${banUd.so}` : 'Giới thiệu'; n.classList.toggle('coban', !!banUd); n.title = c; n.querySelector('span').textContent = c; }
async function kiemBan() {
  if (hoiBan.dang) return; hoiBan = { dang: true, chu: 'Đang hỏi GitHub…', kieu: 'mo' }; veCapNhat();
  try {
    let r; try { r = await fetch(NOI_BAN, { cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer', signal: AbortSignal.timeout(10000) }); } catch { throw new Error('Không nối được GitHub. Kiểm tra mạng rồi thử lại.'); }
    if (r.status === 403 || r.status === 429) throw new Error('GitHub đang giới hạn lượt hỏi. Thử lại sau một giờ.');
    const j = r.ok ? await r.json().catch(() => ({})) : {}, so = /^v?(\d+\.\d+\.\d+)$/.exec(j.tag_name ?? '')?.[1]; if (!so) throw new Error('GitHub chưa trả lời được. Thử lại sau.');
    datBanMoi({ so, ngay: j.published_at, y: docGhiChu(j.body) }); hoiBan = { dang: false, chu: banUd ? '' : `Bạn đang dùng bản mới nhất (${ungDung.phienBan}).`, kieu: 'dat' };
  } catch (e) { hoiBan = { dang: false, chu: e.message, kieu: 'luu_y' }; }
  veCapNhat();
}
function veCapNhat() {
  if (!$('capnhat')) return; const b = banUd, ngay = b && new Date(b.ngay), k = ungDung.kieu;
  thay('capnhat', h('h3', {}, 'Cập nhật'),
    b && [h('p', { class: 'luu_y' }, h('b', {}, `Có bản ${b.so}`), isNaN(ngay) ? '' : `, ra ngày ${ngay.toLocaleDateString('vi-VN')}`), !!b.y?.length && h('ul', { class: 'nho' }, b.y.map((x) => h('li', {}, x))),
      h('p', { class: 'nho' }, k === 'portable' ? 'Tải xong thì đóng ứng dụng, chuyển tệp mới vào thư mục đang chứa ứng dụng rồi mở lên. Firmware và bản sao lưu vẫn còn.' : k === 'cai' ? 'Tải xong thì đóng ứng dụng rồi chạy tệp vừa tải để cài đè. Firmware và bản sao lưu vẫn còn.' : 'Trang tải có cả bản mở là dùng và bộ cài.')],
    hoiBan.chu && !(b && hoiBan.kieu === 'mo' && !hoiBan.dang) && h('p', { class: hoiBan.kieu, role: 'status' }, hoiBan.chu),
    h('div', { class: 'hang' }, b && h('button', { class: 'chinh', onclick: thu(() => gui('/api/ban-moi', { ban: b.so })) }, k === 'khac' ? 'Mở trang tải' : 'Tải bản mới'), b && k === 'portable' && h('button', { onclick: thu(() => gui('/api/ban-moi/noi')) }, 'Mở thư mục ứng dụng'), b && k !== 'khac' && h('button', { onclick: thu(() => gui('/api/ban-moi', { ban: b.so, trang: 1 })) }, 'Xem đủ thay đổi'), h('button', { id: 'kiemban', disabled: hoiBan.dang, onclick: kiemBan }, b ? 'Kiểm tra lại' : 'Kiểm tra cập nhật')),
    h('label', { class: 'tuban' }, h('input', { type: 'checkbox', id: 'tuban', checked: localStorage.tuban === '1', onchange: (e) => { localStorage.tuban = e.target.checked ? 1 : 0; if (e.target.checked) kiemBan(); } }), h('span', {}, 'Tự kiểm tra khi mở ứng dụng', h('small', { class: 'mo' }, 'Mỗi ngày một lần. Chỉ hỏi GitHub số bản mới nhất, không gửi dữ liệu của bạn.'))));
}
async function tuKiemBan() {
  try { datBanMoi(JSON.parse(localStorage.banmoi ?? 'null')); } catch { datBanMoi(null); }
  if (localStorage.tuban !== '1' || Math.abs(Date.now() - (+localStorage.luctuban || 0)) < NGAY) return;
  const cu = banUd?.so; await kiemBan(); if (hoiBan.kieu === 'luu_y') return; localStorage.luctuban = Date.now(); if (banUd && banUd.so !== cu) bao(`Có bản ${banUd.so} của ứng dụng.`, 'Xem', () => $('gioithieu').click());
}

// ---------------------------------------------------------------- cỡ các phần: kéo giãn, thu gọn, thuận tay
const CO = { nav: 190, ngan: 440 }, so = (k, m) => +localStorage[k] || m, trong = (a, x, y) => Math.max(x, Math.min(y, a)); let rNav = so('rnav', CO.nav), rNgan = so('rngan', CO.ngan), gon = localStorage.gon === '1', trai = localStorage.tay === 'trai', cho = 0;
/** Tính lại cỡ menu và ngăn. Phần chính còn dưới 440 điểm thì ngăn nằm đè lên thay vì đẩy. Cửa sổ hẹp thì menu tự thu còn biểu tượng. */
function bo() {
  const W0 = innerWidth, hep = W0 < 820, g = gon || hep, n = g ? 54 : trong(rNav, 150, Math.min(320, W0 * .4)), con = W0 - n, w = trong(rNgan, Math.min(300, con), con - 40), s = document.documentElement.style, m = document.querySelector('main');
  s.setProperty('--nav', n + 'px'); s.setProperty('--ngan', w + 'px'); document.body.classList.toggle('trai', trai); document.querySelector('nav').classList.toggle('gon', g); m.classList.toggle('de', con - w < 440);
  $('keonav').hidden = hep; $('gon').hidden = hep; $('keongan').hidden = !ngan; $('gon').title = g ? 'Mở rộng menu' : 'Thu gọn menu';
  $('tay').lastChild.textContent = trai ? 'Tay trái' : 'Tay phải'; $('tay').title = `Đang xếp cho ${trai ? 'tay trái' : 'tay phải'}, bấm để đổi bên`;
  for (const [e, v, a, b] of [['keonav', n, 54, 320], ['keongan', w, 300, con - 40]]) for (const [k, q] of [['now', v], ['min', a], ['max', b]]) $(e).setAttribute('aria-value' + k, Math.round(q));
  if (tab === 'ao') co();
}
const datNav = (w) => { gon = w < 110; if (!gon) rNav = trong(w, 150, 320); localStorage.gon = gon ? 1 : 0; localStorage.rnav = rNav; bo(); }, datNgan = (w) => { rNgan = trong(w, 300, innerWidth); localStorage.rngan = rNgan; bo(); };
$('gon').onclick = () => datNav(gon ? rNav : 0); $('tay').onclick = () => { trai = !trai; localStorage.tay = trai ? 'trai' : 'phai'; bo(); if (tam !== 'tat') datTam(trai ? 'trai' : 'phai'); };
/** Tay kéo: chuột hoặc cảm ứng, phím mũi tên, nháy đúp. rong(e) trả về bề rộng ứng với chỗ con trỏ. */
function ganKeo(e, { rong, dat, dup, tha }) {
  let w = null; e.onpointerdown = (q) => { if (q.button) return; e.setPointerCapture(q.pointerId); w = rong(q); document.body.classList.add('dangkeo'); q.preventDefault(); e.focus({ preventScroll: true }); };
  e.onpointermove = (q) => { if (w === null) return; w = rong(q); cho ||= requestAnimationFrame(() => { cho = 0; if (w !== null) dat(w); }); };
  e.onpointerup = e.onpointercancel = () => { if (w === null) return; const c = w; w = null; document.body.classList.remove('dangkeo'); tha?.(c); };
  e.ondblclick = dup; e.onkeydown = (q) => { const d = { ArrowLeft: -24, ArrowRight: 24 }[q.key]; if (d) { q.preventDefault(); dat(+e.getAttribute('aria-valuenow') + (e.id === 'keongan' ? -d : d) * (trai ? -1 : 1)); } else if (q.key === 'Enter') { q.preventDefault(); q.stopPropagation(); dup(); } };
}
ganKeo($('keonav'), { rong: (q) => trai ? innerWidth - q.clientX : q.clientX, dat: datNav, dup: () => datNav(gon ? CO.nav : 0) });
ganKeo($('keongan'), { rong: (q) => { const r = document.querySelector('main').getBoundingClientRect(); return trai ? q.clientX - r.left : r.right - q.clientX; }, dat: datNgan, dup: () => datNgan(CO.ngan), tha: (w) => { if (w < 180) dongNgan(); } });
addEventListener('resize', bo);

// ---------------------------------------------------------------- firmware
const NHOM = { cua_toi: 'Bản của tôi', sao_luu: 'Sao lưu từ máy', tai_ve: 'Tải về' }, THU = ['hong', 'luu_y', 'khong_ro', 'dat'], hoa = (s) => s[0].toUpperCase() + s.slice(1);
/** Tên cho người đọc. Trong tệp, EDT-OS vẫn ghi tên dự án gốc, nên nhận theo số phiên bản đã từng có trong thư viện (xoá bản đó đi, máy vẫn đang chạy nó). */
const banDaCo = new Set(['1.5.0', '1.6.0', '1.7.0', '1.7.1', ...JSON.parse(localStorage.bandaco ?? '[]')]), nhoBan = () => { const n = banDaCo.size; for (const x of kho) if (x.loai === 'cua_toi' && x.duAn === 'crosspoint' && x.phienBan) banDaCo.add(x.phienBan); if (banDaCo.size > n) localStorage.bandaco = JSON.stringify([...banDaCo]); };
const tenFw = (d, p) => d === 'arduino-lib-builder' ? 'Firmware Arduino' : d === 'crosspoint' && /^\d/.test(p ?? '') && !/-vi/.test(p) && banDaCo.has(p) ? 'EDT-OS' : d;
const ten = (x) => tenFw(x.duAn, x.phienBan), ketLuan = (x) => x.chan ? ['hong', 'Không nạp được'] : x.dangKiem ? ['khong_ro', 'Đang kiểm thử…'] : x.ket ? [x.ket, KET[x.ket]] : ['khong_ro', 'Chưa kiểm thử'];
let henKho, khoCu = '';
const laBanTot = (x) => x.loai === 'cua_toi' && /^Bản tốt \d/.test(x.ten), banMoi = () => kho.find(laBanTot), boDuoc = (x) => x.loai === 'tai_ve' || (laBanTot(x) && x.id !== banMoi()?.id);
/** Chọn bản cũ để bỏ. Bản mới nhất không có trong danh sách; bản đang nằm trong máy và bản liền trước thì để sẵn là giữ. */
const donBan = thu(async () => {
  const cu = kho.filter((x) => laBanTot(x) && boDuoc(x)), trongMay = (x) => may.may?.ngan?.some((n) => n.phien_ban && n.phien_ban === x.phienBan), truoc = cu[0];
  const o = cu.map((x) => ({ x, e: h('input', { type: 'checkbox', checked: x !== truoc && !trongMay(x), onchange: () => dem() }) })), nut = h('button', { class: 'chinh', onclick: thu(async () => { const bo = o.filter((q) => q.e.checked); $('hop').close(); for (const q of bo) await gui('/api/bo', { id: q.x.id }); if (bo.some((q) => q.x.id === chon)) dongNgan(); await taiKho(); chonAo(); bao(`Đã xoá ${bo.length} bản cũ, xem ở mục Đã xoá cuối trang`); veThu(); }) }), dem = () => { const n = o.filter((q) => q.e.checked).length; nut.disabled = !n; nut.textContent = n ? `Xoá ${n} bản` : 'Xoá'; }; dem();
  hienHop(h('h2', {}, 'Dọn bản cũ'), h('p', { class: 'mo' }, cu.length ? `${banMoi().ten} là bản mới nhất nên luôn được giữ. Xoá nhầm thì lấy lại ở mục Đã xoá cuối trang.` : 'Không còn bản cũ nào.'),
    h('div', { class: 'dsbo' }, o.map(({ x, e }) => h('label', {}, e, h('span', {}, h('b', {}, x.ten), h('small', { class: 'mo' }, [ten(x), x.phienBan].filter(Boolean).join(' '))), h('em', { class: 'luu_y' }, trongMay(x) ? 'Đang ở trong máy' : x === truoc ? 'Bản liền trước' : '')))),
    h('div', { class: 'hang' }, nutDong(), cu.length > 0 && nut));
});
const taiKho = thu(async () => { clearTimeout(henKho); [kho, thungBo] = await Promise.all([goi('/api/thu-vien'), goi('/api/thung')]); nhoBan(); if (!dangChon()) chon = kho[0]?.id ?? ''; veKho(); if (ngan === 'chitiet') await veCt(); if (tab === 'fw' && kho.some((x) => x.dangKiem)) henKho = setTimeout(taiKho, 1300); });
const kiemDinh = thu(async (id) => { await gui('/api/kiem', { id }); await taiKho(); });
let thungBo = { ds: [], muc: 0, co: 0 };
const icon = (i) => { const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg'), u = document.createElementNS('http://www.w3.org/2000/svg', 'use'); s.setAttribute('class', 'bt'); u.setAttribute('href', '#' + i); s.append(u); return s; };
const hoTen = (d, p) => [tenFw(d, p), p].filter(Boolean).join(' '), nganMay = () => (may.cong?.length && may.may?.ngan) || [];
/** Bản này đang nằm trong máy không: 'chay' là đang chạy, 'kia' là ở ngăn dự phòng. Chỉ biết khi máy đang cắm và đã đọc. */
const oMay = (x) => { const n = x.phienBan && x.loai !== 'sao_luu' ? nganMay().filter((n) => n.phien_ban === x.phienBan && n.du_an === x.duAn) : []; return n.some((q) => q.dang_chon) ? 'chay' : n.length ? 'kia' : ''; };
const dangNap = () => !!may.viec && !may.viec.xong;
const xoaFw = (x) => { const lam = thu(async () => { const r = await gui('/api/bo', { id: x.id }); if (x.id === chon) dongNgan(); await taiKho(); chonAo(); veThu(); bao(`Đã xoá ${x.ten}`, 'Lấy lại', () => layLai(r.muc)); }); if (oMay(x)) hoi(`Xoá ${x.ten}?`, 'Bản này đang nằm trong máy của bạn. Máy vẫn chạy bình thường, chỉ tệp trên máy tính bị xoá.', 'Xoá', lam); else lam(); };
const layLai = thu(async (muc) => { const r = await gui('/api/thung/tra', { muc }); if (r.id) chonBan(r.id); await taiKho(); chonAo(); veThu(); taiThu(); bao('Đã lấy lại'); });
const xoaHan = () => hoi('Xoá hẳn những thứ đã xoá?', `${thungBo.muc} mục, ${mb(thungBo.co)} trong thư mục _Delete sẽ mất, không lấy lại được. Bản sao lưu máy và thẻ nhớ ảo không bị đụng tới.`, 'Xoá hẳn', thu(async () => { await gui('/api/thung/xoa'); await taiKho(); bao('Đã xoá hẳn'); }));
/** Sang phần Nạp với đúng bản này; máy đã sẵn sàng thì hỏi luôn, còn thiếu bước nào thì phần Nạp chỉ bước đó. */
const caiVao = (x) => { chonBan(x.id); mo('nap'); if (duocNap(x) && !dangNap() && may.cong?.length && may.may?.sao_luu && may.may?.ngan) hoiNap(); };
/** Hai ngăn trong máy thật, vẽ thành hai ô để thấy bản nào đang chạy, bản nào để quay về. */
function trongMay() {
  const [tieu, cau] = noiMay(), ds = nganMay(), v = dangNap(), co = may.cong?.length > 0;
  if (!ds.length) return h('div', { class: 'viec' }, h('div', {}, h('h2', {}, tieu), h('p', { class: 'mo' }, co ? `${cau} Đọc máy để biết trong đó có những bản nào.` : cau)), h('div', { class: 'hang' }, co && h('button', { disabled: v, title: 'Màn hình đứng im một lúc rồi máy tự khởi động lại', onclick: () => lamMay('do') }, v ? 'Đang làm…' : 'Đọc máy')));
  return h('div', { class: 'ngan2' }, [...ds].sort((a, b) => b.dang_chon - a.dang_chon).map((n) => h('div', { class: 'onganmay' + (n.dang_chon ? ' chay' : '') }, h('small', {}, n.dang_chon ? 'Đang chạy' : 'Để quay về'), h('b', {}, n.phien_ban ? hoTen(n.du_an, n.phien_ban) : 'Trống'),
    !n.dang_chon && n.phien_ban && may.may.hai_ngan && h('button', { disabled: v, onclick: () => hoi(`Chạy ${hoTen(n.du_an, n.phien_ban)}?`, ['Máy khởi động lại bằng bản này. Bản đang chạy vẫn nằm trong máy.', DUNG], 'Chạy bản này', () => lamMay('ve-truoc')) }, 'Chạy bản này'))));
}
function theFw(x, dang) {
  const k = ketLuan(x), o = oMay(x), [da, tong] = x.daKiem ?? [0, 0], giu = boDuoc(x) ? '' : laBanTot(x) ? 'Bản mới nhất, luôn được giữ' : x.loai === 'cua_toi' ? 'Bản dựng từ mã nguồn, không xoá ở đây' : '';
  const xem = () => { chonBan(x.id); moNgan('chitiet'); $('ct').replaceChildren(); $('ct').scrollTop = 0; veKho(); veCt(); };
  return h('div', { class: 'thefw' + (o ? ' omay' : '') + (dang ? ' dangxem' : ''), 'data-fw': x.id },
    h('button', { class: 'xem', 'aria-pressed': dang ? 'true' : 'false', title: `${x.ten}, bấm để xem chi tiết`, onclick: xem },
      h('span', { class: 'hinhfw' }, x.ket || da ? h('img', { src: `/api/anh?id=${x.id}&ma=khoi_dong&t=${da}`, alt: '', loading: 'lazy', onerror: (e) => e.target.replaceWith(icon('i_mohinh')) }) : icon('i_mohinh')),
      h('span', { class: 'chufw' }, h('b', {}, x.loai === 'tai_ve' && !x.phienBan ? x.ten : hoTen(x.duAn, x.phienBan) || x.ten), h('small', {}, x.ten), x.ghiChu && h('small', { class: 'ghi' }, x.ghiChu), h('em', { class: k[0] }, k[1]), o && h('em', { class: 'trongmay' }, o === 'chay' ? 'Đang chạy trong máy' : 'Có trong máy'))),
    x.dangKiem && h('div', { class: 'thanh' }, h('i', { style: `width:${tong ? da / tong * 100 : 0}%` })),
    h('div', { class: 'hang' }, x.chan ? null : duocNap(x) ? h('button', { class: o === 'chay' ? '' : 'chinh', disabled: dangNap(), onclick: () => caiVao(x) }, o === 'chay' ? 'Cài lại' : 'Cài vào máy') : !x.dangKiem && !x.ket && h('button', { class: 'chinh', title: 'Chạy thử 11 tình huống trên máy ảo; đạt thì mới cài được vào máy', onclick: () => kiemDinh(x.id) }, 'Kiểm thử'),
      !x.chan && h('button', { onclick: () => { chonBan(x.id); mo('ao'); batAo(x.id); } }, 'Chạy thử'),
      h('button', { class: 'xoa', disabled: !!giu || x.dangKiem, title: giu || (x.dangKiem ? 'Đang kiểm thử, chờ xong đã' : 'Xoá khỏi kho, lấy lại được'), 'aria-label': `Xoá ${x.ten}`, onclick: () => xoaFw(x) }, icon('i_xoa'), 'Xoá')));
}
function veKho() {
  const dang = ngan === 'chitiet' ? chon : '', dau = JSON.stringify([kho, dang, thungBo, may.cong, may.loiCong, may.may, dangNap(), may.viec?.phan]); if (dau === khoCu) return; khoCu = dau;
  const sao = kho.filter((x) => x.loai === 'sao_luu');
  thay('khomay', h('div', { class: 'nhom' }, 'Trong máy'), theViec(), trongMay());
  thay('ds', Object.entries(NHOM).filter(([l]) => l !== 'sao_luu').map(([l, t]) => { const v = kho.filter((x) => x.loai === l); return v.length > 0 && [h('div', { class: 'nhom' }, `${t} (${v.length})`, l === 'cua_toi' && v.filter(laBanTot).length > 1 && h('button', { onclick: donBan }, 'Dọn bản cũ')), h('div', { class: 'luoifw' }, v.map((x) => theFw(x, x.id === dang)))]; }),
    !kho.some((x) => x.loai !== 'sao_luu') && h('p', { class: 'mo', style: 'margin-top:18px' }, 'Kho đang trống. Thả một tệp firmware vào ô trên để bắt đầu.'),
    (sao.length > 0 || thungBo.muc > 0) && h('div', { class: 'phukho' },
      sao.length > 0 && xemThem('sao', `Bản sao lưu từ máy (${sao.length})`, sao.map((x) => h('div', { class: 'dong' }, h('button', { class: 'muc', 'aria-pressed': x.id === dang ? 'true' : 'false', onclick: () => { chonBan(x.id); moNgan('chitiet'); $('ct').replaceChildren(); veKho(); veCt(); } }, h('div', {}, h('b', {}, x.ten), h('small', {}, hoTen(x.duAn, x.phienBan) || ' ')), h('em', { class: ketLuan(x)[0] }, ketLuan(x)[1]))))),
      thungBo.muc > 0 && xemThem('thung', `Đã xoá (${thungBo.muc} mục, ${mb(thungBo.co)})`, thungBo.ds.map((x) => h('div', { class: 'tepthu' }, h('div', {}, h('b', {}, x.ten), h('small', { class: 'mo' }, [x.ghiChu, `xoá ngày ${x.ngay.split('-').reverse().join('/')}`].filter(Boolean).join(', '))), h('div', { class: 'hang' }, h('button', { onclick: () => layLai(x.muc) }, 'Lấy lại')))), h('div', { class: 'hang' }, h('button', { class: 'nguy', onclick: xoaHan }, 'Xoá hẳn tất cả…'), h('span', { class: 'mo nho' }, 'Xoá hẳn rồi thì không lấy lại được.')))));
}
let lanVe = 0; const moRong = {};
/** Khối mở ra xem thêm; nhớ trạng thái mở qua các lần vẽ lại trong lúc đang kiểm. */
const xemThem = (ma, tieu, ...con) => h('details', { open: !!moRong[ma], ontoggle: (e) => { moRong[ma] = e.target.open; } }, h('summary', {}, tieu), con);
const veCt = thu(async () => {
  const luot = ++lanVe, x = await goi('/api/fw', { id: chon }); if (luot !== lanVe) return; const n = x.nhan, q = x.kiem, u = n.ung, chan = n.loi.length > 0, dang = q && !q.xong, da = q ? Object.values(q.muc) : [];
  const cau = chan ? ['hong', 'Không dùng được cho máy này', 'Ứng dụng sẽ không cho nạp tệp này.'] : dang ? ['khong_ro', `Đang kiểm thử ${da.length}/${q.tong}`, 'Bạn có thể xem phần khác, việc kiểm vẫn chạy.'] : !q ? ['khong_ro', 'Chưa kiểm thử', 'Kiểm thử trên máy ảo trước, rồi mới nạp vào máy thật.'] : q.cu ? ['khong_ro', 'Kết quả cũ', 'Bộ kiểm đã đổi từ lần kiểm trước, nên kiểm lại.'] : { dat: ['dat', 'Đạt', 'Không phép thử nào có vấn đề.'], luu_y: ['luu_y', 'Đạt, có lưu ý', 'Không có gì hỏng. Đọc các lưu ý dưới đây trước khi nạp.'], hong: ['hong', 'Có mục hỏng', n.ghepNen ? 'Tệp này chỉ có phần ứng dụng nên phải ghép với nền của firmware khác, lỗi có thể do việc ghép. Hãy tìm bản đầy đủ.' : 'Ứng dụng không cho nạp bản này vào máy thật.'], khong_ro: ['khong_ro', 'Chưa kết luận được', 'Máy ảo chưa mô phỏng đủ phần mà firmware này cần.'] }[q.ket];
  const nap = q?.xong && !q.cu && q.ket !== 'hong' && !chan, sap = da.sort((a, b) => THU.indexOf(a.ket) - THU.indexOf(b.ket)), vuong = sap.filter((m) => m.ket !== 'dat'), dat = sap.filter((m) => m.ket === 'dat');
  const phep = (m) => h('div', { class: 'pt' }, h('div', {}, h('b', { class: m.ket === 'dat' ? '' : m.ket }, m.ten), m.y.filter((v) => v[0] !== 'dat' || m.ket === 'dat').map((v) => h('p', {}, v[1])), m.anh && h('a', { href: `/api/anh?id=${x.id}&ma=${m.ma}&log`, target: '_blank' }, 'Nhật ký')), m.anh && h('img', { src: `/api/anh?id=${x.id}&ma=${m.ma}&t=${q.luc}`, alt: `Màn hình ở phép thử ${m.ten}`, onclick: (e) => { thay('hop', h('img', { src: e.target.src, alt: '' })); $('hop').showModal(); } }));
  $('ctten').textContent = x.ten ?? n.ten;
  thay('ct',
    h('section', {}, h('div', { class: 'kl ' + cau[0] }, cau[1]), h('p', { class: 'mo' }, cau[2]), n.loi.map((s) => h('p', { class: 'hong' }, hoa(s))), n.canhBao.map((s) => h('p', { class: 'luu_y' }, s)),
      h('div', { class: 'hang' }, nap ? h('button', { class: 'chinh', onclick: () => caiVao(kho.find((y) => y.id === x.id) ?? x) }, 'Cài vào máy') : !chan && !dang && (!q || q.cu) && h('button', { class: 'chinh', onclick: () => kiemDinh(x.id) }, q ? 'Kiểm lại' : 'Kiểm thử'), !chan && h('button', { onclick: () => { mo('ao'); batAo(x.id); } }, 'Chạy trên máy ảo')),
      dang && h('div', { class: 'dai', role: 'img', 'aria-label': `Đã xong ${da.length} trên ${q.tong} phép thử` }, sap.map((m) => h('i', { class: m.ket })), Array.from({ length: Math.max(0, q.tong - da.length) }, () => h('i')))),
    vuong.length > 0 && h('section', {}, h('h3', {}, q.ket === 'hong' ? 'Chỗ hỏng và lưu ý' : 'Cần đọc'), vuong.map(phep)),
    dat.length > 0 && xemThem('dat', `${dat.length} phép thử đạt`, dat.map(phep)),
    xemThem('tin', 'Thông tin tệp', h('dl', {}, dong('Tệp', n.ten), dong('Dung lượng', mb(n.coTep)), dong('Loại', n.loai), u && dong('Firmware', `${ten(u)} ${u.phienBan}`), u && dong('Dựng lúc', u.luc), u && dong('Ngăn chứa', n.soNgan >= 2 ? 'hai ngăn, có đường quay về' : 'một ngăn'), u && dong('Còn trống', mb(Math.max(0, u.conTrong))))),
    !dang && (boDuoc(x) || (q && !q.cu && !chan)) && h('section', { class: 'hang' }, q && !q.cu && !chan && h('button', { onclick: () => kiemDinh(x.id) }, 'Kiểm lại'), boDuoc(x) && h('button', { onclick: () => xoaFw(kho.find((y) => y.id === x.id) ?? x) }, icon('i_xoa'), 'Xoá khỏi kho')));
});
/** Thêm một hay nhiều firmware: thẻ mới nháy viền để thấy ngay nó nằm đâu. */
const them = thu(async (ds) => {
  const f = [...ds].filter((x) => /\.(bin|zip)$/i.test(x.name)); if (!f.length) return bao('Chỉ nhận firmware dạng .bin hoặc .zip'); const id = [];
  for (const x of f) { bao(`Đang thêm ${x.name}…`); id.push((await gui('/api/them', { ten: x.name }, x)).id); }
  chonBan(id[0]); await taiKho(); const moi = kho.filter((x) => id.includes(x.id)), chan = moi.filter((x) => x.chan);
  for (const x of moi) document.querySelector(`[data-fw="${x.id}"]`)?.classList.add('moi'); document.querySelector('.thefw.moi')?.scrollIntoView({ block: 'center' });
  bao(chan.length ? `${chan[0].ten} không dùng được cho máy này, bấm vào thẻ để xem lý do` : moi.length > 1 ? `Đã thêm ${moi.length} firmware` : `Đã thêm ${moi[0]?.ten ?? f[0].name}. Bấm Kiểm thử trước khi cài vào máy.`);
});
$('tep').onchange = (e) => { them(e.target.files); e.target.value = ''; };
const vungTha = () => $(tab === 'doi' ? 'thadoi' : tab === 'ao' ? (ngan === 'tepthu' ? 'thathu' : 'may_ve') : 'tha'), thoiTha = () => { for (const i of ['tha', 'thadoi', 'thathu', 'may_ve']) $(i).classList.remove('vao'); };
addEventListener('dragover', (e) => { e.preventDefault(); vungTha().classList.add('vao'); }); addEventListener('dragleave', thoiTha);
// Thả ở phần nào thì phần đó nhận; còn lại đoán theo loại tệp: .bin là firmware, thứ khác thì đem đổi.
addEventListener('drop', (e) => { e.preventDefault(); thoiTha(); const f = e.dataTransfer.files[0]; if (!f) return; if (tab === 'ao' && f.type.startsWith('image/')) return xemMau(f); if (/\.lua$/i.test(f.name) || (tab === 'ao' && /\.(bin|zip)$/i.test(f.name))) { if (tab !== 'ao') mo('ao'); return nhanThu([...e.dataTransfer.files]); } if (/\.bin$/i.test(f.name) || (tab === 'fw' && /\.zip$/i.test(f.name))) { mo('fw'); return them(e.dataTransfer.files); } mo('doi'); thaVao(e.dataTransfer); });

// ---------------------------------------------------------------- đổi tệp
const doiO = { noi: 'ao', giu_doc: '0', anh: 'Anh', gop: '1', fps: '5', xam: '16', co: 'tu', tp: '0', ...JSON.parse(localStorage.doi ?? '{}') }, DUOI_ANH = /\.(jpe?g|png|webp|gif|bmp|tiff?|heic|heif|avif|jp2|jfif)$/i, NOI = { ao: 'thẻ của máy ảo', the: 'thẻ nhớ', thu_muc: 'thư mục trên máy tính' };
const cc = (n) => n < 1e6 ? Math.max(1, Math.round(n / 1000)) + ' KB' : mb(n);
let doi = { viec: [], the: null, thuMuc: '' }, henDoi, doiCu = '', dangGui = Promise.resolve(); const tienGui = new Map();
/** Đọc các mục được thả, kể cả thư mục, thành [{ten, thuMuc, tep: [[đường, File]]}]. */
async function docTha(dt) {
  const muc = [...dt.items].map((i) => i.webkitGetAsEntry?.()).filter(Boolean), tepCua = (e) => new Promise((ok, hong) => e.file(ok, hong));
  const di = async (e, truoc, ra) => { if (e.isFile) return ra.push([truoc + e.name, await tepCua(e)]); const d = e.createReader(); for (;;) { const v = await new Promise((ok, hong) => d.readEntries(ok, hong)); if (!v.length) break; for (const x of v) await di(x, truoc + e.name + '/', ra); } };
  return Promise.all(muc.map(async (e) => { const tep = []; await di(e, '', tep); return { ten: e.name, thuMuc: e.isDirectory, tep }; }));
}
/** Nhiều ảnh lẻ thả cùng lúc là một cuốn truyện; tên lấy phần đầu chung của tên ảnh. */
function gopAnh(ds) {
  const anh = ds.filter((x) => !x.thuMuc && DUOI_ANH.test(x.ten)); if (doiO.gop !== '1' || anh.length < 4) return ds;
  let c = anh[0].ten; for (const x of anh) while (!x.ten.startsWith(c)) c = c.slice(0, -1); c = c.replace(/[\s\d_.()-]+$/, ''); const ten = c.length > 2 ? c : `Truyện ${new Date().toLocaleString('sv').slice(0, 16).replace(':', 'h')}`;
  return [...ds.filter((x) => !anh.includes(x)), { ten, thuMuc: true, tep: anh.map((x) => [`${ten}/${x.ten}`, x.tep[0][1]]) }];
}
const guiTep = (id, duong, f, bao2) => new Promise((ok, hong) => { const x = new XMLHttpRequest(); x.open('POST', '/api/doi/gui?' + new URLSearchParams({ id, duong })); x.setRequestHeader('x-xuong', MA); x.upload.onprogress = (e) => bao2(e.loaded); x.onload = () => x.status === 200 ? ok() : hong(new Error(JSON.parse(x.responseText || '{}').loi ?? 'Không gửi được tệp')); x.onerror = () => hong(new Error('Failed to fetch')); x.send(f); });
/** Gửi lần lượt từng món để ổ đĩa không bị giằng co; máy chủ tự xếp hàng phần đổi. */
const nhanDoi = (ds) => { for (const m of gopAnh(ds)) if (m.tep.length) dangGui = dangGui.then(thu(async () => {
  const co = m.tep.reduce((a, [, f]) => a + f.size, 0), { id } = await gui('/api/doi/moi', { ten: m.ten, co, noi: doiO.noi, giu_doc: doiO.giu_doc, anh: doiO.anh, fps: doiO.fps, ...mucAnh(), thu_muc: m.thuMuc ? 1 : 0 }); taiDoi(); let da = 0;
  try { for (const [d, f] of m.tep) { await guiTep(id, d, f, (n) => { tienGui.set(id, (da + n) / Math.max(1, co)); veDoi(); }); da += f.size; } await gui('/api/doi/chay', { id }); } catch (e) { await gui('/api/doi/huy', { id }).catch(() => {}); if (doi.viec.find((v) => v.id === id)?.trang !== 'huy') throw e; } finally { tienGui.delete(id); taiDoi(); }
})); };
const thaVao = thu(async (dt) => nhanDoi(await docTha(dt)));
$('doitep').onchange = (e) => { nhanDoi([...e.target.files].map((f) => ({ ten: f.name, tep: [[f.name, f]] }))); e.target.value = ''; };
$('doithumuc').onchange = (e) => { const f = [...e.target.files]; if (f.length) nhanDoi([{ ten: f[0].webkitRelativePath.split('/')[0], thuMuc: true, tep: f.map((x) => [x.webkitRelativePath, x]) }]); e.target.value = ''; };
let lanDoi = 0; const taiDoi = thu(async () => { clearTimeout(henDoi); const lan = ++lanDoi, moi = await goi('/api/doi'); if (lan !== lanDoi) return; doi = moi;   // có lượt hỏi mới hơn thì bỏ câu trả lời cũ
  if (doiO.noi === 'the' && !doi.the && !localStorage.doi) doiO.noi = 'ao'; veDoi(); if (tab === 'doi') henDoi = setTimeout(taiDoi, doi.viec.some((v) => ['cho', 'dang', 'gui'].includes(v.trang)) ? 700 : 3000); });
const mucAnh = () => ({ xam: doiO.xam, co: doiO.co, tp: doiO.tp });
const NUT_DOI = [['doinoi', 'noi'], ['doiphim', 'giu_doc'], ['doianh', 'anh'], ['doigop', 'gop'], ...['doi', 'xet'].flatMap((t) => [[t + 'xam', 'xam'], [t + 'co', 'co'], [t + 'tp', 'tp']])];
function datDoi(k, v) { doiO[k] = v; localStorage.doi = JSON.stringify(doiO); doiCu = ''; if (k === 'noi' && ngan === 'doixet') dongNgan(); veDoi(); if (['xam', 'co', 'tp'].includes(k)) xemThu(); }
for (const [i, k] of NUT_DOI) for (const b of $(i).children) b.onclick = () => datDoi(k, b.dataset.v); $('doifps').value = doiO.fps; $('doifps').onchange = () => datDoi('fps', $('doifps').value);
$('doimo').onclick = thu(() => gui('/api/doi/mo', { noi: doiO.noi })); $('doidon').onclick = thu(async () => { await gui('/api/doi/don'); taiDoi(); });
/** Máy ảo đang chạy thì bật lại để nó soát thẻ và thấy tệp mới. */
const xemAo = () => { mo('ao'); const id = may.ao?.kieu === 'nhanh' ? may.ao.id : (dangChon()?.nhanh ? chon : kho.find((x) => x.nhanh)?.id); kieuAo = localStorage.kieuao = 'nhanh'; if (id) batAo(id); else bao('Chưa có bản nào chạy nhanh được trên máy ảo'); };
function veDoi() {
  const dau = JSON.stringify([doi, [...tienGui], doiO]); if (dau === doiCu) return; doiCu = dau;
  for (const [i, k] of NUT_DOI) for (const b of $(i).children) b.setAttribute('aria-pressed', b.dataset.v === doiO[k]);
  $('doinoi').children[1].textContent = doi.the ? `Thẻ nhớ ${doi.the.ten}` : 'Thẻ nhớ'; const cho = (n) => (n / 1e9).toFixed(1).replace('.', ',') + ' GB';
  for (const i of ['thadoi', 'doinut']) $(i).hidden = !!doi.thieu; $('noict').textContent = doi.thieu ? doi.thieu : doiO.noi === 'ao' ? 'Đổi xong là xem được ngay trên máy ảo.' : doiO.noi === 'thu_muc' ? doi.thuMuc.replaceAll('/', '\\') : doi.the ? `Còn trống ${cho(doi.the.trong)} trên ${cho(doi.the.tong)}.` : 'Chưa thấy thẻ. Cắm đầu đọc thẻ, hoặc bật chế độ ổ đĩa USB trên máy.'; $('noict').className = 'nho ' + (doiO.noi === 'the' && !doi.the ? 'luu_y' : 'mo');
  $('doimo').disabled = doiO.noi === 'the' && !doi.the; $('doidon').hidden = !doi.viec.some((v) => v.kieu !== 'xet' && ['xong', 'hong', 'huy'].includes(v.trang));
  veXet();
  thay('doids', doi.viec.filter((v) => v.kieu !== 'xet').map((v) => {
    const chay = ['gui', 'cho', 'dang'].includes(v.trang), phan = v.trang === 'gui' ? tienGui.get(v.id) ?? 0 : v.phan, tep = v.muc.flatMap((m) => m.ra), co = tep.reduce((a, x) => a + x[1], 0), sach = v.muc.findIndex((m) => /\.(txt|epub|docx)$/i.test(m.ra[0][0]));
    const dem = {}; for (const m of v.muc) dem[m.loai] = (dem[m.loai] ?? 0) + 1;
    return h('div', { class: 'viec' + (v.trang === 'xong' && !v.loi.length ? ' dat_o' : v.trang === 'hong' ? ' hong_o' : '') }, h('div', {}, h('h3', {}, v.ten),
      chay ? h('p', { class: 'mo nho' }, v.trang === 'gui' ? `Đang nhận tệp ${Math.round(phan * 100)}%` : v.chu.replace(`${v.ten.replace(/\.[^.]+$/, '')}: `, '')) :
      v.trang === 'huy' ? h('p', { class: 'mo nho' }, v.kieu === 'nhe' ? 'Đã huỷ. Tệp nào làm xong thì đã thay, còn lại giữ nguyên.' : 'Đã huỷ') : v.kieu === 'nhe' ? v.kq && h('p', { class: 'nho' }, h('span', { class: 'dat' }, `Xong ${v.kq.xong} tệp`), v.kq.truoc > 0 ? `, từ ${cc(v.kq.truoc)} còn ${cc(v.kq.sau)}` : '', v.kq.giu > 0 ? `. ${v.kq.giu} tệp đã gọn sẵn nên giữ nguyên` : '', '. Bản gốc cất trên máy tính.') : v.muc.length > 0 && h('p', { class: 'nho' }, v.muc.length === 1 ? [h('span', { class: 'dat' }, v.muc[0].loai), [v.muc[0].nhac, co > 0 && cc(co)].filter(Boolean).map((s) => ', ' + s).join(''), `. Đã đưa vào ${NOI[v.noi]}.`] : [h('span', { class: 'dat' }, Object.entries(dem).map(([l, n]) => `${n} ${l.toLowerCase()}`).join(', ')), `, ${cc(co)}. Đã đưa vào ${NOI[v.noi]}.`]),
      v.loi.length > 0 && h('ul', {}, v.loi.slice(0, 6).map((l) => h('li', { class: 'hong nho' }, l.tep && (v.loi.length > 1 || v.muc.length > 0) ? `${l.tep}: ` : '', hoa(l.loi))), v.loi.length > 6 && h('li', { class: 'mo nho' }, `và ${v.loi.length - 6} lỗi khác`))),
      h('div', { class: 'hang' }, chay ? h('button', { onclick: thu(async () => { await gui('/api/doi/huy', { id: v.id }); taiDoi(); }) }, 'Huỷ') : v.kieu === 'nhe' ? (v.kq || v.trang === 'huy') && h('button', { onclick: thu(() => gui('/api/doi/mo', { id: v.id })) }, 'Mở bản gốc') : v.muc.length > 0 && [sach >= 0 && !v.doc && h('button', { title: 'Đọc thành MP3 trên máy tính bằng giọng Hải Đăng của VieNeu, rồi đặt vào mục Nghe', onclick: thu(async () => { await gui('/api/doi/doc', { id: v.id, muc: sach }); taiDoi(); }) }, 'Đọc thành MP3'), h('button', { onclick: thu(() => gui('/api/doi/mo', { id: v.id })) }, 'Mở thư mục'), v.noi === 'ao' && h('button', { class: 'chinh', onclick: xemAo }, 'Xem trên máy ảo')]),
      chay && h('div', { class: 'rong thanh', role: 'progressbar', 'aria-valuenow': Math.round(phan * 100) }, h('i', { style: `width:${phan * 100}%` })));
  }));
}

// ---------------------------------------------------------------- đánh giá và làm nhẹ những tệp đang có trên thẻ
let xetId = 0, xetXem = '', xetLan = 0, xetSau = 0; const xetChon = new Set();
const viecXet = () => doi.viec.find((v) => v.kieu === 'xet' && v.noi === doiO.noi), dangLamDoi = (v) => ['gui', 'cho', 'dang'].includes(v?.trang), chayXet = thu(async () => { await gui('/api/doi/xet', { noi: doiO.noi }); taiDoi(); });
const demTep = (n, s) => n > 0 && `${n} tệp ${s}`, xemDuoc = (x) => x.k !== 'hong' && x.k !== 'la' && /\.(jpe?g|png|webp|gif|bmp|tiff?|heic|heif|avif|jp2|jfif|cbz|epub)$/i.test(x.tep);
function veXet() {
  // làm nhẹ xong thì đánh giá lại, để con số trên trang đúng với thẻ lúc này
  const nhe = doi.viec.find((x) => x.kieu === 'nhe' && x.noi === doiO.noi && !dangLamDoi(x)); if (nhe && (viecXet()?.id ?? 0) < nhe.id && xetSau !== nhe.id) { xetSau = nhe.id; setTimeout(chayXet); }
  const v = viecXet(), q = v?.kq, chay = dangLamDoi(v), ban = doi.viec.some((x) => x.kieu === 'nhe' && x.noi === doiO.noi && dangLamDoi(x)), co = !doi.thieu && (doiO.noi !== 'the' || doi.the);
  if ((v?.id ?? 0) !== xetId && q) { xetId = v.id; xetXem = ''; $('xetanh').replaceChildren(); xetChon.clear(); for (const x of q.tep) if (x.k === 'nang' || x.k === 'doi') xetChon.add(x.tep); veXetDs(); }
  if (!co || (!q && ngan === 'doixet')) { if (ngan === 'doixet') dongNgan(); }
  const viec = q && (q.dem.nang ?? 0) + (q.dem.doi ?? 0), y = q && [demTep(q.dem.nang, 'nặng hơn mức máy cần'), demTep(q.dem.doi, 'máy chưa đọc được nhưng đổi được'), demTep(q.dem.hong, 'hỏng'), demTep(q.dem.la, 'máy không dùng')].filter(Boolean).join(', ');
  thay('xetthe', co && h('div', { class: 'viec' }, h('div', {}, h('h3', { style: 'margin:0' }, q ? `${NOI[doiO.noi][0].toUpperCase() + NOI[doiO.noi].slice(1)}: ${q.tong} tệp, ${cc(q.co)}` : 'Tệp đang có sẵn'),
    h('p', { class: 'nho ' + (v?.trang === 'hong' ? 'hong' : 'mo') }, chay ? v.chu : v?.trang === 'hong' ? hoa(v.loi[0]?.loi ?? 'Không đánh giá được') : q ? (y ? y + '.' : 'Mọi tệp đều hợp với máy.') : 'Xem tệp nào nặng quá mức máy cần, tệp nào máy chưa đọc được.')),
    h('div', { class: 'hang' }, chay ? h('button', { onclick: thu(async () => { await gui('/api/doi/huy', { id: v.id }); taiDoi(); }) }, 'Huỷ') : [h('button', { disabled: ban, onclick: chayXet }, q ? 'Đánh giá lại' : 'Đánh giá'), q && q.tep.length > 0 && h('button', { class: viec ? 'chinh' : '', disabled: ban, onclick: (e) => moNgan('doixet', e.currentTarget) }, viec ? 'Xem và làm nhẹ' : 'Xem')]),
    chay && h('div', { class: 'rong thanh', role: 'progressbar', 'aria-valuenow': Math.round(v.phan * 100) }, h('i', { style: `width:${v.phan * 100}%` }))));
}
function veXetDs() {
  const q = viecXet()?.kq; if (!q) return; const nhom = (ks) => q.tep.filter((x) => ks.includes(x.k)).sort((a, b) => b.co - a.co), lam = nhom(['nang', 'doi']), bo = nhom(['hong', 'la']);
  const ten = (x) => [x.tep.split('/').pop(), h('small', {}, [x.tep.split('/').slice(0, -1).join('/'), x.y].filter(Boolean).join(': '))];
  thay('xetds', lam.length > 0 && [h('label', { class: 'hang', style: 'margin-bottom:6px' }, h('input', { type: 'checkbox', checked: lam.every((x) => xetChon.has(x.tep)), onchange: (e) => { for (const x of lam) if (e.target.checked) xetChon.add(x.tep); else xetChon.delete(x.tep); veXetDs(); } }), `Chọn cả ${lam.length} tệp`),
    lam.map((x) => h('div', { class: 'xettep' + (x.tep === xetXem ? ' xem' : '') }, h('input', { type: 'checkbox', 'aria-label': x.tep, checked: xetChon.has(x.tep), onchange: (e) => { if (e.target.checked) xetChon.add(x.tep); else xetChon.delete(x.tep); veXetDs(); } }),
      xemDuoc(x) ? h('button', { title: 'Xem thử trước và sau', onclick: () => { xetXem = x.tep; veXetDs(); xemThu(); } }, ten(x)) : h('div', {}, ten(x)), h('em', {}, cc(x.co), x.con > 0 && x.con < x.co * .95 && h('b', {}, `còn ~${cc(x.con)}`))))],
    bo.length > 0 && [h('p', { class: 'nhom' }, 'Không làm nhẹ được'), bo.map((x) => h('div', { class: 'xettep khong' }, h('div', {}, ten(x)), h('em', {}, cc(x.co))))]);
  const n = lam.filter((x) => xetChon.has(x.tep)); thay('xetlam', h('button', { class: 'chinh', disabled: !n.length, onclick: () => hoi(`Làm nhẹ ${n.length} tệp?`, [`Tệp trên ${NOI[doiO.noi]} được thay bằng bản hợp với máy, tên giữ nguyên. Bản gốc được chép về máy tính trước, trong ${doi.thuMuc.replaceAll('/', '\\')}\\Ban_goc.`, doiO.noi === 'the' ? 'Đừng rút cáp hay thẻ khi đang làm.' : ''].filter(Boolean), 'Làm nhẹ', thu(async () => { await gui('/api/doi/nhe', { noi: doiO.noi, ...mucAnh() }, JSON.stringify(n.map((x) => x.tep))); dongNgan(); taiDoi(); })) }, n.length ? `Làm nhẹ ${n.length} tệp` : 'Chưa chọn tệp nào'));
}
const xemThu = thu(async () => {
  if (!xetXem || ngan !== 'doixet') return; const lan = ++xetLan, tep = xetXem; $('xetanh').classList.add('cho');
  try {
    const t = await gui('/api/doi/xem-thu', { noi: doiO.noi, tep, ...mucAnh() }); if (lan !== xetLan) return; const u = 'data:image/png;base64,' + t.anh;
    thay('xetanh', h('figure', {}, h('img', { src: u, alt: 'Hình trên màn máy: bên trái là bây giờ, bên phải là sau khi làm nhẹ', onclick: () => hienHop(h('img', { class: 'ngang', src: u, alt: '' })) }), h('div', { class: 'hai' }, h('span', {}, h('b', {}, 'Bây giờ'), `${t.w} × ${t.h}`, t.co ? `, ${cc(t.co)}` : ''), h('span', {}, h('b', {}, 'Sau khi làm nhẹ'), `${t.w2} × ${t.h2}, ${cc(t.co2)}`))));
  } catch (e) { if (lan === xetLan) { $('xetanh').replaceChildren(); throw e; } } finally { if (lan === xetLan) $('xetanh').classList.remove('cho'); }
});

// ---------------------------------------------------------------- hộp thoại
const nutDong = () => h('button', { onclick: () => $('hop').close() }, 'Đóng'), hienHop = (...con) => { thay('hop', ...con); $('hop').showModal(); };
function hoi(tieu, y, nut, lam, go) {
  const o = go && h('input', { 'aria-label': `Gõ ${go}`, oninput: () => { b.disabled = o.value.trim().toLowerCase() !== go; } });
  const b = h('button', { class: go ? 'nguy' : 'chinh', disabled: !!go, onclick: () => { $('hop').close(); lam(); } }, nut);
  hienHop(h('h2', {}, tieu), [y].flat().map((s) => h('p', {}, s)), go && h('p', { class: 'mo' }, `Gõ “${go}” để tiếp tục.`), go && o, h('div', { class: 'hang' }, h('button', { onclick: () => $('hop').close() }, 'Thôi'), b));
}
/** Chọn một bản ngay tại chỗ, không phải rời trang. */
const chonTrong = (tieu, y, ds, lay) => hienHop(h('h2', {}, tieu), h('p', { class: 'mo' }, y), ds.map((x) => { const k = ketLuan(x); return h('div', { class: 'dong' }, h('button', { class: 'muc', onclick: () => { $('hop').close(); lay(x); } }, h('div', {}, h('b', {}, x.ten), h('small', {}, [ten(x), x.phienBan].filter(Boolean).join(' '))), h('em', { class: k[0] }, k[1]))); }), h('div', { class: 'hang' }, nutDong()));
$('hop').onclick = (e) => { if (e.target === $('hop')) $('hop').close(); };

// ---------------------------------------------------------------- máy thật: nạp, sao lưu và khôi phục, cứu máy
let veCu = '', banSao = '', phien = null, sauDo = null;      // phien: đổi khi ứng dụng khởi động lại, lúc đó trang tự tải lại. sauDo: việc làm tiếp khi lệnh vừa gửi chạy xong
const lamMay = thu(async (lenh, t = {}, tiep = null) => { const luc = may.viec?.luc; await gui('/api/may', { lenh, ...t }); sauDo = tiep && { luc, tiep }; await hoiMay(); });
const hoiMay = async () => {
  try { may = await goi('/api/may'); } catch { return; } phien ??= may.phien; if (phien !== may.phien) return location.reload();
  const c = may.cong.length, v = may.viec; $('usb').firstChild.className = 'cham' + (c ? ' co' : may.loiCong ? ' loi' : '');
  $('usb').lastChild.textContent = v && !v.xong ? `Đang ${v.ten.toLowerCase()} ${Math.round((v.phan ?? 0) * 100)}%` : c ? `Máy đang cắm (${may.cong[0]})` : { khong_tra_loi: 'Có thiết bị USB không trả lời', o_dia: 'Máy đang ở chế độ ổ đĩa' }[may.loiCong] ?? 'Chưa cắm máy';
  if (sauDo && v?.xong && v.luc !== sauDo.luc) { const f = sauDo.tiep; sauDo = null; if (v.ma === 0) f(); }
  if (PHAN_MAY.includes(tab)) veMay(); if (tab === 'fw') veKho();
};
const DUNG = 'Trong lúc làm, màn hình của máy sẽ đứng im. Đừng rút cáp.', XU_LY = ['Bấm phím Nguồn để máy thức và hiện màn hình chính.', 'Rút cáp, chờ vài giây rồi cắm lại trong lúc máy đang thức.', 'Đổi sang cáp khác có truyền dữ liệu, cắm thẳng vào máy tính, không qua bộ chia.', 'Vẫn không được thì sang phần Cứu máy.'];
const lucSao = (s) => s.replace(/^Sao lưu /, 'lúc '), tomViec = (t, y, ...n) => h('div', { class: 'viec' }, h('div', {}, h('h2', {}, t), h('p', { class: 'mo' }, y)), h('div', { class: 'hang' }, n));
const hoiSao = (tiep) => hoi('Sao lưu máy?', ['Chép toàn bộ 16 MB trong máy ra máy tính. Chỉ đọc, không ghi gì vào máy.', DUNG], 'Sao lưu', () => lamMay('sao-luu', {}, tiep));
const hoiKhoiPhuc = (s) => hoi('Khôi phục máy?', [`Ghi lại nguyên bản sao lưu ${lucSao(s.ten)}. Firmware và cài đặt đang có trong máy sẽ mất, thẻ nhớ không đổi.`, DUNG], 'Khôi phục', () => lamMay('khoi-phuc', { sao: s.id }), 'khoi phuc');
/** Firmware của mình trên máy hai ngăn thì chỉ thay ngăn trống; còn lại phải ghi trọn máy nên bắt gõ chữ để xác nhận. */
function hoiNap() {
  const x = dangChon(), m = may.may; if (!duocNap(x) || !m?.sao_luu) return veMay(true); const chua = x.ket === 'khong_ro' && 'Máy ảo chưa kết luận được về bản này, nên rủi ro cao hơn bình thường.';
  if (x.loai === 'cua_toi' && m.hai_ngan) { const dang = m.ngan.find((n) => n.dang_chon), kia = m.ngan.find((n) => !n.dang_chon); return hoi(`Nạp ${x.ten}?`, [`${ten(x)} ${x.phienBan} được ghi vào ngăn còn lại${kia?.phien_ban ? `, thay bản ${kia.phien_ban}` : ''}. Bản ${dang?.phien_ban ?? 'đang chạy'} giữ nguyên để quay về. Cài đặt và thẻ nhớ không đổi.`, chua, DUNG].filter(Boolean), 'Nạp vào máy', () => lamMay('nap-ngan', { id: x.id })); }
  hoi(`Nạp ${x.ten}?`, ['Toàn bộ 16 MB trong máy sẽ được thay bằng đúng bản đã kiểm thử. Cài đặt lưu trong máy sẽ mất; sách trên thẻ nhớ không đổi.', chua, DUNG, 'Nếu bản mới không chạy, dùng Khôi phục để trả máy về như cũ.'].filter(Boolean), 'Nạp vào máy', () => lamMay('nap-anh', { id: x.id }), 'nap');
}
const docRoiNap = () => lamMay('do', {}, hoiNap), kiemRoiXem = (id) => { chonBan(id); mo('fw'); moNgan('chitiet'); kiemDinh(id); };
/** Câu nói về máy đang cắm, dùng chung cho cả ba phần. */
function noiMay() {
  const co = may.cong?.length > 0, m = may.may, chay = m?.ngan?.find((n) => n.dang_chon), dang = chay?.du_an && `${tenFw(chay.du_an, chay.phien_ban)} ${chay.phien_ban}`;
  if (!co) return { khong_tra_loi: ['Máy không trả lời', 'Windows thấy một thiết bị USB nhưng không nói chuyện được với nó.'], o_dia: ['Máy đang ở chế độ ổ đĩa', 'Thoát chế độ này trên máy rồi cắm lại.'] }[may.loiCong] ?? ['Chưa cắm máy', 'Cắm máy vào máy tính bằng cáp USB-C có truyền dữ liệu.'];
  return ['Máy đang cắm', !m ? 'Chưa đọc máy này lần nào.' : m.ngan ? (dang ? `Đang chạy ${dang}.` : 'Không nhận ra firmware đang chạy.') : m.nho ? 'Đã nhận ra máy của bạn.' : 'Firmware trong máy vừa được thay.'];
}
/** Việc đang chạy hoặc vừa xong; hiện ở cả ba phần để đi đâu cũng thấy. */
function theViec() {
  const v = may.viec; if (!v || (v.lenh === 'do' && v.ma === 0)) return null; const ban = !v.xong, tot = v.ma === 0;
  return h('div', { class: 'viec ' + (ban ? '' : tot ? 'dat_o' : 'hong_o') }, h('div', {}, h('h2', { class: ban ? '' : tot ? 'dat' : 'hong' }, ban ? `Đang ${v.ten.toLowerCase()}…` : tot ? `${v.ten}: xong` : `${v.ten}: không thành công`), ban ? h('p', {}, DUNG) : h('p', {}, (v.dong.at(-1) ?? '').replace(/^DỪNG: |^Xong\. /, '').replace(/^./, (c) => c.toUpperCase())),
    !ban && !tot && v.ghi && h('p', { class: 'hong' }, 'Cứ để cáp cắm và bấm lại lệnh vừa rồi. Không được nữa thì sang Cứu máy.')), h('div', { class: 'hang' }, !ban && v.ghi && tab !== 'cuu' && h('button', { onclick: () => mo('cuu') }, tot ? 'Máy không lên?' : 'Cứu máy'), h('button', { onclick: () => moNgan('chitietmay') }, 'Nhật ký')), ban && v.phan !== null && h('div', { class: 'thanh rong' }, h('i', { style: `width:${v.phan * 100}%` })));
}
/** Hình máy thu nhỏ, khoanh những phím cần bấm. */
const hinhMay = (...phim) => h('div', { class: 'may nhomay', role: 'img', 'aria-label': 'Vị trí các phím cần bấm trên cạnh máy' }, h('div', { class: 'kinh' }), h('div', { class: 'man' }), ['ai', 'tang', 'giam', 'nguon'].map((p) => h('i', { class: `canh ${p}${phim.includes(p) ? ' chi' : ''}` })), Object.entries({ ai: ['Menu', 28.1], giam: ['Giảm', 63.2], nguon: ['Nguồn', 81] }).filter(([p]) => phim.includes(p)).map(([, [t, y]]) => h('span', { class: 'nhan', style: `top:calc(${y}*var(--m))` }, t)));
const VE = {
  nap({ co, m, ban, nut }) {
    const x = dangChon(), duoc = duocNap(x), [tieu, cau] = noiMay(), k = x && ketLuan(x);
    const [chu, viec, vi] = ban ? ['Đang làm…', null, ''] : !x ? ['Chọn firmware', doiBan, ''] : x.dangKiem ? ['Đang kiểm thử…', null, 'Kiểm thử xong mới nạp được.'] : !duoc ? (x.chan || x.ket === 'hong' ? ['Chọn bản khác', doiBan, 'Bản này không được phép nạp vào máy thật.'] : ['Kiểm thử bản này', () => kiemRoiXem(x.id), 'Phải qua kiểm thử trên máy ảo rồi mới nạp vào máy thật.'])
      : !co ? ['Nạp vào máy', null, 'Cắm máy vào để nạp.'] : !m ? ['Đọc máy', docRoiNap, 'Xem trong máy có gì trước khi ghi. Màn hình đứng im một lúc rồi máy tự khởi động lại.'] : !m.sao_luu ? ['Sao lưu trước', () => hoiSao(docRoiNap), 'Phải có bản sao lưu của chính máy này mới nạp được, để lúc nào cũng quay về được.'] : !m.ngan ? ['Nạp vào máy', docRoiNap, 'Ứng dụng đọc máy trước, rồi hỏi lại bạn một lần nữa mới ghi.'] : ['Nạp vào máy', hoiNap, 'Sẽ hỏi lại một lần trước khi ghi.'];
    return [h('div', { class: 'dau' }, h('div', {}, h('h1', {}, 'Nạp firmware'), h('p', { class: 'mo' }, 'Đưa một bản đã kiểm thử vào máy thật.'))), theViec(),
      tomViec('Firmware', x ? [`${x.ten}${x.phienBan && !x.ten.includes(x.phienBan) ? ` (${x.phienBan})` : ''}: `, h('span', { class: k[0] }, k[1].toLowerCase())] : 'Chưa chọn.', h('button', { disabled: ban, onclick: doiBan }, 'Đổi bản')),
      tomViec(tieu, cau, co && m && h('button', { onclick: () => ngan ? dongNgan() : moNgan('chitietmay') }, 'Chi tiết'), !co && may.loiCong === 'khong_tra_loi' && h('button', { onclick: () => hienHop(h('h2', {}, 'Máy không trả lời'), h('p', { class: 'mo' }, 'Nếu đó là máy đọc sách, thử lần lượt:'), h('ol', {}, XU_LY.map((t) => h('li', {}, t))), h('div', { class: 'hang' }, nutDong())) }, 'Xem cách xử lý')),
      tomViec('Bản sao lưu', m?.nho ? `Có, ${lucSao(m.nho.ten)}.` : m?.sao_luu ? 'Có, còn nguyên vẹn.' : m ? h('span', { class: 'luu_y' }, 'Chưa có của máy này.') : co ? 'Đọc máy xong mới biết.' : 'Cắm máy vào để xem.'),
      h('div', { class: 'chot' }, h('button', { class: 'chinh to', disabled: !viec, onclick: viec }, chu), h('p', { class: 'mo' }, vi))];
  },
  sao({ m, ban, nut }) {
    const ds = kho.filter((x) => x.loai === 'sao_luu'), [tieu, cau] = noiMay();
    return [h('div', { class: 'dau' }, h('div', {}, h('h1', {}, 'Sao lưu và khôi phục'), h('p', { class: 'mo' }, 'Bản sao lưu là toàn bộ 16 MB trong máy. Khôi phục là máy trở lại đúng như lúc đó.')), nut('Sao lưu máy', m?.sao_luu && ds.length ? '' : 'chinh', () => hoiSao())), theViec(), h('p', { class: 'mo' }, `${tieu}. ${cau}`),
      ds.length > 0 && h('div', { class: 'nhom' }, `${ds.length} bản sao lưu`), ds.map((x) => h('div', { class: 'viec' }, h('div', {}, h('h3', { style: 'margin:0' }, x.ten.replace(/^Sao lưu /, '')), h('p', { class: 'mo nho' }, x.chan ? h('span', { class: 'hong' }, 'Tệp hỏng, không dùng được') : [ten(x), x.phienBan].filter(Boolean).join(' '), m?.nho?.id === x.id && ', của máy đang cắm')), h('div', { class: 'hang' }, !x.chan && h('button', { onclick: () => { chonBan(x.id); mo('ao'); batAo(x.id); } }, 'Chạy trên máy ảo'), !x.chan && nut('Khôi phục', '', () => hoiKhoiPhuc(x))))),
      !ds.length && h('p', { class: 'viec luu_y' }, 'Chưa có bản nào. Sao lưu ngay khi máy còn chạy tốt.'),
      h('div', { class: 'hang', style: 'margin-top:14px' }, h('button', { onclick: thu(() => gui('/api/may/mo-sao')) }, 'Mở thư mục'), h('span', { class: 'mo nho' }, 'Tệp có thể chứa mật khẩu Wi-Fi, đừng gửi cho người khác.'))];
  },
  cuu({ co, nut }) {
    const sao = kho.filter((y) => y.loai === 'sao_luu' && !y.chan), s = sao.find((y) => y.id === banSao) ?? sao.find((y) => y.id === may.may?.nho?.id) ?? sao[0];
    const buoc = (n, t, y, ...nu) => h('div', { class: 'viec buoc' }, h('b', { class: 'so_buoc' }, n), h('div', {}, h('h2', {}, t), [y].flat().map((q) => h('p', { class: 'mo' }, q))), h('div', { class: 'hang' }, nu));
    return [h('div', { class: 'dau' }, h('div', {}, h('h1', {}, 'Cứu máy'), h('p', { class: 'mo' }, 'Dùng khi máy không lên, đứng hình hoặc cứ khởi động lại. Làm từ trên xuống, máy lên thì dừng. Thẻ nhớ không bị đụng tới.'))), theViec(),
      h('div', { class: 'viec buoc cohinh' }, h('b', { class: 'so_buoc' }, 1), h('div', {}, h('h2', {}, 'Về bản trước ngay trên máy'), h('p', { class: 'mo' }, 'Tắt máy. Giữ phím Giảm rồi bật máy, giữ tiếp 3 giây. Không cần cáp.')), hinhMay('giam', 'nguon')),
      h('div', { class: 'viec buoc cohinh' + (co ? ' dat_o' : '') }, h('b', { class: 'so_buoc' }, 2), h('div', {}, h('h2', {}, 'Nối với máy tính'), co ? h('p', { class: 'dat' }, `Đã thấy máy ở cổng ${may.cong[0]}. Làm tiếp bước dưới.`) : [h('p', { class: may.loiCong ? 'luu_y' : 'mo' }, may.loiCong === 'o_dia' ? 'Máy đang ở chế độ ổ đĩa. Thoát chế độ này trên máy rồi cắm lại.' : 'Cắm cáp. Vẫn chưa thấy máy thì đưa máy vào chế độ nạp:'), may.loiCong !== 'o_dia' && h('ol', { class: 'mo' }, ['Giữ phím Nguồn 8 giây cho máy tắt hẳn.', 'Giữ phím Menu, bấm phím Nguồn khoảng 2 giây, rồi thả cả hai.', 'Màn hình không đổi gì là đúng. Chờ vài giây, dòng này sẽ báo đã thấy máy.'].map((t) => h('li', {}, t)))]), !co && hinhMay('ai', 'nguon')),
      buoc(3, 'Khởi động lại', 'Đưa máy ra khỏi chế độ nạp. Không ghi gì.', nut('Khởi động lại', '', () => lamMay('chay-lai'))),
      buoc(4, 'Về bản trước', 'Kiểm bản ở ngăn kia còn nguyên rồi cho máy chạy bản đó. Cài đặt không đổi.', nut('Về bản trước', co ? 'chinh' : '', () => hoi('Về bản trước?', ['Máy sẽ khởi động bằng bản firmware ở ngăn kia. Bản đang có vẫn nằm trong máy.', DUNG], 'Về bản trước', () => lamMay('ve-truoc')))),
      buoc(5, 'Khôi phục bản sao lưu', s ? `Trả máy về đúng như ${lucSao(s.ten)}.` : 'Chưa có bản sao lưu nào.', sao.length > 1 && h('button', { onclick: () => chonTrong('Chọn bản sao lưu', 'Chỉ nhận bản sao lưu của chính máy đang cắm.', sao, (y) => { banSao = y.id; veMay(true); }) }, 'Đổi bản'), s && nut('Khôi phục', '', () => hoiKhoiPhuc(s)))];
  },
};
const doiBan = () => chonTrong('Chọn firmware để nạp', 'Chỉ hiện những bản đã kiểm thử và không có mục hỏng.', kho.filter((y) => duocNap(y) && y.loai !== 'sao_luu'), (y) => { chonBan(y.id); veMay(true); });
async function veMay(ep) {
  const dau = JSON.stringify([may, chon, tab]); if (!ep && dau === veCu) return; const t = tab; veCu = dau; if (!may.viec || may.viec.xong) try { kho = await goi('/api/thu-vien'); nhoBan(); } catch { return; }      // vừa sao lưu xong thì phải thấy bản mới
  if (t !== tab || !VE[t]) return;
  const v = may.viec, ban = !!v && !v.xong, co = may.cong?.length > 0, m = co ? may.may : null, nut = (c1, c, f, tat) => h('button', { class: c, onclick: f, disabled: tat || ban || !co }, c1), chay = m?.ngan?.find((n) => n.dang_chon);
  thay(t + 'ct', may.gia && h('p', { class: 'luu_y' }, 'Đang dùng máy giả để thử, không đụng tới máy thật.'), VE[t]({ co, m, ban, nut }));
  thay('mayngan',
    h('section', {}, h('dl', {}, co && dong('Cổng', may.cong[0]), m && dong('Mã máy', m.may), dong('Đang chạy', chay?.du_an ? `${tenFw(chay.du_an, chay.phien_ban)} ${chay.phien_ban}` : 'chưa đọc'), m?.ngan?.filter((n) => !n.dang_chon && n.phien_ban).map((n) => dong('Ngăn kia', `${tenFw(n.du_an, n.phien_ban)} ${n.phien_ban}`)), m?.nho && [dong('Bản sao lưu', m.nho.ten.replace(/^Sao lưu /, '')), dong('Lúc đó chạy', `${tenFw(m.nho.duAn, m.nho.phienBan)} ${m.nho.phienBan}`)])),
    h('section', {}, nut(chay ? 'Đọc lại' : 'Đọc firmware đang chạy', '', () => lamMay('do')), h('p', { class: 'mo nho', style: 'margin:8px 0 0' }, 'Khi đọc, màn hình đứng im một lúc rồi máy tự khởi động lại.')),
    v?.dong.length > 0 && h('section', {}, h('h3', {}, `Nhật ký: ${v.ten.toLowerCase()}`), h('pre', {}, v.dong.slice(-60).join('\n'))));
}
setInterval(hoiMay, 1500);

// ---------------------------------------------------------------- chạy kiểm thử: mỗi phép thử một luồng phụ, máy chủ quyết định chạy mấy phép cùng lúc
let theMauP = null, dangLay = false; const buf = async (d) => { const r = await fetch(d); if (!r.ok) throw new Error((await r.json().catch(() => ({}))).loi ?? 'Không đọc được tệp'); return r.arrayBuffer(); };
const theMau = () => theMauP ??= buf('/api/the-chip?mau=1').catch((e) => { theMauP = null; throw e; });
async function chayPhep({ id, ma }) {
  const nop = (phan, b) => fetch('/api/kiem/nop?' + new URLSearchParams({ id, ma, phan }), { method: 'POST', headers: { 'x-xuong': MA }, body: b }), cho = []; let w, kq = '';
  try {
    const [flash, the] = await Promise.all([buf('/api/flash?id=' + id), theMau()]);
    kq = await new Promise((ok) => {
      const hen = setTimeout(() => ok(''), 240000), het = (s) => { clearTimeout(hen); ok(s); }; w = new Worker('/tho_kiem.js', { type: 'module' });
      w.onerror = (e) => { console.error(ma, e.message); het(''); };
      w.onmessage = ({ data: d }) => { if (d.phan === 'kq') het(d.b); else if (d.phan === 'loi') { console.error(ma, d.b); het(''); } else if (d.phan === 'png' || d.phan === 'log') cho.push(nop(d.phan, d.b)); };
      w.postMessage({ flash, the, ma }, [flash]);
    });
    await Promise.allSettled(cho);
  } catch (e) { console.error(ma, e); } finally { w?.terminate(); await nop('kq', kq).catch(() => {}); if (tab === 'fw') taiKho(); layViec(); }
}
async function layViec() { if (dangLay) return; dangLay = true; try { for (;;) { const v = await gui('/api/kiem/lay'); if (!v.id) break; chayPhep(v); } } catch { /* máy chủ đang bận, lần sau hỏi lại */ } dangLay = false; }
setInterval(layViec, 1500);

// ---------------------------------------------------------------- chuẩn thiết kế
const veChuan = thu(async () => { if ($('chuanct').childNodes.length) return; const c = await goi('/api/chuan'); thay('chuanct', c.bang.map((b) => h('div', { class: 'dong' }, h('button', { class: 'muc', onclick: () => hienHop(h('h2', {}, b.ten), b.y && h('p', { class: 'mo' }, b.y), h('table', {}, h('thead', {}, h('tr', {}, b.cot.map((t) => h('th', {}, t)))), h('tbody', {}, b.dong.map((d) => h('tr', {}, d.map((t) => h('td', { class: { 'Được': 'dat', 'Sát trần': 'luu_y', 'Không': 'hong' }[t] }, t)))))), b.cot.includes('Nguồn') && h('p', { class: 'mo nho', style: 'margin:14px 0 0' }, c.dan.slice(c.dan.indexOf('Cột Nguồn'))), h('div', { class: 'hang' }, nutDong())) }, h('div', {}, h('b', {}, b.ten), h('small', {}, `${b.dong[0][0]}: ${b.dong[0][1]}`)), h('em', { class: 'mo' }, 'Xem bảng'))))); });

// ---------------------------------------------------------------- máy ảo
const c = $('c'), x2 = c.getContext('2d'), dem = new OffscreenCanvas(684, 1216), dx2 = dem.getContext('2d'), im = dx2.createImageData(684, 1216), goc = document.documentElement.style; let v = -1, den = 0, am = .5, anh = null, mau = null, tat = false, bat = false;
/* Kiểu "Đúng chip" chạy ngay trong một luồng phụ của trang; kiểu "Nhanh" do máy chủ giữ. Cả hai trả lời cùng một bộ câu hỏi. */
let tho = null, thoSo = 0; const thoCho = new Map();
const hoiAo = async (duong, than) => {
  if (tho) return new Promise((ok) => { const so = ++thoSo; thoCho.set(so, ok); tho.postMessage({ so, duong, than }); });
  const r = await fetch('/ao' + duong, than === undefined ? {} : { method: 'POST', headers: { 'x-xuong': MA }, body: than }); return { ma: r.status, ban: r.headers.get('x-ban'), b: r.status === 200 ? new Uint8Array(await r.arrayBuffer()) : null };
};
const chuCua = (b) => typeof b === 'string' ? b : new TextDecoder().decode(b);
async function batTho(id) {
  const [flash, the] = await Promise.all([buf('/api/flash?id=' + id), buf('/api/the-chip')]), w = new Worker('/tho_ao.js', { type: 'module' });
  await new Promise((ok, hong) => { w.onerror = (e) => { w.terminate(); hong(new Error(`Máy ảo không chạy được: ${e.message ?? 'lỗi khi mở'}`)); }; w.onmessage = ({ data: d }) => { if (d.san) ok(); else if (d.loi) { w.terminate(); hong(new Error(d.loi)); } }; w.postMessage({ mo: true, flash, the }, [flash, the]); });
  w.onmessage = ({ data: d }) => { const f = thoCho.get(d.so); thoCho.delete(d.so); f?.({ ma: d.ma, ban: d.dau?.['x-ban'], b: d.b, the: d.the }); }; w.onerror = (e) => { console.error(e.message); boTho(); bao('Máy ảo vừa dừng vì lỗi, bấm Bật để chạy lại'); }; tho = w;
}
function boTho() { tho?.terminate(); tho = null; for (const f of thoCho.values()) f({ ma: 409 }); thoCho.clear(); }
/** Tắt êm: lấy lại ảnh thẻ để lần sau còn nguyên những gì firmware đã ghi. */
async function tatTho() { if (!tho) return; const r = await Promise.race([hoiAo('/dung', ''), new Promise((q) => setTimeout(q, 4000))]); boTho(); if (r?.the) await fetch('/api/ao/cat-the', { method: 'POST', headers: { 'x-xuong': MA }, body: r.the }); }
window.truocKhiDong = async () => { bat = false; await tatTho().catch(() => {}); await gui('/api/ao/tat').catch(() => {}); };
const lenh = (o) => { if (bat) hoiAo('/lenh', JSON.stringify(o)).catch(() => {}); };
// Đèn nền: ấm thì ngả vàng, lạnh thì ngả xanh; trần 10% mỗi dây là sáng nhất.
function ve() { const s0 = mau ?? anh; if (!s0) return; const d = im.data, r = 1 + den * .05, b = 1 - den * (am * .24 - .04), g = 1 - den * am * .07; for (let i = 0, k = 0; i < s0.length; i++, k += 4) { const s = s0[i]; d[k] = s * r; d[k + 1] = s * g; d[k + 2] = s * b; d[k + 3] = 255; }
  // Thu nhỏ bằng bộ lọc tốt ngay trên canvas: để CSS tự thu thì nền chấm của giấy điện tử thành vân sóng.
  dx2.putImageData(im, 0, 0); const w = Math.max(1, Math.round(c.clientWidth * devicePixelRatio)), h2 = Math.max(1, Math.round(c.clientHeight * devicePixelRatio)); if (c.width !== w || c.height !== h2) { c.width = w; c.height = h2; } x2.imageSmoothingQuality = 'high'; x2.drawImage(dem, 0, 0, w, h2); }
let kieuAo = localStorage.kieuao === 'chip' ? 'chip' : 'nhanh';
/** Chỉ firmware của mình có simulator nên mới có hai cách chạy; firmware khác luôn chạy đúng chip. */
function veKieu() { const x = kho.find((y) => y.id === $('aochon').value), k = bat && may.ao ? may.ao.kieu : x?.nhanh ? kieuAo : 'chip'; document.body.dataset.kieu = k; $('kieuao').hidden = !x?.nhanh; for (const b of document.querySelectorAll('#kieuao button')) b.setAttribute('aria-pressed', b.dataset.v === k); }
function chonAo() { const id = may.ao?.id ?? chon; thay('aochon', ...kho.filter((y) => !y.chan).map((y) => h('option', { value: y.id, selected: y.id === id }, laBanTot(y) ? `${hoTen(y.duAn, y.phienBan)} (${y.ten})` : `${NHOM[y.loai]}: ${y.ten}`))); veKieu(); }
const batAo = thu(async (id) => { if (!id) return; bat = false; $('tb').textContent = 'Đang bật…'; $('tb').className = 'mo'; let k; try { await tatTho(); k = await gui('/api/ao/mo', { id, kieu: kieuAo }); if (k.kieu === 'chip') await batTho(id); } catch (e) { $('tb').textContent = 'Không bật được'; if (k) { may.ao = null; await gui('/api/ao/tat').catch(() => {}); } throw e; } may.ao = { id, ten: k.ten, kieu: k.kieu }; chon = localStorage.chon = id; v = -1; bat = true; tat = false; boMau(); $('aochon').value = id; veKieu(); $('pin').onchange(); });
for (const b of document.querySelectorAll('#kieuao button')) b.onclick = () => { if (b.getAttribute('aria-pressed') === 'true') return; kieuAo = localStorage.kieuao = b.dataset.v; if (bat) batAo($('aochon').value); else veKieu(); };
$('mothe').onclick = thu(() => gui('/api/ao/mo-the'));
$('aomo').onclick = () => batAo($('aochon').value); $('aochon').onchange = () => { if (bat) batAo($('aochon').value); else veKieu(); }; $('aotat').onclick = thu(async () => { bat = false; await tatTho(); await gui('/api/ao/tat'); may.ao = null; veKieu(); $('tb').textContent = 'Đã tắt'; $('tb').className = 'mo'; thay('tt', h('p', { class: 'mo' }, 'Bật máy ảo để xem số liệu.')); }); $('themoi').onclick = () => hoi('Làm mới thẻ nhớ ảo?', 'Thẻ trở về bộ sách thử ban đầu. Cài đặt firmware đã lưu trên thẻ sẽ mất. Máy ảo sẽ tắt.', 'Làm mới', thu(async () => { bat = false; boTho(); await gui('/api/ao/the-moi'); may.ao = null; $('tb').textContent = 'Thẻ đã mới, bấm Bật để chạy'; }));
(async () => { for (;;) { if (!bat || tab !== 'ao') { await new Promise((r) => setTimeout(r, 200)); continue; } try { const r = await hoiAo('/anh?v=' + v); if (r.ma === 200) { v = r.ban; anh = r.b; if (!mau) ve(); } else if (r.ma !== 204) await new Promise((q) => setTimeout(q, 500)); } catch { await new Promise((r) => setTimeout(r, 1000)); } } })();
/* Tiếng loa của máy ảo: 16 kHz hai kênh, ghép các khúc nối đuôi nhau. Trình duyệt chỉ cho kêu sau lần bấm đầu tiên. */
let loa = null, tiengToi = 0, coTieng = localStorage.tieng !== '0'; const veTieng = () => { $('tieng').setAttribute('aria-pressed', coTieng); $('tieng').textContent = coTieng ? 'Tiếng loa: bật' : 'Tiếng loa: tắt'; };
$('tieng').onclick = () => { coTieng = !coTieng; localStorage.tieng = coTieng ? 1 : 0; if (!coTieng) loa?.suspend(); else loa?.resume(); veTieng(); }; veTieng();
for (const k of ['pointerdown', 'keydown']) addEventListener(k, () => { loa ??= new AudioContext({ latencyHint: 'playback' }); if (coTieng && loa.state === 'suspended') loa.resume(); }, true);
function phatTieng(b) { const m = new Int16Array(b, 0, b.byteLength >> 1), n = m.length >> 1; if (!n) return; const a = loa.createBuffer(2, n, 16000); for (let k = 0; k < 2; k++) { const d = a.getChannelData(k); for (let i = 0; i < n; i++) d[i] = m[i * 2 + k] / 32768; } const s = loa.createBufferSource(); s.buffer = a; s.connect(loa.destination); if (tiengToi < loa.currentTime + .03) tiengToi = loa.currentTime + .15; s.start(tiengToi); tiengToi += n / 16000; window.daPhat = (window.daPhat || 0) + n; }
(async () => { let tu = -1; for (;;) { if (!bat || !coTieng || loa?.state !== 'running' || document.body.dataset.kieu !== 'nhanh') { tu = -1; await new Promise((r) => setTimeout(r, 250)); continue; } try { const r = await fetch('/ao/tieng?tu=' + tu); if (r.status === 200) { const den = +r.headers.get('x-ban'), b = await r.arrayBuffer(); if (den < tu) tu = -1; else { tu = den; phatTieng(b); } } else if (r.status !== 204) { tu = -1; await new Promise((q) => setTimeout(q, 500)); } } catch { tu = -1; await new Promise((r) => setTimeout(r, 1000)); } } })();
setInterval(async () => {
  $('goiy').hidden = bat || !!anh || !!mau; $('aomo').hidden = bat; $('aotat').hidden = !bat; if (tab !== 'ao') return; if (!bat) { if (may.ao?.kieu === 'nhanh' && $('tb').textContent !== 'Đang bật…') { bat = true; v = -1; veKieu(); } return; }
  try {
    const r = await hoiAo('/trang-thai'); if (r.ma !== 200) { if (r.ma === 409) { bat = false; $('tb').textContent = 'Máy ảo đã tắt'; } return; } const t = JSON.parse(chuCua(r.b));
    $('tb').textContent = t.tat ? 'Máy đang tắt, bấm phím Nguồn để bật' : 'Đang chạy'; $('tb').className = t.tat ? 'luu_y' : 'dat'; tat = t.tat;
    const l = t.den[6] || 0, w = t.den[7] || 0, d2 = t.tat ? 0 : Math.min(1, Math.max(l, w) * 10), a2 = l + w ? w / (l + w) : .5; if (d2 !== den || a2 !== am) { den = d2; am = a2; ve(); } $('may_ve').classList.toggle('rung', !!t.rung && !t.tat);
const so1 = (n) => n.toFixed(1).replace('.', ',');
    thay('tt', t.tat && h('p', { class: 'luu_y' }, `${t.thongBao}.`), h('dl', {}, dong('Đã chạy', `${so1(t.giay)} giây${t.nhanh ? '' : ' ảo'}`), dong('Tốc độ', t.nhanh ? 'theo máy tính, không phải máy thật' : `${Math.round(t.tocDo * 100)}% máy thật`), dong('Đèn lạnh', so1(l * 100) + '%'), dong('Đèn ấm', so1(w * 100) + '%'), !t.nhanh && [dong('Tấm nền', t.dienMan ? 'đang có điện' : 'nghỉ'), dong('Mạch loa', t.loa ? 'đang bật' : 'tắt')], t.khoiDongLai ? dong('Tự khởi động lại', `${t.khoiDongLai} lần`) : null));
    if (!t.nhanh) thay('lt', ...t.luot.reverse().map((q) => h('tr', {}, [(q.luc_ms / 1000).toFixed(1), q.khung, q.ms].map((s) => h('td', {}, s))))); $('cb').textContent = t.canhBao.join('; '); const p = $('log'); if (p.textContent !== t.log) { p.textContent = t.log; p.scrollTop = p.scrollHeight; }
  } catch { /* máy chủ đang bận */ }
}, 300);
/* Xem ảnh thiết kế: đưa về khổ màn, 16 mức xám */
const xemMau = thu(async (f) => { if (!f) return; const b = await createImageBitmap(f), o = new OffscreenCanvas(684, 1216), g = o.getContext('2d'), k = Math.min(684 / b.width, 1216 / b.height); g.fillStyle = '#fff'; g.fillRect(0, 0, 684, 1216); g.imageSmoothingQuality = 'high'; g.drawImage(b, (684 - b.width * k) / 2, (1216 - b.height * k) / 2, b.width * k, b.height * k); const d = g.getImageData(0, 0, 684, 1216).data; mau = new Uint8Array(684 * 1216); for (let i = 0; i < mau.length; i++) mau[i] = 30 + 205 / 15 * Math.round((d[i * 4] * .299 + d[i * 4 + 1] * .587 + d[i * 4 + 2] * .114) / 17); ve(); $('bomau').hidden = false; if (b.width * 1216 !== b.height * 684) bao(`Ảnh ${b.width} × ${b.height} không đúng tỉ lệ màn, đã thu vừa`); });
function boMau() { mau = null; $('bomau').hidden = true; if (anh) ve(); } $('mau').onchange = (e) => { xemMau(e.target.files[0]); e.target.value = ''; }; $('bomau').onclick = boMau;
/* Cảm ứng: tối đa hai ngón như FT6336U */
const ngon = [...document.querySelectorAll('.ngon')], W = 684, H = 1216, kep = (a, m) => Math.max(0, Math.min(m, Math.round(a)));
const toa = (e) => { const r = c.getBoundingClientRect(); return { x: kep((e.clientX - r.left) / r.width * W, W - 1), y: kep((e.clientY - r.top) / r.height * H, H - 1) }; };
const dangCham = new Map(); let kieu = '', dau = null, moi = 0;
function diem() { const p = [...dangCham.values()].slice(0, 2); if (p.length === 1 && kieu === 'chum') p.push({ x: W - 1 - p[0].x, y: H - 1 - p[0].y }); if (p.length === 1 && kieu === 'doi') p.push({ x: kep(p[0].x + 190, W - 1), y: p[0].y }); return p; }
function guiCham(ep) { const t = performance.now(); if (!ep && t - moi < 15) return; moi = t; const p = diem(), r = c.offsetWidth / W; lenh({ lenh: 'cham', diem: p }); ngon.forEach((n, i) => { n.style.display = p[i] ? 'block' : 'none'; if (p[i]) { n.style.left = p[i].x * r + 'px'; n.style.top = p[i].y * r + 'px'; } }); }
c.onpointerdown = (e) => { e.preventDefault(); document.activeElement?.blur(); if (khoanh) return batVung(e); c.setPointerCapture(e.pointerId); if (!dangCham.size) kieu = e.ctrlKey ? 'chum' : e.shiftKey ? 'doi' : ''; dangCham.set(e.pointerId, toa(e)); dau ??= { ...toa(e), t: performance.now() }; guiCham(true); };
c.onpointermove = (e) => { doc(e); if (keoVung) return keoTiep(e); if (dangCham.has(e.pointerId)) { dangCham.set(e.pointerId, toa(e)); guiCham(); } };
c.onpointerleave = () => doc(null); c.onpointerup = c.onpointercancel = (e) => { if (keoVung) return xongVung(e); if (!dangCham.has(e.pointerId)) return; const b = toa(e); dangCham.set(e.pointerId, b); guiCham(true); dangCham.delete(e.pointerId); guiCham(true); if (!dangCham.size) { const dx = b.x - dau.x, dy = b.y - dau.y, ms = Math.round(performance.now() - dau.t), xa = Math.hypot(dx, dy); $('cu').textContent = `Vừa rồi: ${kieu === 'chum' ? 'chụm hoặc mở hai ngón' : kieu === 'doi' ? 'kéo hai ngón' : xa > 40 ? 'vuốt ' + (Math.abs(dx) > Math.abs(dy) ? dx > 0 ? 'sang phải' : 'sang trái' : dy > 0 ? 'xuống' : 'lên') : ms > 500 ? 'giữ' : 'chạm'} từ (${dau.x}, ${dau.y}) tới (${b.x}, ${b.y}), ${ms} ms`; dau = null; } };
c.oncontextmenu = (e) => e.preventDefault();
const xuong = (b) => { if (b.classList.contains('bam')) return; b.classList.add('bam'); if (b.dataset.cham) { const [X, Y] = b.dataset.cham.split(',').map(Number); lenh({ lenh: 'cham', diem: [{ x: X, y: Y }] }); } else if (tat && b.dataset.phim === 'nguon') lenh({ lenh: 'bat' }); else lenh({ lenh: 'phim', ten: b.dataset.phim, bat: true }); };
const len = (b) => { if (!b.classList.contains('bam')) return; b.classList.remove('bam'); lenh(b.dataset.cham ? { lenh: 'cham', diem: [] } : { lenh: 'phim', ten: b.dataset.phim, bat: false }); };
for (const b of document.querySelectorAll('[data-cham],[data-phim]')) { b.onpointerdown = (e) => { b.setPointerCapture(e.pointerId); xuong(b); }; b.onpointerup = b.onpointercancel = () => len(b); }
const PHIM = { h: '.home', pageup: '.truoc', pagedown: '.sau', enter: '.ai', arrowup: '.tang', arrowdown: '.giam', p: '.nguon' }, timPhim = (e) => tab !== 'ao' || $('hop').open || e.target.closest?.('input,select') || (e.key === 'Enter' && e.target.closest?.('button,summary,[role=separator]')) ? null : document.querySelector(PHIM[e.key.toLowerCase()] || '#khong');
addEventListener('keydown', (e) => { const b = !e.ctrlKey && !e.altKey && !e.metaKey && timPhim(e); if (b) { e.preventDefault(); if (!e.repeat) xuong(b); } }); addEventListener('keyup', (e) => { const b = timPhim(e); if (b) len(b); }); addEventListener('blur', () => document.querySelectorAll('.bam').forEach(len));
let coThat = false; const doan = (e) => e.style.setProperty('--p', (e.value - e.min) / (e.max - e.min) * 100 + '%');
/** Nền chấm của giấy điện tử lặp mỗi 4 điểm: thu nhỏ theo bội của 1/4 thì chấm đều, tỉ lệ lẻ thì thành vân loang. */
const khit = (m) => { for (const k of [4, 3, 2]) { const r = 171 * k / (58.5 * devicePixelRatio); if (r <= m && r >= m * .82) return r; } return m; };
const co = () => { const s = $('san'), vua = Math.min((s.clientHeight - 42) / 130, (s.clientWidth - 100) / 73); goc.setProperty('--m', (coThat ? 96 / 25.4 * $('tl').value / 100 : khit(Math.max(3, Math.min(9, vua)))) + 'px'); $('vua').setAttribute('aria-pressed', !coThat); $('that').setAttribute('aria-pressed', coThat); $('chinhco').hidden = !coThat; doan($('tl')); ve(); veLuoi(); };
$('tl').value = localStorage.tl || 100; $('vua').onclick = () => { coThat = false; co(); }; $('that').onclick = () => { coThat = true; co(); }; $('tl').oninput = () => { localStorage.tl = $('tl').value; coThat = true; co(); };

// ---------------------------------------------------------------- thước: lưới, tọa độ, khoanh vùng, tầm ngón cái
const MM = 58.5 / W, BUOC = { pt: [[5, '5%'], [10, '10%'], [12.5, '12,5%'], [25, '25%']], px: [[38, '38 điểm (18 × 32 ô vuông)'], [76, '76 điểm (9 × 16 ô vuông, vừa khít)'], [50, '50 điểm'], [100, '100 điểm']] }, so2 = (n, k = 1) => String(+n.toFixed(k)).replace('.', ',');
let luoi = { kieu: 'tat', pt: 10, px: 76 }, vung = [], khoanh = false, keoVung = null, tam = 'tat';
try { const t = JSON.parse(localStorage.thuoc); if (['tat', 'pt', 'px'].includes(t.luoi.kieu)) luoi = t.luoi; if (Array.isArray(t.vung)) vung = t.vung; } catch { /* chưa có hoặc hỏng: dùng mặc định */ }
const nhoThuoc = () => { localStorage.thuoc = JSON.stringify({ luoi, vung }); }, buocXY = () => luoi.kieu === 'px' ? [luoi.px, luoi.px] : [W * luoi.pt / 100, H * luoi.pt / 100];
/** Vẽ lưới, số ở viền và các vùng đã khoanh. s: số điểm vẽ cho một điểm màn; le: bề rộng viền ghi số. Dùng chung cho màn hình và ảnh chép ra. */
function veThuoc(g, s, le, chu) {
  g.save(); g.translate(le, le); g.font = `600 ${chu}px 'JetBrains Mono',Consolas,monospace`; g.textBaseline = 'middle';
  if (luoi.kieu !== 'tat') {
    const [bx, by] = buocXY(), hai = (v) => { for (const [m, r] of [['rgba(255,255,255,.55)', 3], ['rgba(11,127,194,.8)', 1]]) { g.strokeStyle = m; g.lineWidth = r * Math.max(1, chu / 11); g.beginPath(); v(); g.stroke(); } };
    hai(() => { for (let x = 0; x < W + .5; x += bx) { g.moveTo(x * s, 0); g.lineTo(x * s, H * s); } for (let y = 0; y < H + .5; y += by) { g.moveTo(0, y * s); g.lineTo(W * s, y * s); } });
    g.fillStyle = '#0a3a5c'; const ghi = (max, b, ve) => { const can = ve === ngang ? g.measureText('0000').width : chu * 1.3, k = Math.ceil(can / (b * s)); let cuoi = -1e9; for (let i = 0; i * b < max + .5; i += k) { cuoi = i * b; ve(cuoi, luoi.kieu === 'px' ? String(Math.round(cuoi)) : so2(cuoi / max * 100)); } if (max - cuoi > can / s) ve(max, luoi.kieu === 'px' ? String(max) : '100'); };
    const ngang = (x, t) => { g.textAlign = 'center'; g.fillText(t, x * s, -le / 2); }, doc2 = (y, t) => { g.textAlign = 'right'; g.fillText(t, -chu * .35, y * s); }; ghi(W, bx, ngang); ghi(H, by, doc2);
  }
  [...vung, ...(keoVung ? [keoVung] : [])].forEach((v, i) => { g.fillStyle = 'rgba(242,140,28,.16)'; g.fillRect(v.x * s, v.y * s, v.r * s, v.c * s); g.strokeStyle = '#d9600a'; g.lineWidth = 2 * Math.max(1, chu / 11); g.strokeRect(v.x * s, v.y * s, v.r * s, v.c * s); const t = String(i + 1), k = chu * 1.7; g.fillStyle = '#d9600a'; g.fillRect(v.x * s, v.y * s, k, k); g.fillStyle = '#fff'; g.textAlign = 'center'; g.fillText(t, v.x * s + k / 2, v.y * s + k / 2); });
  g.restore();
}
function veLuoi() { const e = $('luoi'), co2 = luoi.kieu !== 'tat' || vung.length > 0 || !!keoVung; e.classList.toggle('co', co2); if (!co2 || tab !== 'ao') return; const d = devicePixelRatio, w = Math.round(e.clientWidth * d), h2 = Math.round(e.clientHeight * d), s = c.clientWidth * d / W, le = (w - W * s) / 2; if (!w) return; e.width = w; e.height = h2; veThuoc(e.getContext('2d'), s, le, Math.min(11 * d, le / 2.7)); }
const chinhVi = (e) => { const r = c.getBoundingClientRect(); return [(e.clientX - r.left) / r.width * W, (e.clientY - r.top) / r.height * H]; };
const bat2 = (e) => { let [x, y] = chinhVi(e); if (luoi.kieu !== 'tat' && !e.altKey) { const [bx, by] = buocXY(); x = Math.round(x / bx) * bx; y = Math.round(y / by) * by; } return [kep(x, W), kep(y, H)]; };
function doc(e) { const t = $('toado'); t.hidden = !e || (luoi.kieu === 'tat' && !khoanh); if (t.hidden) return; const [x, y] = chinhVi(e); const hang = (k, v, m) => `${k} ${String(kep(v, m)).padStart(4)}  ${so2(trong(v / m * 100, 0, 100)).padStart(4)}%`; t.textContent = `${hang('x', x, W)}\n${hang('y', y, H)}` + (keoVung ? `\n${keoVung.r} × ${keoVung.c}` : ''); }
function batVung(e) { c.setPointerCapture(e.pointerId); const [x, y] = bat2(e); keoVung = { x0: x, y0: y, x, y, r: 0, c: 0 }; }
function keoTiep(e) { const [x, y] = bat2(e), k = keoVung; k.x = Math.min(x, k.x0); k.y = Math.min(y, k.y0); k.r = Math.abs(x - k.x0); k.c = Math.abs(y - k.y0); veLuoi(); }
function xongVung(e) { keoTiep(e); const { x, y, r, c: cao } = keoVung; keoVung = null; if (e.type === 'pointerup' && r >= 8 && cao >= 8) { vung.push({ ten: '', x, y, r, c: cao }); nhoThuoc(); veVung(); $('vungds').lastElementChild?.querySelector('input').focus(); } veLuoi(); }
/** Mô tả bằng chữ để dán cho AI: nói rõ gốc tọa độ, rồi từng vùng theo điểm ảnh, % và mm. */
const moTa = () => [`Màn dọc ${W} × ${H} điểm (58,5 × 104 mm). Gốc tọa độ ở góc trên bên trái, x sang phải, y xuống dưới.`, luoi.kieu !== 'tat' && `Lưới: mỗi ô ${luoi.kieu === 'px' ? `${luoi.px} × ${luoi.px} điểm` : `${so2(luoi.pt)}% bề ngang × ${so2(luoi.pt)}% bề cao`}.`, ...vung.map((v, i) => `${i + 1}. ${v.ten.trim() || `Vùng ${i + 1}`}: x ${v.x} đến ${v.x + v.r}, y ${v.y} đến ${v.y + v.c} (rộng ${v.r}, cao ${v.c} điểm); tức x ${so2(v.x / W * 100)}% đến ${so2((v.x + v.r) / W * 100)}%, y ${so2(v.y / H * 100)}% đến ${so2((v.y + v.c) / H * 100)}%; ${so2(v.r * MM)} × ${so2(v.c * MM)} mm.`)].filter(Boolean).join('\n');
function veVung() { thay('vungds', vung.map((v, i) => h('div', { class: 'vung' }, h('b', {}, i + 1), h('input', { value: v.ten, placeholder: 'Đặt tên, ví dụ: thanh tiêu đề', 'aria-label': `Tên vùng ${i + 1}`, oninput: (e) => { v.ten = e.target.value; nhoThuoc(); } }), h('button', { title: 'Bỏ vùng này', 'aria-label': `Bỏ vùng ${i + 1}`, onclick: () => { vung.splice(i, 1); nhoThuoc(); veVung(); veLuoi(); } }, '×'), h('small', { class: Math.min(v.r, v.c) < 105 ? 'luu_y' : '' }, `${v.r} × ${v.c} điểm, ${so2(v.r / W * 100)}% × ${so2(v.c / H * 100)}%${Math.min(v.r, v.c) < 105 ? '. Dưới 9 mm, nhỏ quá nếu là nút bấm' : ''}`)))); $('vungnut').hidden = !vung.length; }
const nhan = (nhom, v) => { for (const b of $(nhom).children) b.setAttribute('aria-pressed', b.dataset.v === v); };
function datLuoi(k) { luoi.kieu = k; nhoThuoc(); nhan('kieuluoi', k); $('dongbuoc').hidden = k === 'tat'; if (k !== 'tat') thay('buoc', BUOC[k].map(([v, t]) => h('option', { value: v, selected: v === luoi[k] }, t))); veLuoi(); }
function datTam(k) { tam = k; nhan('kieutam', k); $('ngoncai').classList.toggle('co', k !== 'tat'); $('ngoncai').style.setProperty('--goc', k === 'trai' ? '0%' : '100%'); }
for (const b of $('kieuluoi').children) b.onclick = () => datLuoi(b.dataset.v); for (const b of $('kieutam').children) b.onclick = () => datTam(b.dataset.v); $('buoc').onchange = (e) => { luoi[luoi.kieu] = +e.target.value; nhoThuoc(); veLuoi(); };
$('khoanh').onclick = () => { khoanh = !khoanh; $('khoanh').setAttribute('aria-pressed', khoanh); $('khoanh').textContent = khoanh ? 'Xong, trả lại cảm ứng' : 'Khoanh vùng trên màn'; $('may_ve').classList.toggle('khoanh', khoanh); if (khoanh && luoi.kieu === 'tat') datLuoi('pt'); doc(null); };
$('chepchu').onclick = thu(async () => { await navigator.clipboard.writeText(moTa()); bao(`Đã chép mô tả ${vung.length} vùng`); }); $('xoavung').onclick = () => { vung = []; nhoThuoc(); veVung(); veLuoi(); };
const anhThuoc = () => { const o = new OffscreenCanvas(W + 112, H + 112), g = o.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, o.width, o.height); if (mau ?? anh) g.drawImage(dem, 56, 56); g.strokeStyle = '#888'; g.strokeRect(55.5, 55.5, W + 1, H + 1); veThuoc(g, 1, 56, 18); return o.convertToBlob({ type: 'image/png' }); };
$('chepanh').onclick = thu(async () => { await navigator.clipboard.write([new ClipboardItem({ 'image/png': anhThuoc() })]); bao('Đã chép ảnh, dán được vào khung chat'); });
datLuoi(luoi.kieu); datTam('tat'); veVung();
for (const b of document.querySelectorAll('[data-hong]')) b.onclick = () => lenh({ lenh: 'hong', dc: +b.dataset.hong, bat: true }); $('rut').onclick = () => lenh({ lenh: 'rut' }); $('bat').onclick = () => lenh({ lenh: 'bat' });
$('pin').onchange = $('sac').onchange = () => { const p = +$('pin').value, u = $('sac').checked; doan($('pin')); $('pv').textContent = p + '%'; lenh({ lenh: 'pin', pin: { phanTram: p, mV: p ? 3300 + p * 8.8 | 0 : 3000, mA: u ? 450 : -60, sac: u && p < 100, usb: u } }); };

// ---------------------------------------------------------------- tệp thử: thả firmware hoặc công cụ .lua vào là cất lại rồi chạy ngay
let khoThu = { noi: '', lua: [], dau: '' }, thuCu = '', luaDang = null, dangThu = ''; let tuNap = localStorage.tunap !== '0';      // luaDang: công cụ đang mở trên máy ảo, để tệp đổi thì nạp lại
const taiThu = async () => {
  let t; try { t = await goi('/api/thu'); } catch { return; } const doiFw = khoThu.dau && t.dau !== khoThu.dau; khoThu = t;
  if (doiFw || !kho.length) { try { kho = await goi('/api/thu-vien'); nhoBan(); chonAo(); } catch { /* lần sau */ } }
  const x = luaDang && t.lua.find((y) => y.tep === luaDang.tep); if (x && x.luc !== luaDang.luc) { luaDang.luc = x.luc; if (tuNap && bat && !tat) { await chayLua(x.tep); bao(`${x.ten}: đã nạp lại bản vừa sửa`); } } veThu();
};
/** Mở công cụ trên máy ảo đang chạy; chưa bật thì bật bản mới nhất chạy nhanh được. */
const chayLua = thu(async (tep) => {
  if (!bat) { let id = $('aochon').value; if (!kho.find((y) => y.id === id)?.nhanh) id = kho.find((y) => y.nhanh)?.id; if (!id) throw new Error('Chưa có firmware nào chạy nhanh được trên máy ảo'); kieuAo = localStorage.kieuao = 'nhanh'; await batAo(id); if (!bat) return; }
  const x = khoThu.lua.find((y) => y.tep === tep), chip = !!tho; luaDang = { tep, luc: x?.luc };
  if (chip) { const id = may.ao.id; bat = false; await tatTho(); await gui('/api/thu/chay', { ten: tep, chip: 1 }); await batAo(id); } const k = chip ? { mo: false } : await gui('/api/thu/chay', { ten: tep });
  if (!k.mo) bao(`Đã chép ${x?.ten ?? tep} vào thẻ. Trên máy ảo, vào Công cụ để mở.`); veThu();
});
const kiemLua = thu(async (tep) => { dangThu = tep; veThu(); try { await gui('/api/thu/kiem', { ten: tep }); } finally { dangThu = ''; await taiThu(); } });
/** Nhận các tệp được thả hay chọn. Tệp cuối cùng là thứ được chạy ngay. */
const nhanThu = thu(async (ds) => {
  let cuoi = null; const la = ds.filter((f) => !/\.(bin|zip|lua)$/i.test(f.name)); if (la.length) bao(`${la[0].name}: chỉ nhận .bin, .zip và .lua`);
  for (const f of ds) if (!la.includes(f)) { bao(`Đang cất ${f.name}…`); cuoi = await gui('/api/them', { ten: f.name }, f); }
  if (!cuoi) return; await taiThu(); if (cuoi.lua) { bao(''); return chayLua(cuoi.lua); }
  kho = await goi('/api/thu-vien'); nhoBan(); chonAo(); const x = kho.find((y) => y.id === cuoi.id); if (x?.chan) { chonBan(x.id); mo('fw'); moNgan('chitiet'); return veCt(); } bao(''); luaDang = null; await batAo(cuoi.id); veThu();
});
/** Đưa công cụ vào máy thật. Thử hỏng thì nói trước, còn chép hay không là do người dùng. */
const vaoMay = (x) => { const lam = thu(async () => { const r = await gui('/api/thu/vao-may', { ten: x.tep }); hienHop(h('h2', {}, r.thay ? `Đã thay ${x.ten} trong máy` : `Đã chép ${x.ten} vào máy`), h('p', {}, `Công cụ nằm ở ${r.o}\\${r.noi}. Rút ổ an toàn, bấm Home trên máy rồi mở mục Công cụ là thấy.`), h('div', { class: 'hang' }, nutDong())); }); if (x.kiem?.ket === 'hong') hoi('Công cụ này đang có lỗi', `${x.kiem.y[0][1]} Vẫn chép vào máy?`, 'Vẫn chép', lam); else lam(); };
function veThu() {
  if (ngan !== 'tepthu') return; const fw = kho.filter((x) => x.loai === 'tai_ve'), dau = JSON.stringify([khoThu, fw, luaDang, dangThu, tuNap, bat, may.ao?.id]); if (dau === thuCu) return; thuCu = dau;
  $('noithu').textContent = khoThu.noi; $('noigoc').hidden = khoThu.macDinh; $('tunap').checked = tuNap;
  thay('luads', khoThu.lua.map((x) => { const k = x.kiem, cho = dangThu === x.tep; return h('div', { class: 'tepthu' + (bat && luaDang?.tep === x.tep ? ' dangmo' : '') }, h('div', {}, h('b', {}, x.ten), h('small', { class: 'mo' }, [x.phu, x.tep !== x.ten + '.lua' && x.tep].filter(Boolean).join(', '))), h('div', { class: 'hang' }, h('button', { onclick: () => chayLua(x.tep) }, 'Chạy'), h('button', { disabled: !!dangThu, title: 'Mở trong một máy ảo riêng, bấm ngẫu nhiên khoảng 30 giây để tìm lỗi', onclick: () => kiemLua(x.tep) }, cho ? 'Đang thử…' : 'Thử lỗi'), h('button', { title: 'Chép vào thẻ nhớ của máy thật', onclick: () => vaoMay(x) }, 'Chép vào máy'), h('button', { class: 'chu', title: 'Bỏ khỏi danh sách', 'aria-label': `Bỏ ${x.ten}`, onclick: () => hoi('Bỏ công cụ này?', `Tệp ${x.tep} chuyển vào thư mục _Delete của dự án, chưa xoá hẳn.`, 'Bỏ', thu(async () => { await gui('/api/thu/bo', { ten: x.tep }); if (luaDang?.tep === x.tep) luaDang = null; taiThu(); })) }, '×')),
    k && !cho && h('div', { class: 'rong' }, k.y.map((v) => h('p', { class: 'nho ' + v[0] }, v[1])))); }), !khoThu.lua.length && h('p', { class: 'mo nho' }, 'Chưa có công cụ nào.'));
  thay('fwds', fw.map((x) => h('div', { class: 'tepthu' + (bat && may.ao?.id === x.id ? ' dangmo' : '') }, h('div', {}, h('b', {}, x.ten), h('small', { class: x.chan ? 'hong' : 'mo' }, x.chan ? 'Không chạy được trên máy này' : [ten(x), x.phienBan].filter(Boolean).join(' '))), h('div', { class: 'hang' }, !x.chan && h('button', { onclick: () => { luaDang = null; batAo(x.id); } }, 'Chạy'), h('button', { onclick: () => { chonBan(x.id); mo('fw'); moNgan('chitiet'); veCt(); } }, 'Xem'), h('button', { class: 'chu', title: 'Xoá khỏi kho, lấy lại được', 'aria-label': `Xoá ${x.ten}`, disabled: x.dangKiem, onclick: () => xoaFw(x) }, '×')))), !fw.length && h('p', { class: 'mo nho' }, 'Chưa có firmware nào thả vào.'));
}
$('tepthuo').onchange = (e) => { nhanThu([...e.target.files]); e.target.value = ''; }; $('tunap').onchange = () => { tuNap = $('tunap').checked; localStorage.tunap = tuNap ? 1 : 0; };
$('donthu').onclick = donBan;
$('monoi').onclick = thu(() => gui('/api/thu/mo-noi')); $('doinoithu').onclick = thu(async () => { khoThu = await gui('/api/thu/noi'); veThu(); }); $('noigoc').onclick = thu(async () => { khoThu = await gui('/api/thu/noi', { noi: '' }); veThu(); });
setInterval(() => { if (tab === 'ao') taiThu(); }, 1500);

/** Mở thẳng vào máy ảo: 'chay' là bản mới nhất của mình, 'chay=13' là Bản tốt 13. */
window.moChay = async (p) => { const m = /^#?chay(?:=(\d+))?$/.exec(p); if (!m) return; mo('ao'); kieuAo = localStorage.kieuao = 'nhanh'; await batAo((m[1] ? kho.find((x) => x.ten === `Bản tốt ${m[1]}`) : kho.find((x) => x.nhanh) ?? kho[0])?.id); };
bo(); (async () => {
  const cu = location.hash; await hoiMay(); if (may.ao?.kieu === 'chip') { await gui('/api/ao/tat').catch(() => {}); may.ao = null; } if (may.ao) bat = true;
  try { kho = await goi('/api/thu-vien'); nhoBan(); if (!dangChon()) chon = kho[0]?.id ?? ''; ungDung = await goi('/api/ung-dung'); $('banung').textContent = `Phiên bản ${ungDung.phienBan}`; tuKiemBan(); const thieu = !!(await goi('/api/doi')).thieu; for (const b of document.querySelectorAll('nav [data-tab="doi"]')) b.hidden = thieu; } catch { /* hiện ở lần sau */ }
  doan($('pin')); $('pin').oninput = () => { doan($('pin')); $('pv').textContent = $('pin').value + '%'; }; const nay = location.hash.slice(1); mo(PHAN.includes(nay) ? nay : 'ao'); layViec(); await moChay(cu);
})();
