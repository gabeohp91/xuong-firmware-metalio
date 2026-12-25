#include "kg_nghe.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

#include "kg_avi.h"
#include "kg_chu.h"
#include "kg_giong.h"
#include "kg_loa.h"
#include "kg_nghe_ma.h"
#include "vtts_resample.h"

namespace kg {
void hetTacVu() {
#if defined(ESP_PLATFORM)
  vTaskDeleteWithCaps(nullptr);
#else
  vTaskDelete(nullptr);
#endif
}
}  // namespace kg

namespace kg::nghe {
bool (*sachHet)(const std::string&, uint32_t) = nullptr;
namespace {
// Hai tác vụ: `giai` giải mã vào vòng đệm 3 giây, `ra` rót vòng đệm vào loa. Đẩy màn hay đọc thẻ chậm không làm vấp tiếng.
constexpr uint32_t VONG = loa::TAN_SO * 3;     // khung hai kênh
int16_t* vong = nullptr;
std::atomic<uint32_t> ghiT{0}, docT{0};        // đếm khung, không quay vòng
std::atomic<bool> ngung{false}, tamDung{false}, giaiSong{false}, raSong{false}, hetNguon{false}, xongBai{false};
std::atomic<bool> nha{false}, daNha{false};   // nha: xin đóng đường tiếng; daNha: tác vụ rót đã đóng xong
std::atomic<uint32_t> msGiai{0}, msDai{0}, doanDang{0}, nhayCho{~0u};
std::atomic<int> cuong{64}, tocDoGiong{100};
std::mutex khoa;
std::string loiChu, tenBai, tenCua, duongDang;
Bo boDang; int tapDang = 0; bool giong = false, nap = false;
std::vector<std::string> dsDoan; std::vector<uint32_t> dsCho;
unsigned long henDen = 0, lucLuu = 0;
uint32_t choCu = 0;

void datLoi(const std::string& s) { std::lock_guard<std::mutex> g(khoa); loiChu = s; }
uint32_t dem() { return ghiT.load() - docT.load(); }

// Câu nào bắt đầu ở khung nào của vòng đệm, để biết câu đang ra loa chứ không phải câu đang dựng.
struct MocCau { uint32_t t, doan, a, b; };
std::vector<MocCau> mocCau;   // giữ bằng `khoa`
void xoaMoc() { std::lock_guard<std::mutex> g(khoa); mocCau.clear(); }
bool chuSo(uint32_t c) { return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || (c >= 0xC0 && c < 0x2000 && c != 0xD7 && c != 0xF7) || (c >= 0x3041 && c < 0xF900); }
// Tìm lại từng câu trong đoạn gốc bằng cách đi song song theo chữ và số. Lệch là thôi, câu ấy có a == b.
void dinhCau(const std::string& goc, const std::vector<std::string>& cau, std::vector<std::pair<uint32_t, uint32_t>>& vt) {
  vt.assign(cau.size(), {0, 0});
  const char *g0 = goc.data(), *g = g0, *ge = g0 + goc.size();
  for (size_t i = 0; i < cau.size(); ++i) {
    const char *p = cau[i].data(), *pe = p + cau[i].size(), *dau = nullptr, *cuoi = nullptr;
    while (p < pe) {
      const uint32_t c = maTiep(p, pe); if (!chuSo(c)) continue;
      uint32_t m = 0; const char* g1 = g;
      while (g < ge) { g1 = g; m = maTiep(g, ge); if (chuSo(m)) break; m = 0; }
      if (m != c) return;
      if (!dau) dau = g1;
      cuoi = g;
    }
    if (!dau) continue;
    while (dau > g0 && uint8_t(dau[-1]) > 32 && (!i || dau - g0 > int(vt[i - 1].second))) --dau;   // ngoặc, dấu mở lời
    while (cuoi < ge && uint8_t(*cuoi) > 32) ++cuoi;                                              // dấu chấm, dấu đóng lời
    vt[i] = {uint32_t(dau - g0), uint32_t(cuoi - g0)};
  }
}

void nghi(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

// Đổi tần số lấy mẫu về 16 kHz hai kênh bằng bộ lọc sinc của vTTS. Nguồn trên 32 kHz hạ một nửa trước, qua bộ lọc nửa băng.
struct DoiTan {
  int vao = 0, kenh = 0; bool nua = false; vtts_resampler* r[2] = {}; int16_t cu[2][10] = {}; int lech = 0;
  void dat(int f, int k) {
    if (f == vao && k == kenh) return;
    vao = f; kenh = k; nua = f > 2 * loa::TAN_SO; lech = 0; memset(cu, 0, sizeof(cu));
    for (auto& x : r) { if (!x) x = static_cast<vtts_resampler*>(capLon(sizeof(vtts_resampler))); if (x) vtts_resample_init(x, nua ? f / 2 : f, loa::TAN_SO); }
  }
  void tra() { for (auto& x : r) { traLon(x); x = nullptr; } vao = kenh = 0; }
  bool day(const int16_t* t, const int16_t* p, int n) {
    for (int i = 0; i < n; ++i) {
      while (dem() >= VONG - 1) { if (ngung) return false; nghi(20); }
      const uint32_t g = ghiT.load();
      vong[(g % VONG) * 2] = t[i]; vong[(g % VONG) * 2 + 1] = p[i];
      ghiT.store(g + 1);
    }
    return true;
  }
  bool them(const int16_t* d, int khung) {
    if (!r[0] || !r[1]) return false;
    int16_t v[2][128], x[2][560];
    while (khung > 0) {
      const int n = std::min(khung, 128); int m = n, k2 = 0;
      for (int c = 0; c < std::min(kenh, 2); ++c) {
        if (!nua) { for (int i = 0; i < n; ++i) v[c][i] = d[i * kenh + c]; }
        else {
          // nửa băng 11 hệ số: 3, 0, -25, 0, 150, 256, 150, 0, -25, 0, 3 trên 512
          int16_t b[10 + 128]; memcpy(b, cu[c], 20); for (int i = 0; i < n; ++i) b[10 + i] = d[i * kenh + c];
          m = 0; for (int i = lech; i < n; i += 2) { const int16_t* q = b + i; const int s = 3 * (q[0] + q[10]) - 25 * (q[2] + q[8]) + 150 * (q[4] + q[6]) + 256 * q[5]; v[c][m++] = int16_t(std::max(-32768, std::min(32767, s / 512))); }
          memcpy(cu[c], b + n, 20);
        }
        k2 = vtts_resample_process(r[c], v[c], m, x[c]);
      }
      if (nua) lech = (lech + n) & 1;
      if (!day(x[0], kenh > 1 ? x[1] : x[0], k2)) return false;
      d += n * kenh; khung -= n;
    }
    return !ngung;
  }
};
DoiTan dt;

void tacVuRa(void*) {
  std::string l;
  int16_t b[256 * 2];
  bool mo = false, duong = false; int hong = 0;
  if (!nha) { if (loa::mo(&l)) duong = true; else { datLoi(l); ngung = true; } }
  while (!ngung) {
    if (nha) {
      if (mo) { loa::congSuat(false); mo = false; }
      if (duong) { loa::tat(); duong = false; }
      daNha = true; nghi(15);
      continue;
    }
    daNha = false;
    const uint32_t co = dem();
    const bool nghiNgoi = tamDung || co == 0;
    if (nghiNgoi) {
      if (mo && tamDung) { loa::congSuat(false); mo = false; }
      if (co == 0 && hetNguon && !tamDung) { xongBai = true; break; }
      nghi(15);
      continue;
    }
    if (!duong) { if (!loa::mo(&l)) { if (nha) continue; datLoi(l); ngung = true; break; } duong = true; }
    if (!mo) { loa::congSuat(true); mo = true; }
    const uint32_t d = docT.load();
    const int k = int(std::min<uint32_t>(co, 256));
    for (int i = 0; i < k; ++i) { const uint32_t v = (d + i) % VONG; b[i * 2] = vong[v * 2]; b[i * 2 + 1] = vong[v * 2 + 1]; }
    if (loa::ghi(b, k, cuong) != k) {
      if (nha) continue;
      // Chip âm thanh không cấp nhịp nữa: đặt lại chế độ cho nó một lần rồi mới chịu thua.
      if (hong++) { datLoi("Loa ngừng nhận tiếng"); ngung = true; break; }
      loa::congSuat(false); loa::tat(); loa::quenCheDo(); mo = duong = false;
      continue;
    }
    hong = 0;
    docT.store(d + k);
  }
  loa::congSuat(false);
  loa::tat();
  l = std::string();
  raSong = false;
  hetTacVu();
}
void xaVong() { docT.store(ghiT.load()); }

void tacVuTep(void*) {
  NguonTep* ng = new NguonTep;
  {
    std::string l;
    std::unique_ptr<NguonTieng> tieng;  // phim: tiếng nằm rải trong tệp
    std::unique_ptr<NguonPcm> pcm;
    if (!ng->mo(duongDang)) datLoi("Không mở được tệp nghe");
    else if (loaiTep(duongDang) == L_PHIM) { Avi a; if (!a.mo(*ng, l)) datLoi(l); else { tieng.reset(new NguonTieng(*ng, std::move(a.tieng))); if (!(pcm = moNhac(tieng.get(), l))) datLoi(l); } }
    else if (!(pcm = moNhac(ng, l))) datLoi(l);
    if (!pcm) ngung = true;
    else {
      msDai = pcm->dai();
      dt.dat(pcm->tanSo(), pcm->kenh());
      Khoi b(size_t(1152) * 2 * 2 * 2);
      while (!ngung) {
        const uint32_t n = nhayCho.exchange(~0u);
        if (n != ~0u) { pcm->nhay(n); xaVong(); hetNguon = false; msGiai = pcm->cho(); }
        if (hetNguon) { nghi(30); continue; }
        const int k = b ? pcm->doc(reinterpret_cast<int16_t*>(b.p), 1152) : 0;
        if (k <= 0) { hetNguon = true; continue; }
        if (!msDai) msDai = pcm->dai();
        msGiai = pcm->cho();
        if (!dt.them(reinterpret_cast<int16_t*>(b.p), k)) break;
      }
    }
  }
  delete ng;
  giaiSong = false;
  hetTacVu();
}
std::string tepGiong;  // chốt trước khi mở tác vụ đọc, tác vụ chỉ đọc
void tacVuGiong(void*) {
  auto* gd = new GiongDoc;
  std::string l;
  NguonTep* tg = new NguonTep; NguonTep* td = new NguonTep;
  const std::string tep = tepGiong;
  if (tep.empty()) { datLoi("Chưa có giọng đọc. Chép tệp .vtts vào thư mục .may/giong trên thẻ."); ngung = true; }
  else if (!tg->mo(tep) || !gd->mo(tg, l)) { datLoi(l.empty() ? "Không mở được tệp giọng" : l); ngung = true; }
  tg->dong();
  if (!ngung && Storage.exists("/.may/giong/anh.vlex") && td->mo("/.may/giong/anh.vlex")) { std::string l2; gd->moTuDien(td, l2); td->dong(); }
  std::vector<std::string> cau; std::vector<std::pair<uint32_t, uint32_t>> vt;
  while (!ngung) {
    const uint32_t n = nhayCho.exchange(~0u);
    if (n != ~0u) { doanDang = n; xaVong(); xoaMoc(); hetNguon = false; }
    const uint32_t i = doanDang;
    if (i >= dsDoan.size()) { hetNguon = true; nghi(30); continue; }
    cau.clear(); tachCau(dsDoan[i], cau); dinhCau(dsDoan[i], cau, vt);
    for (size_t j = 0; j < cau.size(); ++j) {
      const std::string& c = cau[j];
      if (ngung || nhayCho != ~0u) break;
      { std::lock_guard<std::mutex> g(khoa); if (mocCau.size() > 100) mocCau.erase(mocCau.begin(), mocCau.begin() + 50); mocCau.push_back({ghiT.load(), i, vt[j].first, vt[j].second}); }
      dt.dat(gd->tanSo(), 1);
      gd->noi(c, tocDoGiong / 100.f, [](void*, const int16_t* d, int k) { return dt.them(d, k) && nhayCho == ~0u; }, nullptr);
    }
    // nghỉ ngắn giữa hai đoạn
    static const int16_t LANG[160] = {};
    for (int k = 0; k < 35 && !ngung && nhayCho == ~0u; ++k) dt.them(LANG, 160);
    if (!ngung && nhayCho == ~0u) doanDang = i + 1;
  }
  delete gd; delete tg; delete td;
  giaiSong = false;
  hetTacVu();
}

}  // namespace
std::vector<std::string> dsGiong() {
  std::vector<MucTM> v; std::vector<std::string> r;
  if (lietKe("/.may/giong", v)) for (const auto& m : v) if (!m.thuMuc && m.ten.size() > 5 && m.ten.substr(m.ten.size() - 5) == ".vtts") r.push_back(m.ten);
  std::sort(r.begin(), r.end(), [](const std::string& a, const std::string& b) { return xepTuNhien(tenDep(a), tenDep(b)); });
  return r;
}
std::string giongDang() {
  const auto v = dsGiong();
  for (const std::string& t : {cd.giong, std::string("Giọng nữ.vtts")}) if (std::find(v.begin(), v.end(), t) != v.end()) return t;
  return v.empty() ? "" : v[0];
}
namespace {
void luuChoNghe() {
  if (!nap || giong || boDang.tap.empty()) return;
  ChoDoc c;
  docCho(boDang.tap[tapDang].ma, c);
  c.cho = xongBai ? 0 : cho(); c.tong = msDai; c.trang = c.cho; c.gan = bayGio();
  if (xongBai) c.xong = true;
  luuCho(c);
  lucLuu = millis();
}
void ngungHet() {
  ngung = true;
  while (giaiSong || raSong) delay(5);
  nap = false;
}
bool batDau(void (*tv)(void*)) {
  if (!vong) vong = static_cast<int16_t*>(capLon(size_t(VONG) * 4));
  if (!vong) { datLoi("Không đủ bộ nhớ để phát"); return false; }
  if (giong) { const std::string g = giongDang(); tepGiong = g.empty() ? "" : "/.may/giong/" + g; }
  ngung = tamDung = hetNguon = xongBai = false; ghiT = docT = 0; xoaMoc();
  giaiSong = raSong = true; nap = true;
  TaskHandle_t h = nullptr;
#if defined(ESP_PLATFORM)
  // Giải mã cần ngăn xếp lớn nên để ở PSRAM. Giọng đọc phải chạy ở nhân 1, nơi có lệnh nhân gộp.
  const bool a = xTaskCreatePinnedToCoreWithCaps(tv, "kg_giai", 48 * 1024, nullptr, giong ? 1 : 4, &h, giong ? 1 : 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
#else
  const bool a = xTaskCreatePinnedToCore(tv, "kg_giai", 48 * 1024, nullptr, 4, &h, 0) == pdPASS;
#endif
  if (!a) giaiSong = false;
#if defined(ESP_PLATFORM)
  if (xTaskCreatePinnedToCoreWithCaps(tacVuRa, "kg_loa", 8192, nullptr, 10, &h, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) raSong = false;
#else
  if (xTaskCreatePinnedToCore(tacVuRa, "kg_loa", 6144, nullptr, 10, &h, 0) != pdPASS) raSong = false;
#endif
  if (!giaiSong || !raSong) { ngungHet(); datLoi("Không đủ bộ nhớ để phát"); return false; }
  lucLuu = millis();
  return true;
}
}  // namespace

uint32_t choDaLuu(const Tep& t) { ChoDoc c; return docCho(t.ma, c) ? c.cho : 0; }
bool phatTep(const Bo& b, int t, int32_t ms) {
  if (t < 0 || t >= int(b.tap.size())) return false;
  tat();
  boDang = b; tapDang = t; giong = false;
  duongDang = b.tap[t].duong; tenBai = tenHien(tenDep(duongDang)); tenCua = b.tap.size() > 1 ? b.ten : "";
  msDai = 0; msGiai = 0;
  uint32_t bd = ms >= 0 ? uint32_t(ms) : choDaLuu(b.tap[t]);
  nhayCho = bd ? bd : ~0u;
  Gan g; g.ma = b.tap[t].ma; g.duong = duongDang; g.ten = tenBai; g.loai = b.tap[t].loai; ghiGan(g);
  if (!batDau(tacVuTep)) return false;
  LOG_INF("NGHE", "%s", (std::string() + "phat " + tenBai).c_str());
  return true;
}
bool docSach(const std::string& ten, const std::string& d, std::vector<std::string> ds, std::vector<uint32_t> c) {
  tat();
  giong = true; dsDoan = std::move(ds); dsCho = std::move(c); tenBai = ten; tenCua = ""; duongDang = d;
  doanDang = 0; nhayCho = ~0u; boDang = Bo();
  if (!batDau(tacVuGiong)) return false;
  LOG_INF("NGHE", "%s", (std::string() + "doc giong " + ten).c_str());
  return true;
}
void dungTiep() { if (!nap) return; if (tamDung) tamDung = false; else dung(); }
void dung() { if (!nap) return; tamDung = true; luuChoNghe(); }
void tat() { if (!nap) return; luuChoNghe(); ngungHet(); dsDoan.clear(); dsCho.clear(); traLon(vong); vong = nullptr; }
void nhaDuong() { nha = true; daNha = false; for (int i = 0; i < 100 && raSong && !daNha && !ngung; ++i) delay(5); }
void layDuong() { nha = false; }
bool co() { return nap; }
bool dangPhat() { return nap && !tamDung && !ngung; }
bool laGiong() { return nap && giong; }
void nhayToi(uint32_t ms) {
  if (!nap) return;
  if (giong) { if (!dsDoan.empty()) nhayCho = std::min<uint32_t>(ms, dsDoan.size() - 1); }
  else nhayCho = msDai ? std::min<uint32_t>(ms, msDai) : ms;
  xaVong();
}
void chuyen(int d) {
  if (!nap) return;
  if (giong) { nhayToi(d < 0 ? (doanDang ? doanDang - 1 : 0) : doanDang + 1); return; }
  if (d < 0 && cho() > 5000) { nhayToi(0); return; }
  const int t = tapDang + d;
  if (t < 0 || t >= int(boDang.tap.size())) return;
  const Bo b = boDang;
  phatTep(b, t);
}
uint32_t cho() {
  if (giong) return doanDang;
  const uint32_t n = nhayCho; if (n != ~0u) return n;
  const uint32_t tre = uint32_t(uint64_t(dem()) * 1000 / loa::TAN_SO), g = msGiai;
  return g > tre ? g - tre : 0;
}
uint32_t dai() { return giong ? uint32_t(dsDoan.size()) : msDai.load(); }
// Đang giấu thì vẫn phát tiếp khi tắt màn, nhưng không lộ tên.
std::string ten() { return biKhoa(duongDang) ? "Mục đã khoá" : tenBai; }
std::string tenBo() { return biKhoa(duongDang) ? "" : tenCua; }
std::string duong() { return duongDang; }
int tap() { return tapDang; }
int soTap() { return int(boDang.tap.size()); }
const Bo* bo() { return nap && !giong && !biKhoa(duongDang) ? &boDang : nullptr; }
uint32_t choTaiLieu() { const uint32_t i = doanDang; return i < dsCho.size() ? dsCho[i] : (dsCho.empty() ? 0 : dsCho.back()); }
bool cauDang(Cau& c) {
  if (!laGiong() || nhayCho != ~0u) return false;
  std::lock_guard<std::mutex> g(khoa);
  const uint32_t d = docT; int i = -1;
  for (size_t j = 0; j < mocCau.size() && int32_t(d - mocCau[j].t) >= 0; ++j) i = int(j);
  if (i < 0) return false;
  if (i) { mocCau.erase(mocCau.begin(), mocCau.begin() + i); }
  const MocCau& m = mocCau[0]; if (m.doan >= dsCho.size()) return false;
  c.cho = dsCho[m.doan]; c.a = m.a; c.b = m.b; return true;
}
void datLoa(int n) { cuong = n * n * 256 / 100; }
void henTat(int p) { henDen = p ? millis() + p * 60000ul : 0; }
int conHen() { return henDen && henDen > millis() ? int((henDen - millis() + 59999) / 60000) : 0; }
void doiGiong(const std::string& tep) {
  cd.giong = tep; hoanCaiDat();
  if (!nap || !giong) return;
  const bool nghi_ = tamDung; const uint32_t i = doanDang;
  ngungHet(); doanDang = i; nhayCho = ~0u;
  if (!batDau(tacVuGiong)) { dsDoan.clear(); dsCho.clear(); traLon(vong); vong = nullptr; return; }
  tamDung = nghi_;
}
int tocDo() { return tocDoGiong; }
void datTocDo(int p) { tocDoGiong = std::min(160, std::max(70, p)); }
std::string loi() { std::lock_guard<std::mutex> g(khoa); std::string s; s.swap(loiChu); return s; }
void nhip() {
  if (!nap) return;
  if (henDen && millis() > henDen) { henDen = 0; LOG_INF("NGHE", "hen tat"); dung(); }
  if (ngung && !giaiSong && !raSong) { nap = false; dsDoan.clear(); traLon(vong); vong = nullptr; return; }
  if (xongBai && !raSong) {
    luuChoNghe();
    const Bo b = boDang; const int t = tapDang; const bool g = giong; const std::string dg = duongDang; const uint32_t cc = dsCho.empty() ? 0 : dsCho.back();
    ngungHet();
    xongBai = false;
    if (!g && t + 1 < int(b.tap.size()) && b.tap[t].loai != L_PHIM && b.tap[t + 1].loai != L_PHIM) phatTep(b, t + 1, 0);
    else { traLon(vong); vong = nullptr; if (g && sachHet && !dg.empty()) sachHet(dg, cc); }
    return;
  }
  if (!tamDung && millis() - lucLuu > 30000) luuChoNghe();
}
}  // namespace kg::nghe
