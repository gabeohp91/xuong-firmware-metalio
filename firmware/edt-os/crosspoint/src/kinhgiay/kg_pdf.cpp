// Mặt ngoài của trình đọc PDF: cây trang, khổ trang, mục lục, tiêu đề.
#include "kg_pdf_noi.h"

#include <algorithm>

namespace kg {
namespace pdf {
namespace {
// Lập danh sách trang. Nút có Count bằng số con thì mọi con đều là trang, khỏi phải đọc từng con.
void demTrang(Than& t) {
  t.trang.n = 0;
  Vung v(1 << 20);
  const Gt goc = t.tep.giai(t.tep.goc, v);
  const Gt* pg = goc.tim("Pages");
  if (!pg || pg->k != K_REF) return;
  const uint32_t nDT = t.tep.soLon();
  Khoi da(nDT / 8 + 1);  // nút đã ghé, chống vòng lặp
  if (!da) return;
  std::memset(da.p, 0, da.n);
  Mang<uint32_t> ngan;
  ngan.them(uint32_t(pg->i));
  while (ngan.n && t.trang.n < TRANG_MAX) {
    const uint32_t so = ngan[--ngan.n];
    if (so >= nDT || (da.p[so >> 3] >> (so & 7) & 1)) continue;
    da.p[so >> 3] = uint8_t(da.p[so >> 3] | 1u << (so & 7));
    v.xoa();
    Gt d;
    if (!t.tep.nap(so, d, v) || !d.td()) continue;
    const Gt kids = t.tep.lay(d, "Kids", v);
    if (kids.k != K_MANG) {
      const Gt ty = t.tep.lay(d, "Type", v);
      if (ty.k != K_TEN || ty.ten("Page")) t.trang.them(so);
      continue;
    }
    const int dem = t.tep.lay(d, "Count", v).ng(-1);
    bool phang = dem > 8 && uint32_t(dem) == kids.n;
    for (uint32_t k = 0; phang && k < kids.n; k += kids.n - 1) {
      const Gt x = t.tep.o(kids, k, v);
      if (kids.g[k].k != K_REF || !x.td() || x.tim("Kids")) phang = false;
    }
    if (phang) { for (uint32_t k = 0; k < kids.n && t.trang.n < TRANG_MAX; k++) if (kids.g[k].k == K_REF) t.trang.them(uint32_t(kids.g[k].i)); }
    else {
      const uint32_t moc = ngan.n;
      for (uint32_t k = 0; k < kids.n && ngan.n < 200000; k++) if (kids.g[k].k == K_REF && kids.g[k].i > 0) ngan.them(uint32_t(kids.g[k].i));
      std::reverse(ngan.p + moc, ngan.p + ngan.n);
    }
  }
  t.trang.gon();
}
void timTrang(Than& t) {  // cây trang hỏng: nhặt mọi đối tượng /Type /Page theo số hiệu
  t.trang.n = 0;
  Vung v(1 << 20);
  for (uint32_t so = 1; so < t.tep.soLon() && t.trang.n < TRANG_MAX; so++) {
    if (!t.tep.coDT(so)) continue;
    v.xoa();
    Gt d;
    if (!t.tep.nap(so, d, v)) continue;
    const Gt* ty = d.tim("Type");
    if (d.k == K_TUDIEN && ty && ty->ten("Page")) t.trang.them(so);
  }
}
void napLop(Than& t) {  // các lớp nội dung đang tắt
  Vung v(1 << 19);
  const Gt oc = t.tep.lay(t.tep.giai(t.tep.goc, v), "OCProperties", v), d = t.tep.lay(oc, "D", v);
  const Gt tat = t.tep.lay(d, "OFF", v), bat = t.tep.lay(d, "ON", v);
  if (tat.k == K_MANG) for (uint32_t i = 0; i < tat.n && i < 500; i++) if (tat.g[i].k == K_REF) t.ocTat.them(uint32_t(tat.g[i].i));
  if (t.tep.lay(d, "BaseState", v).ten("OFF")) {
    const Gt het = t.tep.lay(oc, "OCGs", v);
    for (uint32_t i = 0; het.k == K_MANG && i < het.n && i < 500; i++) {
      bool co = false;
      for (uint32_t j = 0; bat.k == K_MANG && j < bat.n; j++) if (bat.g[j].k == K_REF && bat.g[j].i == het.g[i].i) co = true;
      if (!co && het.g[i].k == K_REF) t.ocTat.them(uint32_t(het.g[i].i));
    }
  }
}

// ---------------------------------------------------------------- mục lục
struct DocMucLuc {
  Than& t;
  std::vector<MucLuc>& ra;
  struct Cap { uint32_t so, i; };
  Mang<Cap> tra;     // số hiệu trang -> thứ tự
  uint32_t dem = 0;
  Gt ten, tenCu;     // cây tên, từ điển Dests đời cũ
  Vung& v;
  DocMucLuc(Than& th, std::vector<MucLuc>& r, Vung& vu) : t(th), ra(r), v(vu) {}

  int trangCua(uint32_t so) const {
    uint32_t a = 0, b = tra.n;
    while (a < b) { const uint32_t g = (a + b) / 2; if (tra[g].so < so) a = g + 1; else b = g; }
    return a < tra.n && tra[a].so == so ? int(tra[a].i) : -1;
  }
  static int soSanh(const Gt& a, const Gt& b) {
    const int c = std::memcmp(a.s, b.s, a.n < b.n ? a.n : b.n);
    return c ? c : a.n < b.n ? -1 : a.n > b.n;
  }
  Gt timTen(const Gt& nut, const Gt& k, int sau, Vung& vt) {
    if (sau > 12 || !nut.td()) return Gt();
    const Gt n = t.tep.lay(nut, "Names", vt);
    if (n.k == K_MANG)
      for (uint32_t i = 0; i + 1 < n.n; i += 2) {
        const Gt x = t.tep.o(n, i, vt);
        if (x.k == K_CHUOI && soSanh(x, k) == 0) return t.tep.o(n, i + 1, vt);
      }
    const Gt kids = t.tep.lay(nut, "Kids", vt);
    if (kids.k == K_MANG)
      for (uint32_t i = 0; i < kids.n; i++) {
        if (++dem > 200000) return Gt();
        const Gt c = t.tep.o(kids, i, vt), lm = t.tep.lay(c, "Limits", vt);
        const Gt a = t.tep.o(lm, 0, vt), b = t.tep.o(lm, 1, vt);
        if (a.k == K_CHUOI && b.k == K_CHUOI && (soSanh(k, a) < 0 || soSanh(k, b) > 0)) continue;
        const Gt r = timTen(c, k, sau + 1, vt);
        if (r.k != K_RONG) return r;
      }
    return Gt();
  }
  int dich(Gt d, Vung& vt) {
    for (int lan = 0; lan < 3; lan++) {
      if (d.k == K_CHUOI) d = timTen(ten, d, 0, vt);
      else if (d.k == K_TEN) d = t.tep.lay(tenCu, d.s, vt);
      else if (d.td()) d = t.tep.lay(d, "D", vt);
      else break;
    }
    if (d.k != K_MANG || !d.n) return -1;
    if (d.g[0].k == K_REF) return trangCua(uint32_t(d.g[0].i));
    return d.g[0].laSo() && d.g[0].ng() >= 0 && uint32_t(d.g[0].ng()) < t.trang.n ? d.g[0].ng() : -1;
  }
  void duyet(uint32_t so, int cap) {
    Mang<uint32_t> da;
    while (so && ra.size() < 5000 && ++dem < 200000) {
      for (uint32_t i = da.n > 64 ? da.n - 64 : 0; i < da.n; i++) if (da[i] == so) return;  // vòng lặp ngắn
      if (!da.them(so)) return;
      uint32_t con = 0, sau = 0;
      {
        Vung vt(1 << 19, 4096);
        Gt d;
        if (!t.tep.nap(so, d, vt) || !d.td()) return;
        MucLuc m;
        chuoiPdf(t.tep.lay(d, "Title", vt), m.ten);
        Gt de = t.tep.lay(d, "Dest", vt);
        if (de.k == K_RONG) {
          const Gt a = t.tep.lay(d, "A", vt);
          if (t.tep.lay(a, "S", vt).ten("GoTo")) de = t.tep.lay(a, "D", vt);
        }
        const int p = dich(de, vt);
        m.cap = uint8_t(cap);
        m.cho = p >= 0 ? uint32_t(p) : ra.empty() ? 0 : ra.back().cho;
        if (!m.ten.empty()) ra.push_back(static_cast<MucLuc&&>(m));
        const Gt *f = d.tim("First"), *n = d.tim("Next");
        if (f && f->k == K_REF) con = uint32_t(f->i);
        if (n && n->k == K_REF) sau = uint32_t(n->i);
      }
      if (con && cap < 6) duyet(con, cap + 1);
      so = sau;
    }
  }
};
}  // namespace

bool Than::moTrang(int i, Trang& tr, Vung& v) {
  if (i < 0 || uint32_t(i) >= trang.n) return false;
  if (!tep.nap(trang[uint32_t(i)], tr.d, v) || !tr.d.td()) return false;
  float media[4] = {0, 0, 612, 792}, crop[4];
  bool coMedia = false, coCrop = false, coXoay = false, coRes = false;
  tr.xoay = 0;
  tr.res = Gt();
  Gt d = tr.d;
  for (int k = 0; k < 32 && d.td(); k++) {
    if (!coRes) { tr.res = tep.lay(d, "Resources", v); coRes = tr.res.td(); }
    if (!coMedia) coMedia = docHop(tep, tep.lay(d, "MediaBox", v), v, media) && media[2] - media[0] >= 1 && media[3] - media[1] >= 1;
    if (!coCrop) coCrop = docHop(tep, tep.lay(d, "CropBox", v), v, crop);
    if (!coXoay) { const Gt r = tep.lay(d, "Rotate", v); if (r.laSo()) { coXoay = true; tr.xoay = ((r.ng() % 360 + 360) % 360) / 90; } }
    const Gt* p = d.tim("Parent");
    if (!p) break;
    d = tep.giai(*p, v);
  }
  if (!coMedia) { media[0] = media[1] = 0; media[2] = 612; media[3] = 792; }
  std::memcpy(tr.hop, media, sizeof media);
  if (coCrop) {
    for (int k = 0; k < 2; k++) { crop[k] = std::max(crop[k], media[k]); crop[k + 2] = std::min(crop[k + 2], media[k + 2]); }
    if (crop[2] - crop[0] >= 1 && crop[3] - crop[1] >= 1) std::memcpy(tr.hop, crop, sizeof crop);
  }
  for (int k = 0; k < 2; k++) if (tr.hop[k + 2] - tr.hop[k] > 100000 || std::fabs(tr.hop[k]) > 1e6f) return false;
  return true;
}
void Than::khung(const Trang& tr, float& w, float& h, MaTran& m) const {
  const float *b = tr.hop, W = b[2] - b[0], H = b[3] - b[1];
  switch (tr.xoay) {
    case 1: m = MaTran{0, 1, 1, 0, -b[1], -b[0]}; w = H; h = W; break;
    case 2: m = MaTran{-1, 0, 0, 1, b[2], -b[1]}; w = W; h = H; break;
    case 3: m = MaTran{0, -1, -1, 0, b[3], b[2]}; w = H; h = W; break;
    default: m = MaTran{1, 0, 0, -1, -b[0], b[3]}; w = W; h = H;
  }
}
}  // namespace pdf

using namespace pdf;

Pdf::~Pdf() { dong(); }
void Pdf::dong() {
  if (t_) { t_->~Than(); traLon(t_); t_ = nullptr; }
}
bool Pdf::mo(Nguon* ng, std::string& loi) {
  dong();
  loi.clear();
  if (!ng) { loi = "Không mở được tệp"; return false; }
  void* m = capLon(sizeof(Than));
  if (!m) { loi = "Thiếu bộ nhớ"; return false; }
  t_ = new (m) Than();
  if (!t_->tep.mo(ng, loi)) { dong(); if (loi.empty()) loi = "Tệp hỏng"; return false; }
  demTrang(*t_);
  if (!t_->trang.n && !t_->tep.daDungLai && t_->tep.dungLaiBang()) demTrang(*t_);
  if (!t_->trang.n) timTrang(*t_);
  if (!t_->trang.n) { dong(); loi = "Tệp hỏng, không tìm thấy trang nào"; return false; }
  napLop(*t_);
  return true;
}
int Pdf::soTrang() { return t_ ? int(t_->trang.n) : 0; }
bool Pdf::khoTrang(int i, float& w, float& h) {
  if (!t_) return false;
  Vung v(1 << 20, 4096);
  Trang tr;
  MaTran m;
  if (!t_->moTrang(i, tr, v)) return false;
  t_->khung(tr, w, h, m);
  return true;
}
bool Pdf::rutChu(int i, std::vector<Doan>& ra) { return t_ && i >= 0 && i < soTrang() && rutTrang(*t_, i, ra); }
bool Pdf::veTrang(int i, Anh& ra, int rong, float x0, float y0, float x1, float y1, bool (*dungLai)()) {
  return t_ && i >= 0 && i < soTrang() && veTrangPdf(*t_, i, ra, rong, x0, y0, x1, y1, dungLai);
}
void Pdf::mucLuc(std::vector<MucLuc>& ra) {
  ra.clear();
  if (!t_) return;
  Vung v(1 << 20, 4096);
  const Gt goc = t_->tep.giai(t_->tep.goc, v), o = t_->tep.lay(goc, "Outlines", v);
  const Gt* f = o.tim("First");
  if (!f || f->k != K_REF) return;
  DocMucLuc d(*t_, ra, v);
  if (!d.tra.danh(t_->trang.n)) return;
  for (uint32_t i = 0; i < t_->trang.n; i++) d.tra.them({t_->trang[i], i});
  std::sort(d.tra.p, d.tra.p + d.tra.n, [](const DocMucLuc::Cap& a, const DocMucLuc::Cap& b) { return a.so != b.so ? a.so < b.so : a.i < b.i; });
  d.ten = t_->tep.lay(t_->tep.lay(goc, "Names", v), "Dests", v);
  d.tenCu = t_->tep.lay(goc, "Dests", v);
  d.duyet(uint32_t(f->i), 0);
}
std::string Pdf::tieuDe() {
  std::string s;
  if (!t_) return s;
  Vung v(1 << 18, 4096);
  chuoiPdf(t_->tep.lay(t_->tep.giai(t_->tep.thongTin, v), "Title", v), s);
  static const char* const BO[] = {"Microsoft Word - ", "Microsoft PowerPoint - "};
  for (const char* b : BO) if (s.compare(0, std::strlen(b), b) == 0) s.erase(0, std::strlen(b));
  static const char* const DUOI[] = {".docx", ".doc", ".pdf", ".pptx", ".ppt", ".indd", ".dvi", ".tex"};
  for (const char* d : DUOI) { const size_t n = std::strlen(d); if (s.size() > n && s.compare(s.size() - n, n, d) == 0) { s.erase(s.size() - n); break; } }
  if (s == "untitled" || s == "Untitled" || s == "(anonymous)") s.clear();
  return s;
}
std::string Pdf::canhBao() { return t_ ? t_->tep.canhBao : std::string(); }
void Pdf::phongThay(const uint8_t* thuong, size_t n1, const uint8_t* dam, size_t n2) { datPhongThay(thuong, n1, dam, n2); }

}  // namespace kg
