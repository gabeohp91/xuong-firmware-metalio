// Phông trong PDF: mã chữ, ToUnicode, độ rộng, và phông Type1.
#include "kg_pdf_noi.h"

#include <algorithm>

namespace kg {
namespace pdf {
namespace {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "kg_pdf_bang.inc"
#pragma GCC diagnostic pop
constexpr int SO_TEN = sizeof(UNI_TEN) / sizeof(UNI_TEN[0]);

uint32_t traTen(const char* s, size_t n) {
  int a = 0, b = SO_TEN - 1;
  while (a <= b) {
    const int m = (a + b) / 2;
    const char* t = TEN_GLYPH + VT_TEN[m];
    int c = std::strncmp(s, t, n);
    if (!c && t[n]) c = -1;
    if (!c) return UNI_TEN[m];
    if (c < 0) b = m - 1; else a = m + 1;
  }
  return 0;
}
int hexN(const char* s, size_t n, uint32_t& r) {
  r = 0;
  for (size_t i = 0; i < n; i++) {
    const char c = s[i];
    const int h = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (h < 0) return 0;
    r = r << 4 | uint32_t(h);
  }
  return 1;
}
}  // namespace

int uniCuaTen(const char* ten, uint32_t* ra, int max) {
  int k = 0;
  if (!ten || !ten[0] || !std::strcmp(ten, ".notdef")) return 0;
  const char* het = std::strchr(ten, '.');
  if (!het || het == ten) het = ten + std::strlen(ten);
  while (ten < het && k < max) {
    const char* g = static_cast<const char*>(std::memchr(ten, '_', size_t(het - ten)));
    if (!g || g == ten) g = het;
    const size_t n = size_t(g - ten);
    uint32_t u = traTen(ten, n), x;
    if (u) ra[k++] = u;
    else if (n >= 7 && !std::strncmp(ten, "uni", 3) && (n - 3) % 4 == 0) {
      for (size_t i = 3; i + 4 <= n && k < max; i += 4) if (hexN(ten + i, 4, x) && x && !(x >= 0xD800 && x < 0xE000)) ra[k++] = x;
    } else if (n >= 5 && n <= 7 && ten[0] == 'u' && hexN(ten + 1, n - 1, x) && x && x < 0x110000) ra[k++] = x;
    ten = g + 1;
  }
  return k;
}
const char* tenCuaUni(uint32_t u) {
  int a = 0, b = int(sizeof(TEN_CHUAN) / sizeof(TEN_CHUAN[0])) - 1;
  while (a <= b) {
    const int m = (a + b) / 2;
    if (TEN_CHUAN[m][0] == u) return TEN_GLYPH + VT_TEN[TEN_CHUAN[m][1]];
    if (TEN_CHUAN[m][0] > u) b = m - 1; else a = m + 1;
  }
  return nullptr;
}

// ================================================================ CMap
void CMap::xep() {
  std::sort(m.p, m.p + m.n, [](const DoanMa& a, const DoanMa& b) { return a.lo < b.lo; });
  m.gon();
  kho.gon();
}
const DoanMa* CMap::tim(uint32_t ma) const {
  uint32_t a = 0, b = m.n;
  while (a < b) { const uint32_t g = (a + b) / 2; if (m[g].lo <= ma) a = g + 1; else b = g; }
  return a && ma <= m[a - 1].hi ? &m[a - 1] : nullptr;
}

static uint32_t maChuoi(const Gt& g) {
  if (g.k == K_NGUYEN) return uint32_t(g.i);
  uint32_t r = 0;
  if (g.k == K_CHUOI) for (uint32_t i = 0; i < g.n && i < 4; i++) r = r << 8 | uint8_t(g.s[i]);
  return r;
}
static int uniDich(const Gt& g, uint32_t* ra, int max) {  // chuỗi UTF-16BE -> các mã
  if (g.k == K_TEN) return uniCuaTen(g.s, ra, max);
  if (g.k != K_CHUOI) return 0;
  if (g.n == 1) { ra[0] = uint8_t(g.s[0]); return 1; }
  int k = 0;
  for (uint32_t i = 0; i + 1 < g.n && k < max; i += 2) {
    uint32_t u = uint32_t(uint8_t(g.s[i])) << 8 | uint8_t(g.s[i + 1]);
    if (u >= 0xD800 && u < 0xDC00 && i + 3 < g.n) {
      const uint32_t l = uint32_t(uint8_t(g.s[i + 2])) << 8 | uint8_t(g.s[i + 3]);
      if (l >= 0xDC00 && l < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); i += 2; }
    }
    if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
    ra[k++] = u;
  }
  return k;
}

bool docCMap(Luong& l, CMap& c, bool uni) {
  constexpr uint32_t MAX = 70000;
  Khoi bo(1024);
  if (!bo) return false;
  Vung v(1 << 18, 4096);
  Dem d(&l, bo.p, 1024);
  PhanTich pt(d, v);
  Gt a[3];
  int n = 0, che = 0;
  bool wmode = false;
  auto dat = [&](uint32_t lo, uint32_t hi, const Gt& dich) {
    if (hi < lo || c.m.n >= MAX) return;
    uint32_t u[8];
    const int k = uniDich(dich, u, 8);
    if (k <= 0) return;
    if (k == 1) { c.m.them({lo, hi, u[0]}); return; }
    if (hi - lo > 255) hi = lo + 255;
    for (uint32_t x = lo; x <= hi && c.kho.n < 200000; x++) {
      const uint32_t vt = c.kho.n;
      bool ok = c.kho.them(uint32_t(k));
      for (int i = 0; i < k; i++) ok = c.kho.them(u[i] + (i == k - 1 ? x - lo : 0)) && ok;
      if (!ok || !c.m.them({x, x, 0x80000000u | vt})) return;
    }
  };
  const Vung::Moc goc = v.moc();
  for (uint32_t dem = 0; dem < 2000000; dem++) {
    const Gt g = pt.doc();
    if (g.k == K_HET) break;
    if (g.k == K_LENH) {
      if (!std::strncmp(g.s, "begin", 5)) {
        const char* s = g.s + 5;
        che = !std::strcmp(s, "codespacerange") ? 1 : !std::strcmp(s, "bfchar") ? 2 : !std::strcmp(s, "bfrange") ? 3 :
              !uni && !std::strcmp(s, "cidchar") ? 4 : !uni && !std::strcmp(s, "cidrange") ? 5 : 0;
      } else if (!std::strncmp(g.s, "end", 3)) che = 0;
      n = 0;
      v.lui(goc);
      continue;
    }
    if (!che) {
      if (g.k == K_TEN) wmode = !std::strcmp(g.s, "WMode");
      else { if (wmode && g.ng() == 1) c.doc = true; wmode = false; }
      v.lui(goc);
      continue;
    }
    a[n++] = g;
    if (n < (che == 3 || che == 5 ? 3 : 2)) continue;
    n = 0;
    const uint32_t lo = maChuoi(a[0]);
    if (che == 1) {
      if (c.nKg < 40 && a[0].k == K_CHUOI && a[0].n >= 1 && a[0].n <= 4) c.kg[c.nKg++] = {uint8_t(a[0].n), lo, maChuoi(a[1])};
    } else if (che == 2) dat(lo, lo, a[1]);
    else if (che == 3) {
      const uint32_t hi = maChuoi(a[1]);
      if (a[2].k == K_MANG) { for (uint32_t i = 0; i < a[2].n && lo + i <= hi; i++) dat(lo + i, lo + i, a[2].g[i]); }
      else dat(lo, hi, a[2]);
    } else if (c.m.n < MAX) {
      const uint32_t hi = che == 4 ? lo : maChuoi(a[1]), dich = uint32_t(a[che == 4 ? 1 : 2].ng());
      if (hi >= lo && dich < 65536) c.m.them({lo, hi, dich});
    }
    v.lui(goc);
  }
  c.xep();
  return c.m.n > 0;
}

// ================================================================ phông
float Phong::rongCua(uint32_t c) const {
  if (!cid) return rong ? rong[c & 255] : 500;
  uint32_t a = 0, b = nw;
  while (a < b) { const uint32_t g = (a + b) / 2; if (w[g].lo <= c) a = g + 1; else b = g; }
  return a && c <= w[a - 1].hi ? w[a - 1].w : dw;
}
int Phong::layMa(const uint8_t* p, uint32_t n, uint32_t& ma, uint32_t& c) const {
  if (!cid) { ma = c = p[0]; return 1; }
  if (maHoa && maHoa->nKg) {
    uint32_t x = 0;
    for (uint32_t k = 1; k <= 4 && k <= n; k++) {
      x = x << 8 | p[k - 1];
      for (int i = 0; i < maHoa->nKg; i++)
        if (maHoa->kg[i].n == k && x >= maHoa->kg[i].lo && x <= maHoa->kg[i].hi) {
          ma = x;
          const DoanMa* m = maHoa->tim(x);
          c = m ? (m->ra + (x - m->lo)) & 0xffff : 0;
          return int(k);
        }
    }
    ma = p[0]; c = 0;
    const uint32_t k = maHoa->kg[0].n;
    return int(k < n ? k : n);
  }
  if (n < 2) { ma = c = p[0]; return 1; }
  ma = c = uint32_t(p[0]) << 8 | p[1];
  return 2;
}
int Phong::unicode(uint32_t ma, uint32_t c, uint32_t* ra, int max) const {
  if (toUni) {
    if (const DoanMa* m = toUni->tim(ma)) {
      if (m->ra & 0x80000000u) {
        const uint32_t vt = m->ra & 0x7fffffffu;
        const uint32_t n = vt < toUni->kho.n ? toUni->kho[vt] : 0;
        int k = 0;
        for (uint32_t i = 0; i < n && k < max && vt + 1 + i < toUni->kho.n; i++) ra[k++] = toUni->kho[vt + 1 + i];
        if (k) return k;
      } else {
        const uint32_t u = m->ra + (ma - m->lo);
        if (u && u != 0xFFFD && u < 0x110000) { ra[0] = u; return 1; }
      }
    }
  }
  if (cid) {
    if (utf16 || maUni) { ra[0] = ma; return ma >= 32; }
    if (gidChuan && c >= 3 && c <= 97) { ra[0] = c + 29; return 1; }
    const uint32_t g = gidCua(c);
    if (uniGid && g < nUniGid && uniGid[g]) { ra[0] = uniGid[g]; return 1; }
    return 0;
  }
  ma &= 255;
  if (ten && ten[ma]) { const int k = uniCuaTen(ten[ma], ra, max); if (k) return k; }
  if (uni && uni[ma]) { ra[0] = uni[ma]; return 1; }
  return 0;
}

void BoPhong::xoa() {
  for (int i = 0; i < n_; i++) { delete p_[i]; p_[i] = nullptr; }
  n_ = 0;
  v.xoa();
}

static bool coTu(const char* s, const char* tu) {  // tìm không phân biệt hoa thường
  const size_t n = std::strlen(tu);
  for (; *s; s++) {
    size_t i = 0;
    while (i < n && s[i] && (s[i] | 32) == tu[i]) i++;
    if (i == n) return true;
  }
  return false;
}

void BoPhong::donNeuDay() {
  if (n_ > 40 || v.dung() > (1u << 20)) { xoa(); return; }
  int k = 0;  // phông khai thẳng trong trang trỏ vào vùng nhớ của trang trước nên phải bỏ
  for (int i = 0; i < n_; i++) if (p_[i]->so >> 31) delete p_[i]; else p_[k++] = p_[i];
  while (n_ > k) p_[--n_] = nullptr;
}
Phong* BoPhong::lay(Tep& t, const Gt& g, Vung& vTam) {
  // từ điển đặt thẳng trong tài nguyên thì lấy địa chỉ làm khoá, chỉ dùng trong trang này
  const uint32_t so = g.k == K_REF ? uint32_t(g.i) : g.td() ? 0x80000000u | uint32_t(reinterpret_cast<uintptr_t>(g.g) >> 3) : 0;
  if (!so) return nullptr;
  for (int i = 0; i < n_; i++) if (p_[i]->so == so) return p_[i];
  if (n_ >= MAX) return nullptr;
  Phong* p = new (std::nothrow) Phong();
  if (!p) return nullptr;
  p->so = so;
  p_[n_++] = p;
  const Gt d = t.giai(g, vTam);
  nap(t, g, d, *p, vTam);
  return p;
}

void BoPhong::napMoTa(Tep& t, const Gt& fd, Phong& p, Vung& vTam) {
  if (!fd.td()) return;
  const int co = t.lay(fd, "Flags", vTam).ng();
  p.kyHieu = (co & 4) && !(co & 32);
  if (co & 64) p.nghieng = true;
  if (co & (1 << 18)) p.dam = true;
  if (t.lay(fd, "FontWeight", vTam).ng() >= 600) p.dam = true;
  if (std::fabs(t.lay(fd, "ItalicAngle", vTam).so()) > 1) p.nghieng = true;
  static const struct { const char* k; TepPhong l; } LOAI[] = {{"FontFile2", TP_TRUETYPE}, {"FontFile3", TP_CFF}, {"FontFile", TP_TYPE1}};
  for (const auto& x : LOAI) {
    const Gt* f = fd.tim(x.k);
    if (!f) continue;
    const Gt s = t.giai(*f, v);  // giữ lâu: từ điển của dòng nằm trong vùng của kho phông
    if (s.k == K_DONG) { p.dongTep = s; p.tep = x.l; break; }
  }
}

bool BoPhong::nap(Tep& t, const Gt& g, const Gt& d, Phong& p, Vung& vTam) {
  if (!d.td()) return false;
  const Gt st = t.lay(d, "Subtype", vTam);
  const Gt bf = t.lay(d, "BaseFont", vTam);
  if (bf.k == K_TEN) {
    if (coTu(bf.s, "bold") || coTu(bf.s, "black") || coTu(bf.s, "heavy") || coTu(bf.s, "semibd") || coTu(bf.s, "-demi")) p.dam = true;
    if (coTu(bf.s, "italic") || coTu(bf.s, "oblique")) p.nghieng = true;
  }
  const Gt tu = t.lay(d, "ToUnicode", vTam);
  if (tu.k == K_DONG) {
    GiuLuong l(t.moDong(tu, vTam));
    if (l.p) {
      p.toUni = new (std::nothrow) CMap();
      if (p.toUni && !docCMap(*l.p, *p.toUni, true)) { delete p.toUni; p.toUni = nullptr; }
    }
  }
  if (st.ten("Type0")) return napCid(t, d, p, vTam);
  return napDon(t, g, d, p, vTam);
}

bool BoPhong::napDon(Tep& t, const Gt& g, const Gt& d, Phong& p, Vung& vTam) {
  p.rong = v.xinMang<float>(256);
  p.uni = v.xinMang<uint16_t>(256);
  p.ten = v.xinMang<const char*>(256);
  if (!p.rong || !p.uni || !p.ten) { p.rong = nullptr; p.uni = nullptr; p.ten = nullptr; return false; }
  for (int i = 0; i < 256; i++) { p.ten[i] = nullptr; p.uni[i] = 0; }
  const Gt st = t.lay(d, "Subtype", vTam);
  p.t3 = st.ten("Type3");
  const Gt fd = t.lay(d, "FontDescriptor", vTam);
  napMoTa(t, fd, p, vTam);
  const Gt bf = t.lay(d, "BaseFont", vTam);
  const char* ten = bf.k == K_TEN ? bf.s : "";
  if (std::strlen(ten) > 7 && ten[6] == '+') ten += 7;

  // độ rộng
  const Gt W = t.lay(d, "Widths", vTam);
  const float thieu = t.lay(fd, "MissingWidth", vTam).so(0);
  if (W.k == K_MANG) {
    for (int i = 0; i < 256; i++) p.rong[i] = thieu;
    const int dau = t.lay(d, "FirstChar", vTam).ng();
    for (uint32_t i = 0; i < W.n && i < 256; i++) {
      const int c = dau + int(i);
      if (c >= 0 && c < 256) { const float r = t.o(W, i, vTam).so(); p.rong[c] = std::isfinite(r) ? r : 0; }
    }
  } else {
    const bool tm = coTu(ten, "times") || coTu(ten, "serif") || coTu(ten, "roman"), co = coTu(ten, "courier") || coTu(ten, "mono");
    const uint16_t* b = tm ? (p.dam ? (p.nghieng ? RONG_TMBI : RONG_TMB) : p.nghieng ? RONG_TMI : RONG_TM) : p.dam ? RONG_HVB : RONG_HV;
    for (int i = 0; i < 256; i++) p.rong[i] = co ? 600.f : float(b[i]);
  }

  // bảng mã
  const Gt e = t.lay(d, "Encoding", vTam);
  const Gt bn = e.k == K_TEN ? e : t.lay(e, "BaseEncoding", vTam);
  const uint16_t* nen = bn.ten("WinAnsiEncoding") ? MA_WIN : bn.ten("MacRomanEncoding") ? MA_MAC : bn.ten("StandardEncoding") ? MA_STD : nullptr;
  if (!nen && coTu(ten, "symbol") && p.tep == TP_KHONG) nen = MA_SYMBOL;
  if (!nen && coTu(ten, "dingbats") && p.tep == TP_KHONG) nen = MA_DINGBATS;
  p.coMa = nen != nullptr;
  if (!nen && !p.t3 && (p.tep == TP_KHONG || (!p.kyHieu && e.td()))) { nen = p.tep == TP_KHONG && st.ten("TrueType") ? MA_WIN : MA_STD; p.coMa = true; }
  if (nen) for (int i = 0; i < 256; i++) { p.uni[i] = nen[i]; p.ten[i] = nen[i] ? tenCuaUni(nen[i]) : nullptr; }
  const Gt df = t.lay(e, "Differences", vTam);
  if (df.k == K_MANG) {
    int c = 0;
    for (uint32_t i = 0; i < df.n; i++) {
      const Gt x = t.o(df, i, vTam);
      if (x.laSo()) c = x.ng();
      else if (x.k == K_TEN) {
        if (c >= 0 && c < 256) {
          char* s = static_cast<char*>(v.xin(size_t(x.n) + 1));
          if (!s) break;
          std::memcpy(s, x.s, size_t(x.n) + 1);
          p.ten[c] = s;
          uint32_t u[2];
          p.uni[c] = uniCuaTen(s, u, 2) == 1 && u[0] < 65536 ? uint16_t(u[0]) : 0;
        }
        c++;
      }
    }
  }
  if (p.t3) {
    if (!docMaTran(t, t.lay(d, "FontMatrix", vTam), vTam, p.fm)) p.fm = MaTran{0.001f, 0, 0, 0.001f, 0, 0};
    const Gt lau = g.k == K_REF ? t.giai(g, v) : d;  // hai từ điển này giữ qua nhiều trang nên phải nằm trong vùng của kho phông
    p.charProcs = t.lay(lau, "CharProcs", v);
    p.taiNguyen = t.lay(lau, "Resources", v);
  }
  return true;
}

bool BoPhong::napCid(Tep& t, const Gt& d, Phong& p, Vung& vTam) {
  p.cid = true;
  const Gt df = t.o(t.lay(d, "DescendantFonts", vTam), 0, vTam);
  if (!df.td()) return false;
  napMoTa(t, t.lay(df, "FontDescriptor", vTam), p, vTam);
  const Gt e = t.lay(d, "Encoding", vTam);
  if (e.k == K_TEN) {
    const size_t n = std::strlen(e.s);
    p.doc = n > 2 && !std::strcmp(e.s + n - 2, "-V");
    if (std::strstr(e.s, "UCS2") || std::strstr(e.s, "UTF16")) p.utf16 = true;
  } else if (e.k == K_DONG) {
    GiuLuong l(t.moDong(e, vTam));
    p.maHoa = l.p ? new (std::nothrow) CMap() : nullptr;
    if (p.maHoa) { docCMap(*l.p, *p.maHoa, false); p.doc = p.maHoa->doc; if (!p.maHoa->nKg || !p.maHoa->m.n) { delete p.maHoa; p.maHoa = nullptr; } }
  }
  const Gt m = t.lay(df, "CIDToGIDMap", vTam);
  if (m.k == K_DONG) {
    Khoi k;
    if (t.docHet(m, vTam, k, 131072)) {
      uint8_t* q = static_cast<uint8_t*>(v.xin(k.n));
      if (q) { std::memcpy(q, k.p, k.n); p.gid = q; p.nGid = uint32_t(k.n); }
    }
  }
  const Gt tu = t.lay(d, "ToUnicode", vTam);
  if (tu.k == K_TEN && !std::strncmp(tu.s, "Identity", 8)) p.maUni = true;
  else if (!p.toUni && p.tep == TP_KHONG && !p.maHoa) (m.k == K_DONG ? p.maUni : p.gidChuan) = true;  // phông không kèm, không bảng mã: đoán
  p.dw = t.lay(df, "DW", vTam).so(1000);
  const Gt W = t.lay(df, "W", vTam);
  if (W.k == K_MANG) {
    Mang<RongCid> r;
    auto them = [&](int lo, int hi, float w) {
      if (lo < 0 || hi < lo || lo > 65535 || !std::isfinite(w) || r.n >= 40000) return;
      if (hi > 65535) hi = 65535;
      if (r.n && r.cuoi().w == w && int(r.cuoi().hi) + 1 == lo) r.cuoi().hi = uint16_t(hi);
      else r.them({uint16_t(lo), uint16_t(hi), w});
    };
    for (uint32_t i = 0; i + 1 < W.n;) {
      const int c = t.o(W, i, vTam).ng(-1);
      const Gt x = t.o(W, i + 1, vTam);
      if (x.k == K_MANG) {
        for (uint32_t j = 0; j < x.n && j < 65536; j++) them(c + int(j), c + int(j), t.o(x, j, vTam).so());
        i += 2;
      } else { them(c, x.ng(-1), t.o(W, i + 2, vTam).so()); i += 3; }
    }
    if (r.n) {
      std::sort(r.p, r.p + r.n, [](const RongCid& a, const RongCid& b) { return a.lo < b.lo; });
      p.w = v.xinMang<RongCid>(r.n);
      if (p.w) { std::memcpy(p.w, r.p, r.n * sizeof(RongCid)); p.nw = r.n; }
    }
  }
  return true;
}

// ================================================================ Type1
static void giaiEexec(uint8_t* p, uint32_t n, uint16_t r) {
  for (uint32_t i = 0; i < n; i++) { const uint8_t c = p[i]; p[i] = uint8_t(c ^ r >> 8); r = uint16_t((c + r) * 52845u + 22719u); }
}
static const uint8_t* timKhoi(const uint8_t* p, uint32_t n, const char* s) {
  const size_t m = std::strlen(s);
  if (n < m) return nullptr;
  for (const uint8_t *q = p, *het = p + n - m + 1; q < het; q++) {
    q = static_cast<const uint8_t*>(std::memchr(q, s[0], size_t(het - q)));
    if (!q) return nullptr;
    if (!std::memcmp(q, s, m)) return q;
  }
  return nullptr;
}

bool Type1::mo(const uint8_t* d, uint32_t n) {
  if (!d_.cap(n + 1)) return false;
  // bỏ vỏ PFB nếu có
  uint32_t m = 0;
  if (n > 6 && d[0] == 0x80) {
    uint32_t i = 0;
    while (i + 6 <= n && d[i] == 0x80 && (d[i + 1] == 1 || d[i + 1] == 2)) {
      uint32_t k = d[i + 2] | uint32_t(d[i + 3]) << 8 | uint32_t(d[i + 4]) << 16 | uint32_t(d[i + 5]) << 24;
      i += 6;
      if (k > n - i) k = n - i;
      std::memcpy(d_.p + m, d + i, k);
      m += k; i += k;
    }
  } else { std::memcpy(d_.p, d, n); m = n; }
  d_.p[m] = 0;
  uint8_t* b = d_.p;
  const uint8_t* ee = timKhoi(b, m, "eexec");
  const uint32_t nRo = ee ? uint32_t(ee - b) : m;

  // phần rõ: FontMatrix, Encoding
  uint8_t bo[128];
  if (const uint8_t* q = timKhoi(b, nRo, "/FontMatrix")) {
    LuongNho l(q + 11, uint32_t(b + nRo - q - 11));
    Dem de(&l, bo, sizeof bo);
    PhanTich pt(de, v_);
    Gt g = pt.doc();
    if (g.k == K_MANG && g.n >= 6 && g.g[0].so() != 0) fm = MaTran{g.g[0].so(), g.g[1].so(), g.g[2].so(), g.g[3].so(), g.g[4].so(), g.g[5].so()};
  }
  bool chuan = true;
  if (const uint8_t* q = timKhoi(b, nRo, "/Encoding")) {
    LuongNho l(q + 9, uint32_t(b + nRo - q - 9));
    Dem de(&l, bo, sizeof bo);
    PhanTich pt(de, v_);
    int so = -1;
    for (int i = 0; i < 6000; i++) {
      const Gt g = pt.doc();
      if (g.k == K_HET || g.lenh("readonly") || g.lenh("StandardEncoding")) break;
      if (g.lenh("def") && !chuan) break;
      if (g.k == K_NGUYEN) so = g.i;
      else if (g.k == K_TEN) { if (so >= 0 && so < 256 && std::strcmp(g.s, ".notdef")) { ma_[so] = g.s; chuan = false; } so = -1; }
    }
  }
  if (chuan) for (int i = 0; i < 256; i++) ma_[i] = MA_STD[i] ? tenCuaUni(MA_STD[i]) : nullptr;
  if (!ee) return false;

  // phần mã hoá
  uint32_t i = nRo + 5;
  while (i < m && (b[i] == ' ' || b[i] == '\t' || b[i] == '\r' || b[i] == '\n')) i++;
  bool hex = m - i >= 4;
  for (uint32_t k = 0; hex && k < 4; k++) if (!((b[i + k] >= '0' && b[i + k] <= '9') || ((b[i + k] | 32) >= 'a' && (b[i + k] | 32) <= 'f'))) hex = false;
  uint32_t het = m;
  if (hex) {
    uint32_t o = i; int cao = -1;
    for (uint32_t k = i; k < m; k++) {
      const int c = b[k], h = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
      if (h < 0) continue;
      if (cao < 0) cao = h; else { b[o++] = uint8_t(cao << 4 | h); cao = -1; }
    }
    het = o;
  }
  if (het - i < 8) return false;
  giaiEexec(b + i, het - i, 55665);
  i += 4;
  if (const uint8_t* q = timKhoi(b + i, het - i, "/lenIV")) lenIV_ = std::atoi(reinterpret_cast<const char*>(q) + 6);
  // Quét: "dup số dài RD <byte>" cho Subrs, "/tên dài RD <byte>" cho CharStrings
  bool cs = false;
  const char* ten = nullptr;
  int32_t so[2] = {-1, -1};
  while (i < het) {
    const uint8_t c = b[i];
    if (laTrang(c)) { i++; continue; }
    uint32_t j = i + 1;
    while (j < het && !laTrang(b[j]) && b[j] != '/' && b[j] != '{' && b[j] != '}' && b[j] != '[' && b[j] != ']') j++;
    const uint32_t dai = j - i;
    const char* s = reinterpret_cast<const char*>(b + i);
    if (c == '/') {
      if (dai == 12 && !std::memcmp(s, "/CharStrings", 12)) { cs = true; ten = nullptr; }
      else if (cs && dai > 1 && dai < 100) {
        char* t = static_cast<char*>(v_.xin(dai));
        if (!t) break;
        std::memcpy(t, s + 1, dai - 1); t[dai - 1] = 0;
        ten = t;
      }
      so[0] = so[1] = -1;
    } else if (c >= '0' && c <= '9') {
      int32_t x = 0;
      for (uint32_t k = i; k < j && b[k] >= '0' && b[k] <= '9' && x < 10000000; k++) x = x * 10 + b[k] - '0';
      so[0] = so[1]; so[1] = x;
    } else if (so[1] >= 0 && ((cs && ten) || (!cs && so[0] >= 0)) && ((dai == 2 && (!std::memcmp(s, "RD", 2) || !std::memcmp(s, "-|", 2))))) {
      const uint32_t dau = j + 1, k = uint32_t(so[1]);
      if (dau > het || k > het - dau) break;
      int bo2 = lenIV_;
      if (bo2 >= 0) giaiEexec(b + dau, k, 4330); else bo2 = 0;
      const Muc mu{ten, dau + uint32_t(bo2), k > uint32_t(bo2) ? k - uint32_t(bo2) : 0};
      if (cs) { if (!glyph_.them(mu)) break; ten = nullptr; }
      else if (so[0] < 20000) {
        while (sub_.n <= uint32_t(so[0])) if (!sub_.them({nullptr, 0, 0})) return false;
        sub_[uint32_t(so[0])] = mu;
      }
      so[0] = so[1] = -1;
      i = dau + k;
      continue;
    } else if (cs && glyph_.n && dai == 3 && !std::memcmp(s, "end", 3)) break;
    i = j;
  }
  return glyph_.n > 0;
}
const Type1::Muc* Type1::tim(const char* ten) const {
  if (ten) for (uint32_t i = 0; i < glyph_.n; i++) if (!std::strcmp(glyph_[i].ten, ten)) return &glyph_[i];
  return nullptr;
}

struct Type1::Chay {
  ButVe& b;
  float x = 0, y = 0, sbx = 0, st[48], ps[24], fx[7], fy[7];
  int n = 0, nps = 0, nf = 0, lenh = 0;
  bool flex = false, xong = false, trongSeac = false;
  explicit Chay(ButVe& bu) : b(bu) {}
  void day(float f) { if (n < 48) st[n++] = f; }
  float a(int i) const { return i < n && i >= 0 ? st[i] : 0; }
  void den(float dx, float dy) {
    x += dx; y += dy;
    if (flex) { if (nf < 7) { fx[nf] = x; fy[nf] = y; nf++; } } else b.toi(x, y);
  }
  void ke(float dx, float dy) { x += dx; y += dy; b.thang(x, y); }
  void cg(float a1, float b1, float a2, float b2, float a3, float b3) {
    const float x1 = x + a1, y1 = y + b1, x2 = x1 + a2, y2 = y1 + b2;
    x = x2 + a3; y = y2 + b3;
    b.cong(x1, y1, x2, y2, x, y);
  }
};

bool Type1::chay(uint32_t cho, uint32_t n, Chay& c, int sau) {
  if (sau > 10) return false;
  const uint8_t *p = d_.p + cho, *het = p + n;
  while (p < het && !c.xong) {
    if (++c.lenh > 30000) return false;
    const int o = *p++;
    if (o >= 32) {
      if (o <= 246) c.day(float(o - 139));
      else if (o < 255) { if (p >= het) return false; const int e = *p++; c.day(float(o <= 250 ? (o - 247) * 256 + e + 108 : -(o - 251) * 256 - e - 108)); }
      else { if (het - p < 4) return false; c.day(float(int32_t(uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]))); p += 4; }
      continue;
    }
    bool xoa = true;
    switch (o) {
      case 4: c.den(0, c.a(0)); break;
      case 5: c.ke(c.a(0), c.a(1)); break;
      case 6: c.ke(c.a(0), 0); break;
      case 7: c.ke(0, c.a(0)); break;
      case 8: c.cg(c.a(0), c.a(1), c.a(2), c.a(3), c.a(4), c.a(5)); break;
      case 10: {
        xoa = false;
        if (!c.n) return false;
        const int i = int(c.st[--c.n]);
        if (i < 0 || uint32_t(i) >= sub_.n || !chay(sub_[uint32_t(i)].cho, sub_[uint32_t(i)].n, c, sau + 1)) return false;
        break;
      }
      case 11: return true;
      case 13: if (!c.trongSeac) { c.sbx = c.a(0); c.x = c.a(0); c.y = 0; } else { c.x += c.a(0); } break;
      case 14: c.xong = true; break;
      case 21: c.den(c.a(0), c.a(1)); break;
      case 22: c.den(c.a(0), 0); break;
      case 30: c.cg(0, c.a(0), c.a(1), c.a(2), c.a(3), 0); break;
      case 31: c.cg(c.a(0), 0, c.a(1), c.a(2), 0, c.a(3)); break;
      case 12: {
        if (p >= het) return false;
        const int e = *p++;
        if (e == 6) {  // seac: chữ nền và dấu theo StandardEncoding
          if (c.trongSeac) return false;
          const float asb = c.a(0), adx = c.a(1), ady = c.a(2);
          const int bc = int(c.a(3)) & 255, ac = int(c.a(4)) & 255;
          const Muc *g1 = tim(MA_STD[bc] ? tenCuaUni(MA_STD[bc]) : nullptr), *g2 = tim(MA_STD[ac] ? tenCuaUni(MA_STD[ac]) : nullptr);
          const float sbx = c.sbx;
          c.trongSeac = true;
          if (g1) { c.n = 0; c.x = c.y = 0; chay(g1->cho, g1->n, c, sau + 1); }
          c.xong = false; c.n = 0; c.flex = false;
          if (g2) { c.x = sbx + adx - asb; c.y = ady; chay(g2->cho, g2->n, c, sau + 1); }
          c.xong = true;
        } else if (e == 7) { c.sbx = c.a(0); c.x = c.a(0); c.y = c.a(1); }
        else if (e == 12) { xoa = false; if (c.n >= 2) { const float m = c.st[c.n - 1]; c.st[c.n - 2] = m != 0 ? c.st[c.n - 2] / m : 0; c.n--; } }
        else if (e == 16) {
          xoa = false;
          if (c.n < 2) return false;
          const int os = int(c.st[--c.n]);
          int k = int(c.st[--c.n]);
          if (k < 0 || k > c.n) return false;
          c.nps = 0;
          if (os == 1) { c.flex = true; c.nf = 0; }
          else if (os == 0 && c.flex) {
            c.flex = false;
            if (c.nf == 7) { c.b.cong(c.fx[1], c.fy[1], c.fx[2], c.fy[2], c.fx[3], c.fy[3]); c.b.cong(c.fx[4], c.fy[4], c.fx[5], c.fy[5], c.fx[6], c.fy[6]); }
            c.ps[c.nps++] = c.y; c.ps[c.nps++] = c.x;
          } else if (os != 2) for (int i = 0; i < k && c.nps < 24; i++) c.ps[c.nps++] = c.st[c.n - 1 - i];
          c.n -= k;
        } else if (e == 17) { xoa = false; c.day(c.nps ? c.ps[--c.nps] : 0); }
        break;
      }
      default: break;  // hstem, vstem, closepath
    }
    if (xoa) c.n = 0;
  }
  return true;
}
bool Type1::ve(const char* ten, ButVe& b) {
  const Muc* g = tim(ten);
  if (!g) return false;
  Chay c(b);
  return chay(g->cho, g->n, c, 0);
}

}  // namespace pdf
}  // namespace kg
