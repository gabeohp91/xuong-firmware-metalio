// Bìa, gói CBZ.
#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <list>

#include "kg_pdf.h"
#include "kg_sach.h"
#include "kg_truyen.h"
#include "kg_ve.h"

namespace kg {
bool laAnh(const std::string& t) { return loaiTep(t) == L_ANH; }
bool GoiTranh::mo(const std::string& d, std::string& loi) {
  trang.clear();
  if (!tep.mo(d)) { loi = "Không mở được tệp. Có thể tệp đã bị chuyển hoặc xoá."; return false; }
  if (!zip.mo(&tep)) { loi = "Tệp truyện bị hỏng hoặc chép chưa xong."; return false; }
  const auto& m = zip.muc();
  for (int i = 0; i < int(m.size()); ++i) if (laAnh(m[i].ten) && m[i].ten.find("__MACOSX") == std::string::npos) trang.push_back(i);
  std::sort(trang.begin(), trang.end(), [&](int a, int b) { return xepTuNhien(m[a].ten, m[b].ten); });
  if (trang.empty()) { loi = "Trong tệp không có trang ảnh JPG hay PNG nào."; return false; }
  return true;
}
bool GoiTranh::giai(int i, int w, int h, Anh& ra, bool phu, bool (*dl)()) {
  if (i < 0 || i >= so()) return false;
  uint32_t cho = 0;
  const MucZip& m = zip.muc()[trang[i]];
  std::string l;
  bool ok;
  if (m.kieu == 0 && zip.chuaNen(trang[i], cho)) { NguonKhuc g(tep, cho, m.usize); ok = giaiAnh(g, w, h, ra, phu, dl, &l); }
  else { Khoi k; if (!zip.doc(trang[i], k)) { LOG_ERR("TRUYEN", "khong giai nen duoc trang %d", i); return false; } NguonNho g(k.p, uint32_t(k.n)); ok = giaiAnh(g, w, h, ra, phu, dl, &l); }
  if (!ok && !(dl && dl())) LOG_ERR("TRUYEN", "trang %d: %s", i, l.c_str());
  return ok;
}

bool anhTo(const std::string& d, Loai l, Anh& ra, int w, int h) {
  if (l == L_ANH) { NguonTep g; return g.mo(d) && giaiAnh(g, w, h, ra, true); }
  if (l == L_CBZ) {
    const std::string b = thuMucCha(d) + "/bia.jpg";
    if (thuMucCha(d) != TRUYEN && Storage.exists(b.c_str())) { NguonTep g; if (g.mo(b) && giaiAnh(g, w, h, ra, true)) return true; }
    GoiTranh t; std::string e; return t.mo(d, e) && t.giai(0, w, h, ra, true);
  }
  if (l == L_EPUB) return biaEpub(d, w, h, ra);
  if (l == L_PDF) {
    NguonTep g; Pdf p; std::string e; float a, b;
    if (!g.mo(d) || !p.mo(&g, e) || !p.khoTrang(0, a, b) || a <= 0) return false;
    Anh t;
    const float tl = std::max(w / a, h / b);
    // phủ kín khung như bìa truyện
    const float px = w / (a * tl), py = h / (b * tl);
    return p.veTrang(0, ra, w, .5f - px / 2, .5f - py / 2, .5f + px / 2, .5f + py / 2);
  }
  return false;
}

namespace {
struct DemBia { uint32_t ma; bool co; Anh a; };
std::list<DemBia> dem;
}  // namespace
void xoaDemBia() { dem.clear(); }
const Anh* bia(uint32_t ma, const std::string& d, Loai l) {
  for (auto i = dem.begin(); i != dem.end(); ++i) if (i->ma == ma) { dem.splice(dem.begin(), dem, i); return dem.front().co ? &dem.front().a : nullptr; }
  if (l == L_DOCX || l == L_TXT || l == L_MP3 || l == L_WAV) return nullptr;
  char t[48]; snprintf(t, sizeof(t), "/.may/bia/%02x", unsigned(ma >> 24));
  const std::string thu = t; snprintf(t, sizeof(t), "/%06x.bin", unsigned(ma & 0xFFFFFF));
  const std::string tep = thu + t;
  dem.push_front({ma, false, Anh()});
  if (dem.size() > 24) dem.pop_back();
  DemBia& b = dem.front();
  {
    NguonTep g;
    if (Storage.exists(tep.c_str()) && g.mo(tep)) {
      if (g.co() == 1) return nullptr;  // đã biết là không có bìa
      if (g.co() == uint32_t(BIA_W * BIA_H) && b.a.cap(BIA_W, BIA_H) && g.doc(0, b.a.d.p, g.co()) == g.co()) { b.co = true; return &b.a; }
    }
  }
  b.co = anhTo(d, l, b.a, BIA_W, BIA_H) && b.a;
  if (b.co) raiHat(b.a);
  Storage.mkdir(thu.c_str());
  HalFile f;
  if (Storage.openFileForWrite("BIA", tep, f)) { if (b.co) f.write(b.a.d.p, size_t(b.a.w) * b.a.h); else f.write(uint8_t(0)); }
  return b.co ? &b.a : nullptr;
}
const Anh* biaBo(const Bo& b) { return b.tap.empty() ? nullptr : bia(b.tap[0].ma, b.tap[0].duong, b.tap[0].loai); }
}  // namespace kg
