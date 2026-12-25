// Màn đọc tài liệu chữ và xem bản gốc PDF.
#include <Arduino.h>
#include <HalPowerManager.h>
#include <Logging.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>

#include "kg_app.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_sach.h"

namespace kg {
namespace {
constexpr int DINH = 88;   // vùng chữ từ đây tới CAO - 94
struct DongChu { int32_t doan; uint32_t a, b; int16_t x, y, h; uint8_t kieu, loai; int16_t gian = 0; };   // gian: 1/64 điểm cộng vào mỗi dấu cách để căn đều
struct PhanXep { int phan = -1; std::vector<Doan> doan; std::vector<DongChu> dong; std::vector<int> trang; };

struct KhuonChu { Phong f, fd, fn; int8_t dam; int co, dong, le, rong, cao; uint32_t khoa; };
KhuonChu khuon() {
  static const Phong F[6] = {LT, BT, S4, BV, SS5, NGOAI};
  KhuonChu k; k.f = F[cd.phong]; k.fd = cd.phong == 0 ? LTD : cd.phong == 4 ? SS7 : k.f; k.fn = cd.phong == 0 ? LTI : k.f;
  static const int8_t N[5] = {-7, 0, 9, 18, 27}; k.dam = N[cd.net - 1];
  k.co = cd.co; k.dong = cd.co * cd.dong / 10; k.le = 20 + cd.le * 8; k.rong = RONG - 2 * k.le; k.cao = CAO - 94 - DINH;
  uint32_t h = 2166136261u; const auto t = [&](uint32_t v) { h = (h ^ v) * 16777619u; };
  t(cd.deu); t(cd.phong); t(cd.co); t(cd.net); t(cd.dong); t(cd.le); if (cd.phong == 5) for (char c : cd.phongThe) t(uint8_t(c)); t(3); if (RONG != MAN_W) t(uint32_t(RONG));
  k.khoa = h; return k;
}
KieuNet net(const KhuonChu& k, uint8_t loai, uint8_t ki) {
  KieuNet n;
  int co = k.co; bool dam = ki & 1; const bool ngh = (ki & 2) || loai == Doan::TRICH;
  if (loai == Doan::TIEU_DE1) { co = co * 14 / 10; dam = true; } else if (loai == Doan::TIEU_DE2) { co = co * 12 / 10; dam = true; } else if (loai == Doan::TIEU_DE3) { co = co * 108 / 100; dam = true; }
  if (ki & 4) co = co * 64 / 100;   // số chú thích, chữ mũ
  n.co = uint8_t(std::min(96, co));
  n.f = dam ? k.fd : ngh ? k.fn : k.f;
  n.dam = int8_t(dam ? (k.fd == k.f ? 32 : 0) : k.dam);
  n.ngh = ngh && (dam || k.fn == k.f);
  return n;
}
int nang(const KhuonChu& k, uint8_t ki) { return ki & 4 ? k.co * 34 / 100 : 0; }   // chữ mũ nhấc lên chừng này
int caoDong(const KhuonChu& k, uint8_t loai) { return loai >= Doan::TIEU_DE1 && loai <= Doan::TIEU_DE3 ? net(k, loai, 0).co * 12 / 10 : k.dong; }

void xep(Sach& s, PhanXep& p, const KhuonChu& k) {
  p.dong.clear(); p.trang.clear();
  const int cao = k.cao, cach = k.co * 45 / 100, thut = cd.deu ? k.co * 12 / 10 : 0;
  int y = 0; bool dau = true;
  const auto trangMoi = [&] { p.trang.push_back(int(p.dong.size())); y = 0; dau = true; };
  trangMoi();
  for (size_t i = 0; i < p.doan.size(); ++i) {
    const Doan& d = p.doan[i];
    if (d.loai == Doan::NGAT_TRANG) { if (!dau) trangMoi(); continue; }
    if (d.loai == Doan::ANH) {
      int w = 0, h = 0;
      if (!s.coAnhCua(d.chu, w, h) || w < 24 || h < 12) continue;  // ảnh trang trí nhỏ
      float t = std::min(float(k.rong) / w, float(cao) / h);
      if (d.chu.compare(0, 6, "trang:")) t = std::min(t, 2.f);
      h = std::max(1, int(h * t));
      if (!dau && y + h > cao) trangMoi();
      p.dong.push_back({int32_t(i), 0, 0, 0, int16_t(y), int16_t(h), 0, d.loai});
      y += h + cach; dau = false;
      continue;
    }
    const int lh = caoDong(k, d.loai);
    const bool td = d.loai >= Doan::TIEU_DE1 && d.loai <= Doan::TIEU_DE3;
    if (td && !dau) { y += cach; if (y + lh + 3 * k.dong > cao) trangMoi(); }
    const int lui = d.loai == Doan::GACH_DAU ? k.co * 7 / 10 : d.loai == Doan::TRICH ? k.co : 0, rongDu = (k.rong - lui - (d.loai == Doan::TRICH ? k.co / 2 : 0)) * 64;
    const bool deu = cd.deu && (d.loai == Doan::THUONG || d.loai == Doan::GACH_DAU || d.loai == Doan::TRICH);
    int vao = d.loai == Doan::THUONG ? thut : 0;   // chỉ dòng đầu đoạn
    const char *g = d.chu.c_str(), *e = g + d.chu.size(), *c = g;
    uint8_t ki = 0;
    while (c < e) {
      while (c < e && *c == ' ') ++c;
      if (c >= e) break;
      const int rong = rongDu - vao * 64;
      const char *a = c, *ngat = nullptr, *sau = nullptr; const uint8_t ki0 = ki; uint8_t kiN = ki;
      int64_t w = 0, wNgat = 0; bool day = false;
      KieuNet n = net(k, d.loai, ki);
      while (c < e) {
        if (const uint8_t dk = dauKieu(*c)) { ki ^= dk; n = net(k, d.loai, ki); ++c; continue; }
        const char* c0 = c; const uint32_t m = maTiep(c, e);
        if (m == ' ') { ngat = c0; sau = c; kiN = ki; wNgat = w; }
        const Net* t = layNet(n, m);
        if (t) w += t->tien;
        if (w > rong && m != ' ') {
          if (!ngat) { if (c0 == a) c0 = c; ngat = sau = c0; kiN = ki; wNgat = w - (t ? t->tien : 0); }
          day = true; break;
        }
        if (m == '-' || m == 0x2013 || m == 0x2014 || (m >= 0x3000 && m < 0xA000)) { ngat = sau = c; kiN = ki; wNgat = w; }
      }
      const char* b = day ? ngat : e;
      if (!day) wNgat = w;
      if (!dau && y + lh > cao) trangMoi();
      const int x = k.le + lui + vao + (d.loai == Doan::GIUA ? int((rong - wNgat) / 128) : 0);
      // Dòng ít chữ quá thì để so le, giãn ra trông như bị thủng.
      int gian = 0; if (deu && day && wNgat < rong) { const int kc = int(std::count(a, b, ' ')); gian = kc ? int((rong - wNgat) / kc) : 0; if (gian > k.co * 45) gian = 0; }
      p.dong.push_back({int32_t(i), uint32_t(a - g), uint32_t(b - g), int16_t(x), int16_t(y), int16_t(lh), ki0, uint8_t(d.loai), int16_t(gian)});
      y += lh; dau = false; vao = 0;
      if (!day) break;
      c = sau; ki = kiN;
    }
    if (!dau) y += d.loai == Doan::GACH_DAU ? cach / 2 : thut && d.loai == Doan::THUONG ? cach / 3 : cach;   // đã thụt đầu dòng thì không cần cách đoạn rộng
  }
  if (p.trang.size() > 1 && p.trang.back() == int(p.dong.size())) p.trang.pop_back();
}
int trangCua(const PhanXep& p, int doan, uint32_t le) {
  int i = 0;
  for (size_t t = 0; t < p.trang.size(); ++t) {
    if (p.trang[t] >= int(p.dong.size())) break;
    const DongChu& d = p.dong[p.trang[t]];
    if (d.doan < doan || (d.doan == doan && d.a <= le)) i = int(t); else break;
  }
  return i;
}

struct SachMo { std::string duong; uint32_t ma = 0; std::shared_ptr<Sach> s; };
}  // namespace

static std::string gioPhut(uint32_t giay) { const int p = int(giay / 60); return p < 60 ? std::to_string(p) + " phút" : std::to_string(p / 60) + " giờ" + (p % 60 ? " " + std::to_string(p % 60) : ""); }

// ---------------------------------------------------------------- giọng đọc theo tài liệu
static bool docTu(Sach& s, const std::string& duong, const std::string& ten, uint32_t cho) {
  std::vector<std::string> ds; std::vector<uint32_t> c; size_t n = 0;
  std::vector<Doan> v;
  for (int p = int(cho >> 20); p < s.soPhan() && n < 30000; ++p) {
    if (!s.phan(p, v)) continue;
    for (size_t i = p == int(cho >> 20) ? (cho & 0xFFFFF) : 0; i < v.size(); ++i) {
      if (v[i].loai == Doan::ANH || v[i].loai == Doan::NGAT_TRANG || v[i].chu == "* * *") continue;
      ds.push_back(chuDoc(v[i])); c.push_back(maCho(p, int(i))); n += v[i].chu.size();
    }
  }
  return !ds.empty() && nghe::docSach(ten, duong, std::move(ds), std::move(c));
}
static bool docPhanKe(const std::string& duong, uint32_t cuoi) {
  Sach s; std::string l;
  return s.mo(duong, l) && docTu(s, duong, s.ten, cuoi + 1);
}

namespace {
struct ManGoc;
struct ManDoc : ManHinh {
  bool dangDoc() override { return true; } std::string dangMo() override { return duong; }
  std::string duong; uint32_t ma = 0; std::shared_ptr<Sach> s; ChoDoc c;
  KhuonChu k{}; std::list<PhanXep> dem; std::vector<uint16_t> so; bool demXong = false, doiSo = false;
  int phan = 0, trang = 0, toi = -1; bool hien = false;
  uint32_t lucTrang = 0, daLat = 0, giayLat = 0; unsigned long lucLuu = 0;
  bool theo = false; Anh anh; int anhDoan = -1, anhPhan = -1;
  int chDoan = -1; uint32_t chA = 0, chB = 0;   // chữ đang chọn
  struct Gach { int phan = -1, doan = -1; uint32_t a = 0, b = 0; bool operator==(const Gach& o) const { return phan == o.phan && doan == o.doan && a == o.a && b == o.b; } };
  Gach gach, gachVe;                            // câu đang nghe: đáng phải gạch, và đang có trên màn
  // Trang dựng sẵn: lúc ngơi tay vẽ trước trang sắp lật vào khung chờ, mỗi vòng một ít để không lỡ cú chạm.
  struct San { int phan = -1, trang = -1, dong = 0, hang = 0; uint32_t khoa = 0; bool xong = false; Anh anh; int anhDoan = -1, anhPhan = -1; } san[2];
  int huongLat = 1, phanVe = -1, trangVe = -1; bool sanHong = false, coSan_ = false;
  const char* ten() override { return "chu"; } bool ngang() override { return true; }

  // ---- xếp trang
  PhanXep& lay(int i) {
    for (auto it = dem.begin(); it != dem.end(); ++it) if (it->phan == i) { dem.splice(dem.begin(), dem, it); return dem.front(); }
    dem.emplace_front(); PhanXep& p = dem.front(); p.phan = i;
    const unsigned long t0 = millis();
    s->phan(i, p.doan); xep(*s, p, k);
    LOG_DBG("DOC", "phan %d: %u doan, %u dong, %u trang, %lu ms", i, unsigned(p.doan.size()), unsigned(p.dong.size()), unsigned(p.trang.size()), millis() - t0);
    if (so[i] != p.trang.size()) { so[i] = uint16_t(p.trang.size()); doiSo = true; }
    while (dem.size() > 3) dem.pop_back();
    return dem.front();
  }
  int uoc(int i) const {
    if (so[i]) return so[i];
    uint64_t n = 0, t = 0; for (size_t j = 0; j < so.size(); ++j) if (so[j]) { n += s->nang(int(j)); t += so[j]; }
    double m = n > 3000 ? double(t) / n : 1.0 / (double(k.rong) / (k.co * .47) * (k.cao / k.dong) * 1.2);
    return std::max(1, int(std::lround(s->nang(i) * m)));
  }
  int truoc(int p) const { int n = 0; for (int i = 0; i < p; ++i) n += uoc(i); return n; }
  int soTrang() const { return truoc(int(so.size())); }
  int trangNay() const { return truoc(phan) + trang; }
  std::string tepSo() const { char t[40]; snprintf(t, sizeof(t), "/.may/doc/%08x.trg", unsigned(ma)); return t; }
  void docSo() {
    so.assign(s->soPhan(), 0); demXong = false;
    std::string t;
    if (docTep(tepSo(), t, 1 << 16) && t.size() == 4 + so.size() * 2) { uint32_t h; memcpy(&h, t.data(), 4); if (h == k.khoa) memcpy(so.data(), t.data() + 4, so.size() * 2); }
    doiSo = false;
  }
  void luuSo() { if (!doiSo) return; std::string t(4 + so.size() * 2, 0); memcpy(&t[0], &k.khoa, 4); memcpy(&t[4], so.data(), so.size() * 2); ghiTep(tepSo(), t); doiSo = false; }

  bool mo_(std::string& loi, uint32_t cho) {
    s = std::make_shared<Sach>();
    { NguonTep g; if (!g.mo(duong)) { loi = "Không mở được tệp. Có thể tệp đã bị chuyển hoặc xoá."; return false; } ma = maTep(g); }
    if (!s->mo(duong, loi)) return false;
    docCho(ma, c); c.ma = ma;
    if (!c.batDau) c.batDau = bayGio();
    k = khuon(); docSo();
    uint32_t le = c.le == ~0u ? 0 : c.le;
    if (cho != ~0u) { c.cho = cho; le = 0; } else if (c.le == ~0u) c.cho = maCho(int(c.cho) / PDF_GOP, 0);
    toiCho(c.cho, le);
    return true;
  }
  void toiCho(uint32_t cho, uint32_t le = 0) { phan = std::min(int(cho >> 20), s->soPhan() - 1); trang = trangCua(lay(phan), int(cho & 0xFFFFF), le); }
  void toiTrang(int t) {
    t = std::max(0, std::min(soTrang() - 1, t));
    int p = 0; while (p + 1 < int(so.size()) && t >= uoc(p)) { t -= uoc(p); ++p; }
    const int u = uoc(p); PhanXep& x = lay(p);
    phan = p; trang = std::min(int(x.trang.size()) - 1, u == int(x.trang.size()) ? t : t * int(x.trang.size()) / u);
  }
  const DongChu* dongDau() { PhanXep& p = lay(phan); return p.trang[trang] < int(p.dong.size()) ? &p.dong[p.trang[trang]] : nullptr; }
  uint32_t choNay(uint32_t* le = nullptr) { const DongChu* d = dongDau(); if (le) *le = d ? d->a : 0; return maCho(phan, d ? d->doan : 0); }
  void demGiay() {
    const uint32_t t = millis() / 1000;
    if (lucTrang) { const uint32_t g = std::min<uint32_t>(120, t - lucTrang); c.giay += g; ghiDoc(g); giayLat += g; }
    lucTrang = t;
  }
  void luu() {
    c.cho = choNay(&c.le); c.trang = trangNay(); c.tong = soTrang(); c.gan = bayGio();
    if (phan == s->soPhan() - 1 && trang >= int(lay(phan).trang.size()) - 1) c.xong = true;
    luuCho(c);
    Gan g; g.ma = ma; g.duong = duong; g.ten = s->ten; g.loai = s->loai; g.trang = c.trang; g.tong = c.tong;
    if (const DongChu* d = dongDau()) { const auto& dd = lay(phan).doan; for (int i = d->doan; i < int(dd.size()) && g.trich.size() < 160; ++i) if (dd[i].loai != Doan::ANH) g.trich += (g.trich.empty() ? "" : " ") + boDauKieu(i == d->doan ? dd[i].chu.substr(d->a) : dd[i].chu); if (g.trich.size() > 200) { size_t e = 200; while (e && (uint8_t(g.trich[e]) & 0xC0) == 0x80) --e; g.trich.resize(e); } }
    ghiGan(g); mang::henGui(duong, s->loai, c); luuSo(); lucLuu = millis();
  }
  void vao() override {
    const KhuonChu m = khuon();
    if (m.khoa != k.khoa) { uint32_t le; const uint32_t cho = choNay(&le); k = m; dem.clear(); docSo(); toiCho(cho, le); }
    lucTrang = millis() / 1000; hien = true;
  }
  void roi() override { demGiay(); lucTrang = 0; luu(); hien = false; boSan(); }
  bool thucLau() override { return coGiong() && nghe::dangPhat(); }
  // Giọng đọc đang giữ cuốn này: 0 không, 1 đang tạm dừng, 2 đang đọc.
  bool coGiong() const { return nghe::laGiong() && nghe::duong() == duong; }
  int ttGiong() const { return !coGiong() ? 0 : nghe::dangPhat() ? 2 : 1; }
  void veChoDoc() { theo = true; khoaTheo = ~0ull; lucNhay = millis() | 1; }   // trang theo lại giọng, kể cả phải lùi
  void doiDung() { if (ttGiong() == 1) veChoDoc(); nghe::dungTiep(); veLai(); }
  void doiDoan(int d) { nghe::chuyen(d); veChoDoc(); if (ttGiong() == 1) nghe::dungTiep(); veLai(); }
  void tatGiong() { nghe::tat(); theo = false; gach = Gach(); veLai(); }
  void lat(int d) {
    if (chDoan >= 0) { chDoan = -1; }
    demGiay(); daLat += d == 1;
    if (d == 1 || d == -1) {
      huongLat = d;
      const int n = int(lay(phan).trang.size());
      if (d > 0) { if (trang + 1 < n) ++trang; else if (phan + 1 < s->soPhan()) { ++phan; trang = 0; } else { bao("Đã hết tài liệu"); c.xong = true; return; } }
      else { if (trang) --trang; else if (phan) { --phan; trang = int(lay(phan).trang.size()) - 1; } else { bao("Đang ở trang đầu"); return; } }
    } else { const int t = trangNay(); toiTrang(t + d); if (trangNay() == t) { bao(d > 0 ? "Đã hết, đây là trang cuối" : "Đang ở trang đầu"); return; } }
    veLai();
  }
  bool phim(Phim p, bool giu) override { if (p == Phim::MENU && !giu) { if (chDoan >= 0) { boChon(); return true; } moMenu(); return true; } if (p != Phim::TRUOC && p != Phim::SAU) return false; theo = false; lat((p == Phim::SAU ? 1 : -1) * (giu ? 10 : 1)); return true; }
  bool vuot(int h) override { theo = false; if (h == 0 || h == 2) lat(1); else lat(-1); return true; }
  bool chum(float f) override { const int m = std::max(30, std::min(64, cd.co + (f > 1 ? 4 : -4))); if (m != cd.co) { cd.co = m; hoanCaiDat(); vao(); demNoi("chu", "Cỡ chữ", cd.co); } return true; }
  void nhip() override {
    if (!hien) return;
    if (millis() - lucLuu > 60000) { demGiay(); luu(); }
    if (ttGiong() != ttVe && tren() == this) veLai();   // giọng vừa dừng, vừa hết hay vừa hỏng: thanh nghe đổi theo
    if (theo && !coGiong()) theo = false;
    if (coGiong()) { theoGiong(); return; }
    gach = Gach();
    dungSan();
    // lúc rảnh: đếm trang các phần chưa đếm để số trang đúng tuyệt đối
    if (!demXong && nhanRoi() > 1500 && tren() == this && MUC_PIN[mucDung()].dem) {
      int i = -1; for (int d = 0; d < int(so.size()) && i < 0; ++d) { const int a = phan + d, b = phan - d; if (a < int(so.size()) && !so[a]) i = a; else if (b >= 0 && !so[b]) i = b; }
      if (i < 0) { demXong = true; luuSo(); LOG_INF("DOC", "da dem %d trang", soTrang()); return; }
      PhanXep p; p.phan = i; s->phan(i, p.doan); xep(*s, p, k); so[i] = uint16_t(std::max<size_t>(1, p.trang.size())); doiSo = true;
    }
  }
  int ttVe = 0; uint64_t khoaTheo = ~0ull; unsigned long lucNhay = 0;

  // ---- theo giọng đọc: lật trang đúng lúc câu ra loa, gạch chân câu đó
  void theoGiong() {
    boSan();
    nghe::Cau q; const bool co = nghe::cauDang(q); const uint32_t cho = co ? q.cho : nghe::choTaiLieu();
    const uint64_t khoa = uint64_t(cho) << 32 | (co ? q.a << 1 | 1 : 0);
    if (khoa != khoaTheo || lucNhay) {
      const int p = std::min(int(cho >> 20), s->soPhan() - 1), dn = int(cho & 0xFFFFF); PhanXep& x = lay(p);
      Gach g; g.phan = p; g.doan = dn;
      if (co && q.b > q.a && dn < int(x.doan.size())) { g.a = viTriGoc(x.doan[dn], q.a); g.b = viTriGoc(x.doan[dn], q.b - 1) + 1; }
      const int t = trangCua(x, dn, g.a);
      if (theo && (p != phan || t != trang) && (p > phan || (p == phan && t > trang) || lucNhay)) { demGiay(); phan = p; trang = t; veLai(); }
      if (khoa != khoaTheo && g.b > g.a) raNgoai("cau " + boDauKieu(x.doan[dn].chu.substr(g.a, g.b - g.a)));
      gach = MUC_PIN[mucDung()].gach && g.b > g.a ? g : Gach();
      khoaTheo = khoa;
    }
    if (lucNhay && millis() - lucNhay > 1500) lucNhay = 0;
    if (!(gach == gachVe) && tren() == this && chDoan < 0 && !manBan() && !coNoi()) doiGach();
  }
  // Chỉ vẽ lại những dòng có gạch cũ và gạch mới, rồi đẩy đúng mảng ấy ra màn.
  void doiGach() {
    PhanXep& p = lay(phan); const int a = p.trang[trang], b = trang + 1 < int(p.trang.size()) ? p.trang[trang + 1] : int(p.dong.size());
    const auto dinh = [&](const Gach& g, const DongChu& d) { return g.phan == phan && g.doan == d.doan && g.a < d.b && g.b > d.a && d.loai != Doan::ANH; };
    const Gach cu = gachVe; gachVe = gach; int y0 = CAO, y1 = 0; kinChu(true);
    for (int i = a; i < b; ++i) if (const DongChu& d = p.dong[i]; dinh(cu, d) || dinh(gach, d)) {
      const O o{0, DINH + d.y, RONG, d.h}; datCat(o); to(o, TRANG);
      for (int j = std::max(a, i - 1); j <= std::min(b - 1, i + 1); ++j) if (p.dong[j].loai != Doan::ANH) veMot(p, j, anh, anhPhan, anhDoan);
      y0 = std::min(y0, o.y); y1 = std::max(y1, o.d());
    }
    kinChu(false); boCat();
    if (y0 < y1) dayO({0, y0, RONG, y1 - y0}, kieu());
  }

  // ---- dựng sẵn trang
  void boSan() { if (coSan_) { traSan(); coSan_ = false; } for (San& x : san) x = San(); sanHong = false; }
  uint32_t khoaThan() const { uint32_t h = k.khoa; const auto t = [&](uint32_t v) { h = (h ^ v) * 16777619u; }; for (const Mui& m : c.mui) if (m.kieu) { t(m.cho); t(m.le); t(uint32_t(m.chu.size())); t(m.kieu); } return h; }
  bool coPhan(int i) const { for (const PhanXep& p : dem) if (p.phan == i) return true; return false; }
  // Trang liền trước hay liền sau. Phần chưa nạp thì chờ ngơi tay lâu hơn, vì nạp một phần dài mất vài trăm mili giây.
  bool keTrang(int d, int& p, int& t) {
    p = phan; t = trang + d;
    if (t >= 0 && t < int(lay(phan).trang.size())) return true;
    p += d; if (p < 0 || p >= s->soPhan()) return false;
    if (!coPhan(p)) { if (nhanRoi() < 800) return false; powerManager.setPowerSaving(false); }
    t = d > 0 ? 0 : int(lay(p).trang.size()) - 1; return true;
  }
  void dungSan() {
    const MucPin& m = MUC_PIN[mucDung()];
    if (!m.san || sanHong || chDoan >= 0 || tren() != this || manBan()) return;
    if (phan != phanVe || trang != trangVe) return;   // vừa lật mà chưa vẽ: khung chờ đang giữ đúng trang sắp hiện
    const uint32_t kt = khoaThan(); int pw[2], tw[2]; bool co[2] = {false, false};
    for (int j = 0; j < m.san; ++j) co[j] = (!j || nhanRoi() > 800) && keTrang(j ? -huongLat : huongLat, pw[j], tw[j]);
    const auto khop = [&](const San& x, int j) { return co[j] && x.phan == pw[j] && x.trang == tw[j] && x.khoa == kt; };
    for (int j = 0; j < m.san; ++j) {
      if (!co[j]) continue;
      int i = khop(san[0], j) ? 0 : khop(san[1], j) ? 1 : -1;
      if (i >= 0 && san[i].xong) continue;
      if (i < 0) { i = m.san == 1 || !khop(san[0], 1 - j) ? 0 : 1; San& x = san[i]; x = San(); x.phan = pw[j]; x.trang = tw[j]; x.khoa = kt; x.dong = -1; }
      dungTiepSan(i); return;
    }
    if (m.san > 1 && phan + 1 < s->soPhan() && trang + 2 >= int(lay(phan).trang.size()) && !coPhan(phan + 1) && nhanRoi() > 800) { powerManager.setPowerSaving(false); lay(phan + 1); }
  }
  void dungTiepSan(int i) {
    San& x = san[i]; PhanXep& p = lay(x.phan); const unsigned long t0 = millis();
    powerManager.setPowerSaving(false);
    const int a = p.trang[x.trang], b = x.trang + 1 < int(p.trang.size()) ? p.trang[x.trang + 1] : int(p.dong.size());
    if (x.dong < 0) x.dong = a;
    if (x.dong < b && p.dong[x.dong].loai == Doan::ANH && x.dong > a && nhanRoi() < 800) return;   // giải ảnh lâu: đợi ngơi tay
    if (x.dong >= b) { if (doiSan(i, x.hang, t0 + 7)) { x.xong = true; LOG_DBG("DOC", "dung san phan %d trang %d", x.phan, x.trang); } return; }
    if (!vaoSan(i)) { sanHong = true; return; }
    coSan_ = true;
    if (x.dong == a) to({0, 0, RONG, CAO}, TRANG);
    while (x.dong < b) {
      const DongChu& d = p.dong[x.dong]; if (d.loai == Doan::ANH && nhanRoi() < 800) break;
      veMot(p, x.dong++, x.anh, x.anhPhan, x.anhDoan);
      if (millis() - t0 >= 6) break;
    }
    raSan();
  }
  // Trang đang cần đã dựng sẵn thì đổi khung, không vẽ lại chữ.
  bool laySan(PhanXep& p, int a, int b) {
    if (chDoan >= 0 || ttVe) return false;
    const uint32_t kt = khoaThan();
    for (int i = 0; i < 2; ++i) { San& x = san[i]; if (!x.xong || x.phan != phan || x.trang != trang || x.khoa != kt) continue;
      dungSan_(i, {0, 0, RONG, DINH}, {0, CAO - 98, RONG, 98}); if (x.anhDoan >= 0) { std::swap(anh, x.anh); anhPhan = x.anhPhan; anhDoan = x.anhDoan; }
      x = San(); raNgoai("trang san");
#ifdef SIMULATOR
      if (vaoSan(i)) { to({0, 0, RONG, CAO}, TRANG); for (int j = a; j < b; ++j) veMot(p, j, anh, anhPhan, anhDoan); raSan(); if (!giongSan(i, 0, CAO)) LOG_ERR("DOC", "trang dung san lech"); }
#endif
      for (int j = a; j < b; ++j) if (const DongChu& d = p.dong[j]; d.loai != Doan::ANH) ghiChuMan(d.x, DINH + d.y, k.rong, d.h, boDauKieu(p.doan[d.doan].chu.substr(d.a, d.b - d.a)));
      return true;
    }
    return false;
  }

  // ---- vẽ
  int32_t xTai(const DongChu& d, const std::string& t, uint32_t den) const {
    int32_t x = d.x * 64; uint8_t ki = d.kieu; KieuNet n = net(k, d.loai, ki);
    const char *p = t.c_str() + d.a, *e = t.c_str() + std::min(den, d.b);
    while (p < e) { if (const uint8_t dk = dauKieu(*p)) { ki ^= dk; n = net(k, d.loai, ki); ++p; continue; } const uint32_t m = maTiep(p, e); const Net* g = layNet(n, m); if (g) x += g->tien; if (m == ' ') x += d.gian; }
    return x;
  }
  void veDong(const DongChu& d, const std::string& t, int mau, uint32_t a, uint32_t b) const {
    uint8_t ki = d.kieu; const char *g = t.c_str(), *p = g + d.a, *e = g + d.b; int32_t x = d.x * 64;
    int len, xuong; const KieuNet n0 = net(k, d.loai, 0); thuocDong(n0.f, n0.co, len, xuong);
    const int yg = DINH + d.y + (d.h - len - xuong) / 2 + len;
    while (p < e) {
      if (const uint8_t dk = dauKieu(*p)) { ki ^= dk; ++p; continue; }
      const char* q = p; const bool tr = uint32_t(p - g) >= a && uint32_t(p - g) < b;
      while (q < e && !dauKieu(*q) && (uint32_t(q - g) >= a && uint32_t(q - g) < b) == tr) ++q;
      x = chuTho(x, yg - nang(k, ki), p, int(q - p), net(k, d.loai, ki), tr ? 255 - mau : mau, d.gian);
      p = q;
    }
  }
  std::string tenPhan() {
    PhanXep& p = lay(phan); const DongChu* d = dongDau();
    const int cuoi = trang + 1 < int(p.trang.size()) ? p.dong[p.trang[trang + 1]].doan : int(p.doan.size());
    for (int i = std::min<int>(d ? std::max<int>(d->doan, cuoi - 1) : 0, int(p.doan.size()) - 1); i >= 0; --i) if (p.doan[i].loai >= Doan::TIEU_DE1 && p.doan[i].loai <= Doan::TIEU_DE3) return boDauKieu(p.doan[i].chu);
    return s->soPhan() > 1 ? "Phần " + std::to_string(phan + 1) + " / " + std::to_string(s->soPhan()) : s->ten;
  }
  // Một dòng của trang: ảnh, chỗ đã tô, câu đang nghe, chữ. An, aP, aD: ảnh đang giữ và chỗ của nó.
  void veMot(PhanXep& p, int i, Anh& an, int& aP, int& aD) {
    const DongChu& d = p.dong[i]; const Doan& dd = p.doan[d.doan];
    if (d.loai == Doan::ANH) {
      if (aP != p.phan || aD != d.doan) { an = Anh(); s->anh(dd.chu, k.rong, d.h, an); aP = p.phan; aD = d.doan; }
      const int w = an ? std::min(k.rong, an.w * d.h / std::max(1, an.h)) : k.rong; const O o{(RONG - w) / 2, DINH + d.y, w, d.h};
      if (an) ganAnh(an, o, true); else { tron(o, 14, TRANG, 3); chu(o.x, o.y, "Không mở được ảnh này", K30, DEN, GIUA, o.w, o.h); }
      return;
    }
    const auto duoiChu = [&](uint32_t x, uint32_t y, int day, bool dut) {
      x = std::max(d.a, x); y = std::min(d.b, y); if (x >= y) return;
      const int x0 = xTai(d, dd.chu, x) / 64, x1 = xTai(d, dd.chu, y) / 64, yy = DINH + d.y + d.h - 5;
      if (dut) netDut(x0, yy, x1 - x0, day, 10, 6); else to({x0, yy, x1 - x0, day}, DEN);
    };
    if (gachVe.phan == p.phan && gachVe.doan == d.doan && ttVe) duoiChu(gachVe.a, gachVe.b, 3, false);
    for (const Mui& m : c.mui) if (m.kieu && m.cho == maCho(p.phan, d.doan)) duoiChu(m.le, m.le + uint32_t(m.chu.size()), 5, m.kieu != 1);
    if (d.loai == Doan::TRICH) to({k.le + k.co / 4, DINH + d.y, 4, d.h}, DEN);
    uint32_t ca = 0, cb = 0;
    if (chDoan == d.doan && p.phan == phan) { ca = std::max(d.a, chA); cb = std::min(d.b, chB); if (ca < cb) { const int x0 = xTai(d, dd.chu, ca) / 64, x1 = xTai(d, dd.chu, cb) / 64; to({x0 - 2, DINH + d.y + 2, x1 - x0 + 4, d.h - 4}, DEN); } }
    veDong(d, dd.chu, DEN, ca, cb);
    ghiChuMan(d.x, DINH + d.y, k.rong, d.h, boDauKieu(dd.chu.substr(d.a, d.b - d.a)));
  }
  void veTrang() {
    PhanXep& p = lay(phan);
    if (trang >= int(p.trang.size())) trang = int(p.trang.size()) - 1;
    const int a = p.trang[trang], b = trang + 1 < int(p.trang.size()) ? p.trang[trang + 1] : int(p.dong.size());
    gachVe = gach; phanVe = phan; trangVe = trang;
    if (a >= b || !laySan(p, a, b)) { to({0, 0, RONG, CAO}, TRANG); for (int i = a; i < b; ++i) veMot(p, i, anh, anhPhan, anhDoan); }
    const bool nghe_ = ttGiong() && chDoan < 0; const std::string so_ = std::to_string(trangNay() + 1) + " / " + std::to_string(soTrang());
    const int phai = (dauTrang() ? 110 : 44), rs = nghe_ ? doRong(so_, K30N) + 24 : 0;   // đang nghe thì chân trang là thanh nghe, số trang lên đầu
    chu(44, 16, catVua(s->ten, K30N, RONG - 44 - phai - rs), K30N, DEN, TRAI, 0, 56);
    if (nghe_) chu(44, 16, so_, K30N, DEN, PHAI, RONG - 44 - phai, 56);
    if (dauTrang()) hinh("dau", RONG - 80, 22, 40, DEN, 3);
    if (a >= b) trong_(400, "chu", "Phần này không có chữ", "Sang trang để đọc tiếp.");
    if (nghe_) return;
    const int con = int(p.trang.size()) - 1 - trang; std::string t;
    if (daLat >= 4 && giayLat > 20 && con) t = "Còn " + gioPhut(std::max<uint32_t>(60, giayLat / daLat * con)) + " hết phần";
    else t = con ? "Còn " + std::to_string(con) + " trang hết phần" : "Trang cuối phần";
    chu(44, CAO - 96, t, K30N, DEN, TRAI, 0, 56);
    chu(44, CAO - 96, so_, K30N, DEN, PHAI, RONG - 88, 56);
  }
  // Thanh nghe ở chân trang: lùi một đoạn, dừng hay đọc tiếp, tới một đoạn, tắt hẳn.
  void veThanhNghe() {
    const int w = 652, x = (RONG - w) / 2, y = CAO - 98, h = 88, n = 100, k = 12, g = w - 3 * (n + k);
    nut({0, y - 6, RONG, CAO - y + 6}, [] {});           // bấm trượt giữa hai nút thì không lật trang
    nutTo({x, y, n, h}, "", false, [this] { doiDoan(-1); }, "truoc");
    nutTo({x + n + k, y, g, h}, ttVe == 2 ? "Tạm dừng" : "Đọc tiếp", true, [this] { doiDung(); }, ttVe == 2 ? "dung" : "phat");
    nutTo({x + n + g + 2 * k, y, n, h}, "", false, [this] { doiDoan(1); }, "sau");
    nutTo({x + 2 * n + g + 3 * k, y, n, h}, "", false, [this] { tatGiong(); }, "dong");
  }
  void ve() override {
    ttVe = ttGiong();
    veTrang();
    if (chDoan >= 0) { veChon(); return; }
    const int b = RONG / 4;
    nut({0, 0, b, CAO}, [this] { theo = false; lat(-1); });
    nut({RONG - b, 0, b, CAO}, [this] { theo = false; lat(1); });
    nut({b, 0, RONG - 2 * b, CAO}, [this] { moMenu(); });
    nutChuThich();
    if (ttVe) veThanhNghe();
  }
  // Số chú thích trên trang: chạm vào là mở nội dung ngay tại chỗ.
  void nutChuThich() {
    PhanXep& p = lay(phan); const int a = p.trang[trang], b = trang + 1 < int(p.trang.size()) ? p.trang[trang + 1] : int(p.dong.size());
    for (int i = a; i < b; ++i) {
      const DongChu& d = p.dong[i]; const Doan& dd = p.doan[d.doan]; if (d.loai == Doan::ANH || dd.lien.empty()) continue;
      size_t dem_ = size_t(std::count(dd.chu.begin(), dd.chu.begin() + d.a, '\x03'));
      for (uint32_t u = d.a; u < d.b; ++u) {
        if (dd.chu[u] != 3) continue;
        const size_t cap = dem_++ / 2; if (dem_ % 2 == 0 || cap >= dd.lien.size() || dd.lien[cap].empty()) continue;
        const size_t v = std::min<size_t>(d.b, dd.chu.find('\x03', u + 1));
        const int x = (xTai(d, dd.chu, u) + xTai(d, dd.chu, uint32_t(v))) / 128, y = DINH + d.y + d.h / 2 - k.co / 5, w = 76;
        const std::string l = dd.lien[cap], so_ = dd.chu.substr(u + 1, v - u - 1);
        nut({x - w / 2, y - w / 2, w, w}, [this, l, so_] { moChuThich(l, so_); });
      }
    }
  }
  void moChuThich(const std::string& l, const std::string& so_);
  bool giu(int x, int y) override {
    PhanXep& p = lay(phan); uint32_t a, b; const int i = tuTai(p, x, y, a, b);
    if (i < 0) return true;
    chDoan = p.dong[i].doan; chA = a; chB = b; veLai();
    return true;
  }
  // từ tại điểm chạm
  int tuTai(PhanXep& p, int x, int y, uint32_t& a, uint32_t& b) {
    const int d0 = p.trang[trang], d1 = trang + 1 < int(p.trang.size()) ? p.trang[trang + 1] : int(p.dong.size());
    for (int i = d0; i < d1; ++i) {
      const DongChu& d = p.dong[i];
      if (d.loai == Doan::ANH || y < DINH + d.y || y >= DINH + d.y + d.h) continue;
      const std::string& t = p.doan[d.doan].chu;
      uint32_t u = d.a;
      while (u < d.b) {
        while (u < d.b && (t[u] == ' ' || t[u] == 3)) ++u;
        uint32_t v = u; while (v < d.b && t[v] != ' ' && t[v] != 3) ++v;
        if (u < v && x < xTai(d, t, v) / 64 + 6) { if (x < xTai(d, t, u) / 64 - 40) return -1; a = u; b = v; gotTu(t, a, b); return a < b ? i : -1; }
        u = v;
      }
    }
    return -1;
  }
  static void gotTu(const std::string& t, uint32_t& a, uint32_t& b) {
    const auto dau = [](uint32_t m) { return m < 48 || (m > 57 && m < 65) || (m > 90 && m < 97) || (m > 122 && m < 0xC0) || (m >= 0x2010 && m < 0x2070) || m == 0x2026; };
    while (a < b) { const char* p = t.c_str() + a; const char* q = p; if (!dau(maTiep(q, t.c_str() + b))) break; a += uint32_t(q - p); }
    while (b > a) { uint32_t i = b - 1; while (i > a && (uint8_t(t[i]) & 0xC0) == 0x80) --i; const char* q = t.c_str() + i; if (!dau(maTiep(q, t.c_str() + b))) break; b = i; }
  }
  bool cham(int x, int y) override { if (chDoan >= 0) noiChon(x, y); return true; }
  void veChon() {
    PhanXep& p = lay(phan); const std::string& t = p.doan[chDoan].chu;
    const std::string tc = boDauKieu(t.substr(chA, chB - chA));
    int yc = 0; for (const DongChu& d : p.dong) if (d.doan == chDoan && d.a < chB && d.b > chA) yc = d.y;
    // chạm chữ khác để nới vùng chọn; chạm ngoài chữ để bỏ
    const bool thap = RONG > CAO;                                          // khổ ngang: hộp thấp hơn một dòng để không che chữ đang chọn
    const bool duoiDay = DINH + yc < (thap ? 298 : CAO - 400);
    const int cao = thap ? 282 : 330; const O o{16, duoiDay ? CAO - 16 - cao : 16, RONG - 32, cao};
    tron(o, 36, TRANG, 4); nut(o, [] {});
    std::vector<std::string> l; nganDong("“" + tc + "”", KieuNet{LT, 36}, o.w - 56, thap ? 1 : 2, l);
    for (size_t i = 0; i < l.size(); ++i) chu(o.x + 28, o.y + 22 + int(i) * 48, l[i], KieuNet{LT, 36}, DEN, TRAI, 0, 48);
    const int y = o.y + (thap ? 94 : 142); const int soO = CO_AI ? 5 : 4; int viTri = 0; const auto cx = [&] { return o.x + 28 + (o.w - 56) * (2 * viTri++ + 1) / (2 * soO); };
    const uint32_t cho = maCho(phan, chDoan);
    ap(cx(), y, 105, "dich", "Tra, dịch", [this, tc, t] { boChon(); moTra(tc, boDauKieu(t), s->ten + ", tr. " + std::to_string(trangNay() + 1)); }, false, 56);
    ap(cx(), y, 105, "but", daTo() ? "Bỏ tô" : "Tô", [this, tc, t, cho] { if (!daTo(true)) c.mui.push_back({t.substr(chA, chB - chA), "", cho, bayGio(), 1, chA}); luuCho(c); boChon(); }, false, 56);
    ap(cx(), y, 105, "sua", "Ghi chú", [this, t, cho] { const uint32_t a = chA; const std::string g = t.substr(chA, chB - chA); boChon(); goChu("Ghi chú", "", [this, a, g, cho](const std::string& gc) { if (gc.empty()) return; c.mui.push_back({g, gc, cho, bayGio(), 2, a}); luuCho(c); veLai(); }); }, false, 56);
    if (CO_AI) ap(cx(), y, 105, "hoi", "Hỏi AI", [this, tc, t] { boChon(); moHoi(s->ten, tc.size() > 60 ? tc : boDauKieu(t)); }, false, 56);
    ap(cx(), y, 105, "nghe", "Nghe", [this, cho] { boChon(); batNghe(cho); }, false, 56);
  }
  bool daTo(bool bo = false) { for (auto i = c.mui.begin(); i != c.mui.end(); ++i) if (i->kieu && i->cho == maCho(phan, chDoan) && i->le < chB && i->le + i->chu.size() > chA) { if (bo) c.mui.erase(i); return true; } return false; }
  void boChon() { chDoan = -1; veLai(); }
  void noiChon(int x, int y) {
    PhanXep& p = lay(phan); uint32_t a, b; const int i = tuTai(p, x, y, a, b);
    if (i < 0) { boChon(); return; }
    const int d = p.dong[i].doan;
    if (d == chDoan) { if (a >= chA && b <= chB && !(a == chA && b == chB)) { if (a - chA < chB - b) chA = a; else chB = b; } else { chA = std::min(chA, a); chB = std::max(chB, b); } }
    else { chDoan = d; chA = a; chB = b; }
    veLai();
  }
  void batNghe(uint32_t cho) {
    boSan(); dangLam("Đang mở giọng đọc…");
    if (docTu(*s, duong, s->ten, cho)) { theo = true; khoaTheo = ~0ull; nghe::sachHet = docPhanKe; } else { const std::string l = nghe::loi(); bao(l.empty() ? "Từ đây tới cuối không có chữ để đọc" : l); }
    veLai();
  }
  // ---- dấu trang
  bool dauTrang() { uint32_t le; const uint32_t c0 = choNay(&le); PhanXep& p = lay(phan); uint32_t c1 = maCho(phan + 1, 0), l1 = 0; if (trang + 1 < int(p.trang.size())) { const DongChu& d = p.dong[p.trang[trang + 1]]; c1 = maCho(phan, d.doan); l1 = d.a; }
    for (const Mui& m : c.mui) if (!m.kieu && (m.cho > c0 || (m.cho == c0 && m.le >= le)) && (m.cho < c1 || (m.cho == c1 && m.le < l1))) return true; return false; }
  void doiDau() {
    if (dauTrang()) { uint32_t le; const uint32_t c0 = choNay(&le); c.mui.erase(std::remove_if(c.mui.begin(), c.mui.end(), [&](const Mui& m) { if (m.kieu) return false; const uint32_t p = m.cho >> 20; return int(p) == phan && trangCua(lay(phan), int(m.cho & 0xFFFFF), m.le) == trang; }), c.mui.end()); (void)c0; bao("Đã bỏ dấu trang"); }
    else { uint32_t le; const uint32_t cho = choNay(&le); const DongChu* d = dongDau(); std::string t = d ? boDauKieu(lay(phan).doan[d->doan].chu.substr(d->a)) : ""; if (t.size() > 90) { size_t e = 90; while (e && (uint8_t(t[e]) & 0xC0) == 0x80) --e; t.resize(e); } c.mui.push_back({t, "", cho, bayGio(), 0, le}); bao("Đã đánh dấu trang này"); }
    luuCho(c); veLai();
  }
  void moMenu();
  void moMucLuc(int tab);
  void timChu();
};

struct ManMenuDoc : ManHinh {
  ManDoc& d; explicit ManMenuDoc(ManDoc& x) : d(x) {}
  const char* ten() override { return "chumenu"; } bool ngang() override { return true; }
  bool trenNen() override { return true; }
  void nhay(int t) { const int n = d.soTrang(); if (t < 0 || t >= n) { int c = d.trangNay(); if (!sangTrang(c, n, t - c)) return; t = c; } d.toiTrang(t); veLai(); }
  bool phim(Phim p, bool giu) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; nhay(d.trangNay() + (p == Phim::SAU ? 1 : -1) * (giu ? 10 : 1)); return true; }
  bool vuot(int h) override { if (h == 3) lui(); return true; }
  void ve() override {
    nut({0, 0, RONG, CAO}, [] { lui(); });
    to({0, 0, RONG, 76}, TRANG); tt();
    const O o = lop(594);
    chu(o.x, o.y, catVua(d.tenPhan(), K34B, o.w), K34B, DEN, TRAI, 0, 44);
    KBuoc k; k.so = std::to_string(d.trangNay() + 1); k.sau = "/ " + std::to_string(d.soTrang()); k.coSo = 48; k.tru = "−10"; k.cong = "+10"; k.coTru = k.coCong = 40; k.rongNut = 112;
    k.giua = [this] { goChu("Đến trang (1 tới " + std::to_string(d.soTrang()) + ")", "", [this](const std::string& s) { const int t = atoi(s.c_str()); if (t > 0) { d.toiTrang(t - 1); veLai(); } }); };
    buoc({o.x, o.y + 60, o.w, 112}, k, [this](int n) { nhay(d.trangNay() + (abs(n) > 1 ? n * 10 : n * 10)); });
    KBuoc a; a.so = std::to_string(cd.co); a.coSo = 48; a.tru = a.cong = "A"; a.coTru = 32; a.coCong = 56; a.rongNut = 105; a.hetTru = cd.co <= 30; a.hetCong = cd.co >= 64;
    const int xc = cd.trai ? o.p() - 326 : o.x, xn = cd.trai ? o.x : o.x + 342;
    buoc({xc, o.y + 188, 326, 112}, a, [this](int n) { cd.co = std::max(30, std::min(64, cd.co + (n > 0 ? 4 : -4))); hoanCaiDat(); d.vao(); veLai(); });
    // Giọng đang theo trang này: dừng hay đọc tiếp. Đã tự lật sang chỗ khác: đọc lại từ trang đang xem.
    const int g = d.theo ? d.ttGiong() : 0;
    nutTo({xn, o.y + 188, o.w - 342, 112}, g == 2 ? "Tạm dừng" : g ? "Đọc tiếp" : d.coGiong() ? "Đọc từ đây" : "Nghe", true, [this, g] { lui(); if (g) d.doiDung(); else d.batNghe(d.choNay()); }, g == 2 ? "dung" : g ? "phat" : "nghe", 32);
    const bool pdf = d.s->loai == L_PDF; const int n = pdf ? 5 : 4, y = o.y + 330; int i = 0;
    const auto cx = [&] { const int x = o.x + o.w * (2 * i + 1) / (2 * n); ++i; return x; };
    ap(cx(), y, 105, "mucluc", "Mục lục", [this] { lui(); d.moMucLuc(0); }, false, 56);
    ap(cx(), y, 105, "tim", "Tìm", [this] { lui(); d.timChu(); }, false, 56);
    ap(cx(), y, 105, "phong", pdf ? "Chữ" : "Kiểu chữ", [] { lui(); moCaiDatChu(); }, false, 56);
    if (pdf) ap(cx(), y, 105, "trang", "Gốc", [this] { d.roi(); goc(); }, false, 56);
    ap(cx(), y, 105, "dau", d.dauTrang() ? "Bỏ dấu" : "Đánh dấu", [this] { lui(); d.doiDau(); }, false, 56);
    chu(o.x, o.d() - 52, "Giữ vào chữ để tra, tô hay ghi chú", K30, DEN, GIUA, o.w, 40);
  }
  void goc();
};
void ManDoc::moMenu() { kg::mo(new ManMenuDoc(*this)); }

// Nội dung một chú thích, trồi lên trên trang đang đọc. Dài thì chia trang.
struct ManChuThich : ManHinh {
  std::string td; std::vector<std::string> l; int trang = 0, moi = 1, dg = 50, rong = 0; KieuNet n;
  ManChuThich(const std::string& t, const std::string& nd, const KhuonChu& k) : td(t) {
    n = net(k, Doan::THUONG, 0); dg = k.dong; rong = RONG;
    nganDong(nd, n, RONG - 88, 400, l); moi = std::max(3, std::min(int(l.size()), (CAO * 62 / 100 - 240) / dg));
  }
  const char* ten() override { return "chuthich"; } bool ngang() override { return true; } bool trenNen() override { return true; }
  int tong() const { return std::max(1, (int(l.size()) + moi - 1) / moi); }
  bool sang(int d) override { if (tong() > 1) sangTrang(trang, tong(), d); return true; }
  bool phim(Phim p, bool) override { if (p == Phim::MENU) { lui(); return true; } if (p != Phim::TRUOC && p != Phim::SAU) return false; if (tong() > 1) sangTrang(trang, tong(), p == Phim::SAU ? 1 : -1); else lui(); return true; }
  void ve() override {
    nut({0, 0, RONG, CAO}, [] { lui(); });
    const int cao = 60 + std::min(moi, int(l.size())) * dg + 24 + 105; const O o = lop(cao + 56);
    chu(o.x, o.y, td, K34B, DEN, TRAI, 0, 44);
    for (int i = 0; i < moi && trang * moi + i < int(l.size()); ++i) chu(o.x, o.y + 60 + i * dg, l[trang * moi + i], n, DEN, TRAI, 0, dg);
    const int y = o.d() - 105, w = tong() > 1 ? 190 : o.w;
    if (tong() > 1) nutTrang(O{o.x, y, o.w - w - 16, 105}, trang, tong(), [this](int p) { trang = p; veLai(); });
    nutTo({o.p() - w, y, w, 105}, "Đóng", true, [] { lui(); });
  }
};
void ManDoc::moChuThich(const std::string& l, const std::string& so_) {
  std::string t; if (!s->chuThich(phan, l, t)) { bao("Không tìm thấy chú thích này trong sách"); return; }
  kg::mo(new ManChuThich("Chú thích " + boDauKieu(so_), t, k));
}

struct ManMucLuc : ManHinh {
  ManDoc& d; int tab, trang = 0; std::vector<MucSach> ml; int nay = -1;
  ManMucLuc(ManDoc& x, int t) : d(x), tab(t) { nap(); }
  const char* ten() override { return "mucluc"; }
  void nap() {
    nay = -1; trang = 0;
    if (tab == 0) { ml = d.s->mucLuc(); for (size_t i = 0; i < ml.size(); ++i) if (ml[i].phan < d.phan || (ml[i].phan == d.phan && ml[i].neo.empty() && uint32_t(ml[i].doan) <= (d.choNay() & 0xFFFFF)) || (ml[i].phan == d.phan && nay < 0)) nay = int(i); if (nay >= 0) trang = nay / 7; }
  }
  int so() const { return tab == 0 ? int(ml.size()) : int(d.c.mui.size()); }
  int tong() const { return std::max(1, (so() + 6) / 7); }
  void lat(int k) { sangTrang(trang, tong(), k); } bool sang(int k) override { lat(k); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(catVua(d.s->ten, K44, 460));
    chon({40, 208, 604, 112}, {"Mục lục", "Dấu, ghi chú"}, tab, [this](int i) { tab = i; nap(); veLai(); });
    if (!so()) { trong_(480, tab ? "dau" : "mucluc", tab ? "Chưa có dấu nào" : "Tài liệu không có mục lục", tab ? "Giữ vào chữ để tô hoặc ghi chú, hay bấm Đánh dấu trong menu đọc." : "Dùng Tìm trong menu đọc để tới chỗ cần xem."); return; }
    for (int i = 0; i < 7 && trang * 7 + i < so(); ++i) {
      const int k = trang * 7 + i, y = 332 + i * 102;
      if (tab == 0) hang(y, 102, k == nay ? "dung2" : nullptr, std::string(ml[k].cap * 3, ' ') + ml[k].ten, "", "", [this, k] { MucSach m = ml[k]; dangLam("Đang mở…"); d.s->giaiNeo(m); lui(); d.toiCho(maCho(m.phan, m.doan)); veLai(); });
      else {
        const Mui m = d.c.mui[k];
        hang(y, 102, m.kieu == 0 ? "dau" : m.kieu == 1 ? "but" : "sua", m.kieu == 2 ? m.ghi : boDauKieu(m.chu), m.kieu == 2 ? boDauKieu(m.chu) : m.kieu ? "Đoạn đã tô" : "Dấu trang", "",
             [this, m] { lui(); d.toiCho(m.cho, m.le); veLai(); }, [this, k] { hoiLai("Bỏ mục này?", boDauKieu(d.c.mui[k].chu), "Bỏ", [this, k] { d.c.mui.erase(d.c.mui.begin() + k); luuCho(d.c); veLai(); }); });
      }
    }
    if (tab == 1) {
      const int y = CAO - 137; nutTo({40, y, 604, 105}, "Chép ghi chú ra thẻ", false, [this] {
        std::string t = d.s->ten + "\n\n"; for (const Mui& m : d.c.mui) t += (m.kieu == 0 ? "[Dấu trang] " : m.kieu == 1 ? "[Tô] " : "[Ghi chú] ") + boDauKieu(m.chu) + (m.ghi.empty() ? "" : "\n  → " + m.ghi) + "\n\n";
        std::string f = "/TaiLieu/Ghi chú " + tenDep(d.duong) + ".txt"; bao(ghiTep(f, t) ? "Đã chép vào thư mục TaiLieu" : "Không ghi được ra thẻ"); }, "chep");
      return;
    }
    nutTrang(CAO - 137, trang, tong(), [this](int p) { trang = p; veLai(); });
  }
};
void ManDoc::moMucLuc(int t) { dangLam("Đang đọc mục lục…"); kg::mo(new ManMucLuc(*this, t)); }

void ManDoc::timChu() {
  goChu("Tìm trong tài liệu", "", [this](const std::string& q0) {
    const std::string q = boDau(q0); if (q.size() < 2) return;
    dangLam("Đang tìm “" + q0 + "”…");
    struct K { uint32_t cho; }; auto kq = std::make_shared<std::vector<uint32_t>>(); std::vector<MucChon> ds; std::vector<Doan> v;
    for (int p = 0; p < s->soPhan() && ds.size() < 100; ++p) {
      if (!s->phan(p, v)) continue;
      for (size_t i = 0; i < v.size() && ds.size() < 100; ++i) {
        if (v[i].loai == Doan::ANH) continue;
        const std::string t = boDauKieu(v[i].chu), b = boDau(t); const size_t f = b.find(q);
        if (f == std::string::npos) continue;
        // boDau đổi độ dài byte: dò lại theo số ký tự
        size_t kt = 0; for (size_t x = 0; x < f; ++x) if ((uint8_t(b[x]) & 0xC0) != 0x80) ++kt;
        size_t vt = 0; for (size_t n = 0; vt < t.size(); ++vt) if ((uint8_t(t[vt]) & 0xC0) != 0x80 && n++ == kt) break;
        size_t dau = vt; for (int n = 0; dau > 0 && n < 14;) { --dau; if ((uint8_t(t[dau]) & 0xC0) != 0x80) ++n; }
        MucChon m; m.ten = (dau ? "…" : "") + t.substr(dau, 160); m.phu = "Khoảng trang " + std::to_string(truoc(p) + 1 + int(uint64_t(uoc(p)) * i / std::max<size_t>(1, v.size()))); ds.push_back(m); kq->push_back(maCho(p, int(i)));
      }
      if (nhanRoi() > 0 && p % 8 == 7) dangLam("Đang tìm, " + std::to_string((p + 1) * 100 / s->soPhan()) + "%…");
    }
    chonMot(std::to_string(ds.size()) + (ds.size() >= 100 ? "+" : "") + " chỗ có “" + q0 + "”", ds, -1, [this, kq](int i) { demGiay(); toiCho((*kq)[i]); veLai(); }, "Không thấy chữ này");
  });
}

// ---------------------------------------------------------------- bản gốc PDF
struct ManGoc : ManHinh {
  bool dangDoc() override { return true; } std::string dangMo() override { return duong; }
  std::string duong; std::shared_ptr<Sach> s; ChoDoc c; uint32_t ma = 0;
  int trang = 0, muc = 0; float x = 0, y = 0; Anh a; int aT = -1; float aX = -1, aY = -1; int aM = -1, aR = 0; uint32_t luc = 0; std::string canh;
  bool nenMenu = false;
  const char* ten() override { return "goc"; } bool ngang() override { return true; }
  float khoW = 595, khoH = 842;
  // Khung ngang: trang đứng vừa bề ngang rồi đi xuống từng nấc, không thu cả trang cho lọt chiều thấp.
  static int cao() { return CAO - 86; }
  float vuaMan() const { return RONG > CAO ? RONG / khoW : std::min(RONG / khoW, cao() / khoH); }
  float phong_() const { static const float Z[4] = {1, 1.5f, 2, 3}; return Z[muc]; }
  // cỡ vùng nhìn, tính theo phần của trang
  void vung(float& w, float& h) const {
    const float vua = vuaMan() * phong_();
    w = std::min(1.f, RONG / (khoW * vua)); h = std::min(1.f, cao() / (khoH * vua));
  }
  void kep() { float w, h; vung(w, h); x = std::max(0.f, std::min(1 - w, x)); y = std::max(0.f, std::min(1 - h, y)); }
  void toi(int t) { t = std::max(0, std::min(s->pdf.soTrang() - 1, t)); if (t != trang) { dem(); trang = t; } s->pdf.khoTrang(trang, khoW, khoH); if (khoW <= 0 || khoH <= 0) { khoW = 595; khoH = 842; } y = 0; kep(); veLai(); }
  void lat(int d) {
    float w, h; vung(w, h);
    // phóng to thì đi hết trang từ trên xuống, trái sang phải rồi mới sang trang
    const bool phong = w < .995f || h < .995f;
    if (phong && d > 0) { if (y + h < .995f) { y += h * .92f; kep(); veLai(); return; } if (x + w < .995f) { x += w * .92f; y = 0; kep(); veLai(); return; } }
    if (phong && d < 0) { if (y > .005f) { y -= h * .92f; kep(); veLai(); return; } if (x > .005f) { x -= w * .92f; y = 1; kep(); veLai(); return; } }
    if (trang + d < 0) { bao("Đang ở trang đầu"); return; }
    if (trang + d >= s->pdf.soTrang()) { bao("Đã hết tài liệu"); c.xong = true; return; }
    const float yx = d < 0 ? 1.f : 0.f; toi(trang + d); if (phong) { x = d < 0 ? 1.f : 0.f; y = yx; kep(); }
  }
  void dem() { const uint32_t t = millis() / 1000; if (luc) { const uint32_t g = std::min<uint32_t>(120, t - luc); c.giay += g; ghiDoc(g); } luc = t; }
  void luu() { c.ma = ma; c.cho = trang; c.le = ~0u; c.trang = trang; c.tong = s->pdf.soTrang(); c.gan = bayGio(); if (trang + 1 >= int(c.tong)) c.xong = true; luuCho(c); Gan g; g.ma = ma; g.duong = duong; g.ten = s->ten; g.loai = L_PDF; g.trang = c.trang; g.tong = c.tong; ghiGan(g); }
  void vao() override { luc = millis() / 1000; kep(); }
  void roi() override { dem(); luc = 0; luu(); }
  bool phim(Phim p, bool giu) override { if (p == Phim::MENU && !giu) { moMenu(); return true; } if (p != Phim::TRUOC && p != Phim::SAU) return false; if (giu) nhay(p == Phim::SAU ? 10 : -10); else lat(p == Phim::SAU ? 1 : -1); return true; }
  void nhay(int k) { int t = trang; if (sangTrang(t, s->pdf.soTrang(), k)) toi(t); }
  bool vuot(int h) override {
    if (!muc) { lat(h == 0 || h == 2 ? 1 : -1); return true; }
    float w, k; vung(w, k); const float x0 = x, y0 = y;
    if (h == 0) x += w * .7f; else if (h == 1) x -= w * .7f; else if (h == 2) y += k * .7f; else y -= k * .7f;
    kep(); if (x == x0 && y == y0) lat(h == 0 || h == 2 ? 1 : -1); else veLai(); return true;
  }
  void datMuc(int m) { m = std::max(0, std::min(3, m)); if (m == muc) return; float w, h, w2, h2; vung(w, h); muc = m; vung(w2, h2); x += (w - w2) / 2; y += muc && w2 < w ? 0 : (h - h2) / 2; kep(); veLai(); }
  bool chum(float f) override { datMuc(muc + (f > 1 ? 1 : -1)); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG);
    if (aT != trang || aX != x || aY != y || aM != muc || aR != RONG) {
      float w, h; vung(w, h);
      const float vua = vuaMan() * phong_(); const int rong = std::max(16, std::min(RONG, int(std::lround(w * khoW * vua))));
      a = Anh(); s->pdf.veTrang(trang, a, rong, x, y, x + w, y + h); canh = s->pdf.canhBao(); aT = trang; aX = x; aY = y; aM = muc; aR = RONG;
    }
    if (a) ganAnh(a, {(RONG - a.w) / 2, std::max(0, (cao() - a.h) / 2), a.w, a.h}, true);
    else trong_(400, "trang", "Chưa vẽ được trang này", canh.empty() ? "Trang bị hỏng hoặc dùng kiểu ảnh máy chưa đọc được." : canh);
    chu(44, CAO - 70, catVua(canh.empty() || !a ? s->ten : canh, K30N, RONG - 264), K30N, DEN, TRAI, 0, 56);
    chu(44, CAO - 70, std::to_string(trang + 1) + " / " + std::to_string(s->pdf.soTrang()), K30N, DEN, PHAI, RONG - 88, 56);
    const int b = RONG / 4; nut({0, 0, b, CAO}, [this] { lat(-1); }); nut({RONG - b, 0, b, CAO}, [this] { lat(1); }); nut({b, 0, RONG - 2 * b, CAO}, [this] { moMenu(); });
  }
  void moMenu();
};
struct ManMenuGoc : ManHinh {
  ManGoc& d; explicit ManMenuGoc(ManGoc& x) : d(x) {}
  const char* ten() override { return "gocmenu"; } bool ngang() override { return true; }
  bool trenNen() override { return true; }
  bool phim(Phim p, bool giu) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; d.nhay((p == Phim::SAU ? 1 : -1) * (giu ? 10 : 1)); return true; }
  bool vuot(int h) override { if (h == 3) lui(); return true; }
  void ve() override {
    nut({0, 0, RONG, CAO}, [] { lui(); });
    to({0, 0, RONG, 76}, TRANG); tt();
    const O o = lop(478);
    chu(o.x, o.y, catVua(d.s->ten, K34B, o.w), K34B, DEN, TRAI, 0, 44);
    KBuoc k; k.so = std::to_string(d.trang + 1); k.sau = "/ " + std::to_string(d.s->pdf.soTrang()); k.coSo = 48; k.tru = "−10"; k.cong = "+10"; k.coTru = k.coCong = 40; k.rongNut = 112;
    k.giua = [this] { goChu("Đến trang (1 tới " + std::to_string(d.s->pdf.soTrang()) + ")", "", [this](const std::string& s) { const int t = atoi(s.c_str()); if (t > 0) d.toi(t - 1); }); };
    buoc({o.x, o.y + 60, o.w, 112}, k, [this](int n) { d.nhay(n > 0 ? 10 : -10); });
    chon({o.x, o.y + 188, o.w, 112}, {RONG > CAO ? "Vừa ngang" : "Cả trang", "1,5×", "2×", "3×"}, d.muc, [this](int i) { d.datMuc(i); veLai(); });
    nutTo({o.x, o.y + 316, (o.w - 16) / 2, 112}, "Mục lục", false, [this] { lui(); std::vector<MucChon> ds; auto t = std::make_shared<std::vector<int>>(); for (const auto& m : d.s->mucLuc()) { MucChon c; c.ten = std::string(m.cap * 3, ' ') + m.ten; const int tr = m.neo.empty() ? m.phan * PDF_GOP : atoi(m.neo.c_str() + 6); c.gt = std::to_string(tr + 1); ds.push_back(c); t->push_back(tr); } chonMot("Mục lục", ds, -1, [this, t](int i) { d.toi((*t)[i]); }, "Tài liệu không có mục lục"); }, "mucluc");
    nutTo({o.x + (o.w + 16) / 2, o.y + 316, (o.w - 16) / 2, 112}, "Dạng chữ", true, [this] { dangChu(); }, "chu");
  }
  void dangChu() {
    const std::string dg = d.duong; const uint32_t cho = maCho(d.trang / PDF_GOP, 0);
    std::vector<Doan> v; int i = 0; if (d.s->phan(d.trang / PDF_GOP, v)) { for (size_t j = 0; j < v.size(); ++j) if (int(v[j].trangGoc) >= d.trang) { i = int(j); break; } }
    bool co = false; for (const auto& x : v) co |= x.loai != Doan::ANH;
    if (!co) { bao("Trang này là ảnh chụp, không có chữ để tách"); return; }
    lui(); lui(); moTaiLieu(dg, cho | uint32_t(i));
  }
};
void ManGoc::moMenu() { kg::mo(new ManMenuGoc(*this)); }
void moGoc(const std::string& duong, std::shared_ptr<Sach> s, uint32_t ma, const ChoDoc& c, int trang) {
  auto* m = new ManGoc; m->duong = duong; m->s = std::move(s); m->ma = ma; m->c = c; m->trang = std::max(0, std::min(m->s->pdf.soTrang() - 1, trang)); m->s->pdf.khoTrang(m->trang, m->khoW, m->khoH); if (m->khoW <= 0 || m->khoH <= 0) { m->khoW = 595; m->khoH = 842; }
  mo(m); m->luu();
  xemMayKhac(duong, m->trang * 1000 / std::max(1, m->s->pdf.soTrang()), [m](int k) { m->toi(m->s->pdf.soTrang() * k / 1000); m->luu(); });
}
void ManMenuDoc::goc() {
  const DongChu* x = d.dongDau(); const int t = x ? int(d.lay(d.phan).doan[x->doan].trangGoc) : d.phan * PDF_GOP;
  const std::string dg = d.duong; auto s = d.s; const uint32_t ma = d.ma; const ChoDoc c = d.c; lui(); lui(); moGoc(dg, s, ma, c, t);
}
}  // namespace

void xemMayKhac(const std::string& duong, int pn, std::function<void(int)> toi) {
  if (!cd.sync || !mang::dongBoDuoc(loaiTep(duong)) || !(mang::dangNoi() || mang::dangNghi())) return;
  if (mang::dangNghi()) { veNgay(); dangLam("Đang nối Wi-Fi…"); if (!mang::noiSan(nullptr)) { mang::hoanNoi(60000); veLai(); return; } }
  veNgay(); dangLam("Đang xem chỗ đọc ở máy khác…"); std::string may; const int k = mang::nhanCho(duong, may); veLai();
  if (k < 0 || abs(k - pn) < 15) return;
  hoiLai(may + " đọc tới " + std::to_string(k / 10) + "%", "Máy này đang ở " + std::to_string(pn / 10) + "%. Nhảy tới chỗ đọc ở " + may + "?", "Tới " + std::to_string(k / 10) + "%", [toi, k] { toi(k); }, "Ở lại");
}
void moTaiLieu(const std::string& duong, uint32_t cho) {
  if (biKhoa(duong)) { quaKhoa([duong, cho] { moTaiLieu(duong, cho); }); return; }
  dangLam("Đang mở " + tenHien(tenDep(duong)) + "…");
  auto* m = new ManDoc; m->duong = duong;
  std::string l;
  if (loaiTep(duong) == L_PDF && cho == ~0u) {
    auto s = std::make_shared<Sach>(); uint32_t ma = 0; ChoDoc c; { NguonTep g; if (g.mo(duong)) ma = maTep(g); }
    if (!s->mo(duong, l)) { delete m; veLai(); hoiLai("Không mở được tài liệu", l, "Đã rõ", nullptr, "Đóng"); return; }
    const bool cu = docCho(ma, c); bool goc = cu && c.le == ~0u;
    if (!cu || (!c.cho && !c.le)) { std::vector<Doan> v; s->phan(0, v); size_t n = 0; for (const auto& d : v) if (d.loai != Doan::ANH) n += d.chu.size(); goc = n < 200; }
    if (goc) { delete m; if (!c.batDau) c.batDau = bayGio(); moGoc(duong, s, ma, c, c.le == ~0u ? int(c.cho) : 0); return; }
  }
  if (!m->mo_(l, cho)) { delete m; veLai(); hoiLai("Không mở được tài liệu", l, "Đã rõ", nullptr, "Đóng"); return; }
  if (nghe::laGiong() && nghe::duong() == duong) m->theo = true;
  mo(m); m->luu();
  if (cho == ~0u) xemMayKhac(duong, m->trangNay() * 1000 / std::max(1, m->soTrang()), [m](int k) { m->toiTrang(m->soTrang() * k / 1000); m->luu(); veLai(); });
}
void moNgheTaiLieu(const std::string& duong) {
  moTaiLieu(duong);
  ManHinh* t = tren();
  if (t && !strcmp(t->ten(), "goc")) {  // PDF đang mở ở bản gốc: có chữ thì chuyển sang bản chữ, không thì nói rõ
    auto* g = static_cast<ManGoc*>(t); std::vector<Doan> v; g->s->phan(g->trang, v); size_t n = 0; for (const auto& d : v) if (d.loai != Doan::ANH) n += d.chu.size();
    if (!n) { bao("Trang này là ảnh, không có chữ để đọc thành tiếng"); return; }
    const uint32_t cho = maCho(g->trang, 0); lui(); moTaiLieu(duong, cho); t = tren();
  }
  if (t && !strcmp(t->ten(), "chu")) { auto* m = static_cast<ManDoc*>(t); m->batNghe(m->choNay()); }
}
}  // namespace kg
