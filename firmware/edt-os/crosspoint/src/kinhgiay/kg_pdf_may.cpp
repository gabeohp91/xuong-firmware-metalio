// Máy chạy nội dung trang: đọc lệnh, giữ trạng thái đồ hoạ và chữ, gọi xuống lớp con (rút chữ hoặc vẽ).
#include "kg_pdf_noi.h"

namespace kg {
namespace pdf {
namespace {
// Nối các dòng nội dung của trang, chèn khoảng trắng ở giữa.
struct LNoi : Luong {
  Tep& t; Vung& v; const Gt& m;
  GiuLuong l;
  uint32_t i = 0;
  LNoi(Tep& te, Vung& vu, const Gt& mang) : t(te), v(vu), m(mang) {}
  int doc(uint8_t* ra, int n) override {
    for (;;) {
      if (l.p) {
        const int k = l.p->doc(ra, n);
        if (k > 0) return k;
        l.dat(nullptr);
        if (n > 0) { ra[0] = '\n'; return 1; }
      }
      if (i >= m.n || i >= 20000) return 0;
      l.dat(t.moDong(t.o(m, i++, v), v));
    }
  }
};
constexpr uint32_t L(const char* s) {
  uint32_t r = 0;
  while (*s) r = r << 8 | uint8_t(*s++);
  return r;
}
}  // namespace

bool May::chayTrang(const Gt& trang, const Gt& res, const MaTran& ctm) {
  s.ctm = ctmGoc = ctm;
  const Gt c = t.lay(trang, "Contents", v);
  if (c.k == K_DONG) return chayDong(c, res);
  if (c.k != K_MANG) return true;  // trang trống
  LNoi l(t, v, c);
  return chay(l, res);
}
bool May::chayDong(const Gt& dong, const Gt& res) {
  GiuLuong l(t.moDong(dong, v));
  return l.p && chay(*l.p, res);
}

bool May::chay(Luong& l, const Gt& res) {
  constexpr int MAX_A = 48;
  Khoi bo(2048 + MAX_A * sizeof(Gt));
  if (!bo) return false;
  Gt* a = reinterpret_cast<Gt*>(bo.p);
  for (int i = 0; i < MAX_A; i++) a[i] = Gt();
  Vung vl(1 << 20, 4096);
  Dem d(&l, bo.p + MAX_A * sizeof(Gt), 2048);
  PhanTich pt(d, vl);
  const uint32_t dayCu = dayS_, thuaCu = thuaS_;
  const size_t mcCu = nganMC.n;
  dayS_ = nganS.n; thuaS_ = 0;
  vl.xin(8);  // giữ tầng đầu để không phải cấp lại sau mỗi lệnh
  const Vung::Moc goc = vl.moc();
  int n = 0;
  uint32_t soGt = 0;
  while (!bo_()) {
    const Gt g = pt.doc();
    if (g.k == K_HET) break;
    if (g.k != K_LENH) {
      if (n < MAX_A) a[n++] = g;
      if (++soGt > 10000000) break;
      continue;
    }
    lenh(g, a, n, res, pt);
    n = 0;
    vl.lui(goc);
    if (++soLenh > LENH_MAX) break;
  }
  tra(dayS_);
  while (nganMC.n > mcCu) { const uint8_t k = nganMC[--nganMC.n]; if (k == 1) an--; if (k == 2) dauTrang--; }
  dayS_ = dayCu; thuaS_ = thuaCu;
  return true;
}
bool May::bo_() {
  if (!bo && (soLenh & 63) == 0 && dungLai && dungLai()) bo = true;
  return bo;
}

void May::luu() {
  if (nganS.n >= 512 || !nganS.them(s)) { thuaS_++; return; }
  giuMat(s.mat); giuMat(s.mem);
}
void May::tra(uint32_t toi) {
  while (nganS.n > toi) { boMat(s.mat); boMat(s.mem); s = nganS[--nganS.n]; }
}

Gt May::taiNguyen(const Gt& res, const char* loai, const Gt& ten, bool giuRef) {
  if (!res.td() || ten.k != K_TEN) return Gt();
  for (uint32_t i = 0; i < nhoTN_.n; i++) {
    const NhoTN& x = nhoTN_[i];
    if (x.res == res.g && x.ref == giuRef && !std::strncmp(x.loai, loai, 3) && !std::strcmp(x.ten, ten.s)) return x.gt;
  }
  const Gt lo = t.lay(res, loai, v);
  if (!lo.td()) return Gt();
  for (uint32_t i = 0; i < lo.n; i++)
    if (!std::strcmp(lo.g[2 * i].s, ten.s)) {
      NhoTN x;
      x.res = res.g; x.ref = giuRef; x.ten = lo.g[2 * i].s;
      std::memcpy(x.loai, loai, 3); x.loai[3] = 0;
      x.gt = giuRef ? lo.g[2 * i + 1] : t.giai(lo.g[2 * i + 1], v);
      if (nhoTN_.n < 1000) nhoTN_.them(x);
      return x.gt;
    }
  return Gt();
}

bool May::lopAn(const Gt& g) {
  if (!ocTat || !ocTat->n) return false;
  auto tat = [&](const Gt& r) {
    if (r.k == K_REF) for (uint32_t i = 0; i < ocTat->n; i++) if ((*ocTat)[i] == uint32_t(r.i)) return true;
    return false;
  };
  if (tat(g)) return true;
  const Gt d = t.giai(g, v);
  const Gt* o = d.tim("OCGs");
  if (!o) return false;
  if (o->k == K_REF && tat(*o)) return true;
  const Gt m = t.giai(*o, v);
  if (m.k != K_MANG || !m.n) return false;
  for (uint32_t i = 0; i < m.n; i++) if (!tat(m.g[i])) return false;
  return true;
}

void May::form(const Gt& f, const Gt& res) {
  if (sauForm >= SAU_FORM || f.k != K_DONG) return;
  sauForm++;
  const uint32_t moc = nganS.n;
  const MaTran tmC = tm, tlmC = tlm, gocC = ctmGoc;
  luu();
  if (nganS.n > moc) {
    MaTran m;
    if (docMaTran(t, t.lay(f, "Matrix", v), v, m)) s.ctm = nhan(m, s.ctm);
    float h[4];
    if (docHop(t, t.lay(f, "BBox", v), v, h)) {
      hetDuong();
      moDuong(h[0], h[1]); keDuong(h[2], h[1]); keDuong(h[2], h[3]); keDuong(h[0], h[3]); dongDuong();
      catDuong(false);
      hetDuong();
    }
    const Gt r = t.lay(f, "Resources", v);
    ctmGoc = s.ctm;  // ma trận của mẫu tô tính từ dòng nội dung chứa nó
    if (s.ctm.tot()) chayDong(f, r.td() ? r : res);
    tra(moc);
  }
  ctmGoc = gocC;
  tm = tmC; tlm = tlmC;
  sauForm--;
}

void May::hienChuoi(const Gt& g, const Gt& res) {
  if (g.k != K_CHUOI || !s.ph) return;
  Phong& p = *s.ph;
  const uint8_t* q = reinterpret_cast<const uint8_t*>(g.s);
  uint32_t con = g.n;
  while (con && !bo) {
    uint32_t ma, cid;
    const int k = p.layMa(q, con, ma, cid);
    if (k <= 0) break;
    q += k; con -= uint32_t(k);
    float w = p.rongCua(cid);
    w = p.t3 ? w * p.fm.a : w * 0.001f;
    if (!std::isfinite(w)) w = 0;
    if (++soKy > 400000) return;
    if (!an) {
      const MaTran trm = nhan(MaTran{s.tfs * s.th, 0, 0, s.tfs, 0, s.tr}, nhan(tm, s.ctm));
      if (trm.tot()) kyTu(p, ma, cid, trm, w, res);
      if ((soKy & 31) == 0 && dungLai && dungLai()) bo = true;
    }
    const float cach = s.tc + (k == 1 && q[-1] == 32 ? s.tw : 0);
    if (p.doc) { const float ty = -s.tfs + cach; tm.e += ty * tm.c; tm.f += ty * tm.d; }
    else { const float tx = (w * s.tfs + cach) * s.th; tm.e += tx * tm.a; tm.f += tx * tm.b; }
    if (!tm.tot()) { tm = MaTran(); return; }
  }
}

void May::anhTrong(PhanTich& pt, const Gt& res) {
  constexpr uint32_t MAX = 24;
  Gt* p = pt.v.xinMang<Gt>(2 * MAX + 2);
  if (!p) return;
  uint32_t n = 0;
  static const char* const TAT[][2] = {{"BPC", "BitsPerComponent"}, {"CS", "ColorSpace"}, {"D", "Decode"}, {"DP", "DecodeParms"},
                                       {"F", "Filter"}, {"H", "Height"}, {"IM", "ImageMask"}, {"I", "Interpolate"}, {"W", "Width"}};
  for (;;) {
    Gt k = pt.doc();
    if (k.k == K_HET) return;
    if (k.k == K_LENH) { if (k.lenh("ID")) break; continue; }
    const Gt x = pt.doc();
    if (x.k == K_HET) return;
    if (x.lenh("ID")) break;
    if (k.k != K_TEN || n >= MAX) continue;
    for (const auto& e : TAT) if (k.ten(e[0])) k.s = e[1];
    p[2 * n] = k; p[2 * n + 1] = x;
    n++;
  }
  p[2 * n] = p[2 * n + 1] = Gt();
  Gt d;
  d.k = K_TUDIEN; d.n = n; d.g = p;
  if (laTrang(pt.d.xem())) pt.d.lay();
  // dữ liệu tới "EI" đứng riêng; ảnh không nén thì biết trước độ dài
  uint32_t biet = 0;
  if (!d.tim("Filter")) {
    const Gt* cs = d.tim("ColorSpace");
    const Gt *w = d.tim("Width"), *h = d.tim("Height"), *b = d.tim("BitsPerComponent");
    const Gt* im = d.tim("ImageMask");
    int c = im && im->dung() ? 1 : !cs ? 0 : cs->ten("G") || cs->ten("DeviceGray") || cs->k == K_MANG ? 1 : cs->ten("RGB") || cs->ten("DeviceRGB") ? 3 : cs->ten("CMYK") || cs->ten("DeviceCMYK") ? 4 : 0;
    const int W = w ? w->ng() : 0, H = h ? h->ng() : 0, B = im && im->dung() ? 1 : b ? b->ng() : 8;
    if (c && W > 0 && H > 0 && W < 32768 && H < 32768 && B > 0 && B <= 16) { const uint64_t x = uint64_t((uint32_t(W * c * B) + 7) / 8) * uint32_t(H); if (x <= (1u << 20)) biet = uint32_t(x); }
  }
  Mang<uint8_t> dl;
  int c, truoc = ' ';
  while ((c = pt.d.lay()) >= 0) {
    if (dl.n >= biet && c == 'E' && laTrang(truoc) && pt.d.xem() == 'I') {
      const Dem& e = pt.d;
      bool that = e.i + 1 >= e.n || laTrang(e.b[e.i + 1]);
      for (int i = e.i + 1; that && i < e.n && i < e.i + 12; i++) if (e.b[i] >= 127 || (e.b[i] < 32 && !laTrang(e.b[i]))) that = false;
      if (that) { pt.d.lay(); break; }
    }
    if (dl.n >= (1u << 20) || !dl.them(uint8_t(c))) return;
    truoc = c;
  }
  if (an) return;
  LoaiAnh loai;
  GiuLuong l(t.loc(new (std::nothrow) LuongNho(dl.p, dl.n), d, v, &loai, nullptr));
  jpegTrong = loai == A_JPEG ? dl.p : nullptr; nJpegTrong = dl.n;
  if (l.p) anh(d, l.p, res);
  jpegTrong = nullptr;
}

void May::lenh(const Gt& g, const Gt* a, int n, const Gt& res, PhanTich& pt) {
  if (g.n > 3) return;
  auto f = [&](int i) { return i < n ? a[i].so() : 0.f; };
  auto ve = [&](bool to, bool net, bool cl) {
    if (!an && (to || net)) veDuong(to, net, cl);
    if (cat_) { catDuong(cat_ == 2); cat_ = 0; }
    hetDuong();
  };
  switch (L(g.s)) {
    // trạng thái
    case L("q"): luu(); break;
    case L("Q"): if (thuaS_) thuaS_--; else if (nganS.n > dayS_) tra(nganS.n - 1); break;
    case L("cm"): {
      const MaTran m = nhan(MaTran{f(0), f(1), f(2), f(3), f(4), f(5)}, s.ctm);
      if (n >= 6 && m.tot()) s.ctm = m;
      break;
    }
    case L("w"): s.lw = std::fabs(f(0)); break;
    case L("J"): s.cap = uint8_t(n ? a[0].ng() : 0); break;
    case L("j"): s.join = uint8_t(n ? a[0].ng() : 0); break;
    case L("M"): s.miter = f(0); break;
    case L("d"):
      s.nDash = 0;
      if (n >= 1 && a[0].k == K_MANG) {
        float tong = 0;
        for (uint32_t i = 0; i < a[0].n && i < 8; i++) { s.dash[i] = std::fabs(a[0].g[i].so()); tong += s.dash[i]; s.nDash++; }
        if (!(tong > 0)) s.nDash = 0;
        s.dashPha = f(1);
      }
      break;
    case L("gs"): if (n) { const Gt x = taiNguyen(res, "ExtGState", a[0]); if (x.td()) lenhGs(x); } break;
    // đường
    case L("m"): curX = f(0); curY = f(1); moDuong(curX, curY); break;
    case L("l"): curX = f(0); curY = f(1); keDuong(curX, curY); break;
    case L("c"): congDuong(f(0), f(1), f(2), f(3), f(4), f(5)); curX = f(4); curY = f(5); break;
    case L("v"): congDuong(curX, curY, f(0), f(1), f(2), f(3)); curX = f(2); curY = f(3); break;
    case L("y"): congDuong(f(0), f(1), f(2), f(3), f(2), f(3)); curX = f(2); curY = f(3); break;
    case L("h"): dongDuong(); break;
    case L("re"): {
      const float x = f(0), y = f(1), w = f(2), h = f(3);
      moDuong(x, y); keDuong(x + w, y); keDuong(x + w, y + h); keDuong(x, y + h); dongDuong();
      curX = x; curY = y;
      break;
    }
    case L("S"): ve(false, true, false); break;
    case L("s"): dongDuong(); ve(false, true, false); break;
    case L("f"): case L("F"): ve(true, false, false); break;
    case L("f*"): ve(true, false, true); break;
    case L("B"): ve(true, true, false); break;
    case L("B*"): ve(true, true, true); break;
    case L("b"): dongDuong(); ve(true, true, false); break;
    case L("b*"): dongDuong(); ve(true, true, true); break;
    case L("n"): ve(false, false, false); break;
    case L("W"): cat_ = 1; break;
    case L("W*"): cat_ = 2; break;
    // màu
    case L("g"): case L("G"): case L("rg"): case L("RG"): case L("k"): case L("K"):
    case L("cs"): case L("CS"): case L("sc"): case L("SC"): case L("scn"): case L("SCN"):
      if (!khongMau) lenhMau(g.s, a, n, res);
      break;
    case L("sh"): if (n && !an) { const Gt x = taiNguyen(res, "Shading", a[0]); if (x.td()) lenhSh(x); } break;
    // chữ
    case L("BT"): tm = tlm = MaTran(); moChu(); break;
    case L("ET"): hetChu(); break;
    case L("Tc"): s.tc = f(0); break;
    case L("Tw"): s.tw = f(0); break;
    case L("Tz"): s.th = f(0) / 100; break;
    case L("TL"): s.tl = f(0); break;
    case L("Ts"): s.tr = f(0); break;
    case L("Tr"): s.tmode = n ? a[0].ng() : 0; break;
    case L("Tf"):
      if (n >= 1) { s.ph = bp.lay(t, taiNguyen(res, "Font", a[0], true), v); s.tfs = f(1); }
      break;
    case L("TD"): s.tl = -f(1); [[fallthrough]];
    case L("Td"): tlm = nhan(MaTran{1, 0, 0, 1, f(0), f(1)}, tlm); tm = tlm; break;
    case L("Tm"): if (n >= 6) { const MaTran m{f(0), f(1), f(2), f(3), f(4), f(5)}; if (m.tot()) tm = tlm = m; } break;
    case L("'"): case L("\""):
      if (g.s[0] == '"' && n >= 3) { s.tw = f(0); s.tc = f(1); }
      [[fallthrough]];
    case L("T*"): tlm = nhan(MaTran{1, 0, 0, 1, 0, -s.tl}, tlm); tm = tlm; if (g.s[0] == 'T') break;
      if (n) hienChuoi(a[n - 1], res);
      break;
    case L("Tj"): if (n) hienChuoi(a[0], res); break;
    case L("TJ"):
      if (n && a[0].k == K_MANG)
        for (uint32_t i = 0; i < a[0].n && !bo; i++) {
          const Gt& x = a[0].g[i];
          if (x.laSo()) {
            const float d = -x.so() * 0.001f * s.tfs;
            if (s.ph && s.ph->doc) { tm.e += d * tm.c; tm.f += d * tm.d; } else { tm.e += d * s.th * tm.a; tm.f += d * s.th * tm.b; }
          } else hienChuoi(x, res);
        }
      break;
    case L("d1"): khongMau = true; break;
    // đối tượng, đánh dấu nội dung
    case L("Do"):
      if (n && !an) {
        const Gt x = taiNguyen(res, "XObject", a[0]);
        if (x.k != K_DONG) break;
        const Gt* oc = x.tim("OC");
        if (oc && lopAn(*oc)) break;
        const Gt st = t.lay(x, "Subtype", v);
        if (st.ten("Image")) anh(x, nullptr, res);
        else if (st.ten("Form") || x.tim("BBox")) form(x, res);
      }
      break;
    case L("BI"): anhTrong(pt, res); break;
    case L("BMC"): nganMC.them(0); break;
    case L("BDC"): {
      uint8_t k = 0;
      if (n >= 2 && a[0].ten("OC") && a[1].k == K_TEN && lopAn(taiNguyen(res, "Properties", a[1], true))) k = 1;
      else if (n >= 2 && a[0].ten("Artifact")) {
        const Gt x = a[1].k == K_TEN ? taiNguyen(res, "Properties", a[1]) : a[1];
        const Gt* ty = x.tim("Type");
        if (ty && ty->ten("Pagination")) k = 2;
      }
      if (nganMC.them(k)) { if (k == 1) an++; if (k == 2) dauTrang++; }
      break;
    }
    case L("EMC"):
      if (nganMC.n) { const uint8_t k = nganMC[--nganMC.n]; if (k == 1) an--; if (k == 2) dauTrang--; }
      break;
    default: break;
  }
}

}  // namespace pdf
}  // namespace kg
