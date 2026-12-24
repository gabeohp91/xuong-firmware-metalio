// Cấu trúc tệp PDF: tách từ, bảng xref, dòng đối tượng, dựng lại bảng khi tệp hỏng.
#include "kg_pdf_noi.h"

namespace kg {
namespace pdf {

// ================================================================ tách từ
static inline int hexSo(int c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

Gt PhanTich::chuoi(Kieu k) {
  Gt g;
  char* p = static_cast<char*>(v.xin(size_t(ch_.n) + 1));
  if (!p) return g;
  if (ch_.n) std::memcpy(p, ch_.p, ch_.n);
  p[ch_.n] = 0;
  g.k = k; g.n = ch_.n; g.s = p;
  return g;
}

Gt PhanTich::chuoiNgoac() {
  ch_.n = 0;
  int mo = 1;
  for (;;) {
    int c = d.lay();
    if (c < 0) break;
    if (c == '(') mo++;
    else if (c == ')') { if (--mo == 0) break; }
    else if (c == '\r') { if (d.xem() == '\n') d.lay(); c = '\n'; }
    else if (c == '\\') {
      c = d.lay();
      if (c < 0) break;
      switch (c) {
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
        case 'b': c = 8; break;
        case 'f': c = 12; break;
        case '\r': if (d.xem() == '\n') d.lay(); continue;
        case '\n': continue;
        default:
          if (c >= '0' && c <= '7') {
            int o = c - '0';
            for (int k = 0; k < 2; k++) { int e = d.xem(); if (e < '0' || e > '7') break; o = o * 8 + e - '0'; d.lay(); }
            c = o & 255;
          }
      }
    }
    if (!ch_.them(char(c))) break;
  }
  return chuoi(K_CHUOI);
}

Gt PhanTich::chuoiHex() {
  ch_.n = 0;
  int cao = -1;
  for (;;) {
    int c = d.lay();
    if (c < 0 || c == '>') break;
    int h = hexSo(c);
    if (h < 0) continue;
    if (cao < 0) cao = h;
    else { if (!ch_.them(char(cao << 4 | h))) break; cao = -1; }
  }
  if (cao >= 0) ch_.them(char(cao << 4));
  return chuoi(K_CHUOI);
}

Gt PhanTich::so(int c) {
  bool am = false, thuc = false, coChuSo = false, tran = false;
  uint32_t m = 0;       // phần định trị
  int e10 = 0;          // số mũ phải nhân
  uint64_t du = 0;      // số nguyên dài: giữ đủ chữ số
  while (c == '+' || c == '-') { if (c == '-') am = true; c = d.xem(); if (c == '+' || c == '-' || c == '.' || (c >= '0' && c <= '9')) d.lay(); else break; }
  for (;;) {
    if (c >= '0' && c <= '9') {
      coChuSo = true;
      if (m < 200000000u) { m = m * 10 + uint32_t(c - '0'); if (thuc) e10--; }
      else if (!thuc) { if (!tran) du = m; e10++; tran = true; if (du < 100000000000ull) du = du * 10 + uint32_t(c - '0'); }
    } else if (c == '.' && !thuc) thuc = true;
    c = d.xem();
    if (!((c >= '0' && c <= '9') || c == '.' || c == '-')) break;
    d.lay();
    if (c == '-') {  // "12-34": bỏ phần sau
      while ((c = d.xem()) == '-' || c == '.' || (c >= '0' && c <= '9')) d.lay();
      break;
    }
  }
  Gt g;
  if (!coChuSo) return gtSo(0);
  if (!thuc && !tran) { g.k = K_NGUYEN; g.i = am ? -int32_t(m) : int32_t(m); return g; }
  static const float MU[] = {1.f, 10.f, 100.f, 1e3f, 1e4f, 1e5f, 1e6f, 1e7f, 1e8f, 1e9f, 1e10f};
  float f = float(m);
  while (e10 < 0) { int k = -e10 > 10 ? 10 : -e10; f /= MU[k]; e10 += k; }
  while (e10 > 0 && f < 1e30f) { int k = e10 > 10 ? 10 : e10; f *= MU[k]; e10 -= k; }
  if (tran && !thuc && du <= 2147483647u) { g.k = K_NGUYEN; g.i = am ? -int32_t(du) : int32_t(du); return g; }
  if (tran && !thuc && du <= 0xFFFFFFFFu) g.n = am ? 0u - uint32_t(du) : uint32_t(du);  // 32 bit không dấu, dùng cho /P của khoá
  g.k = K_THUC; g.f = am ? -f : f;
  return g;
}

Gt PhanTich::gom(bool mang, int sau) {
  const uint32_t goc = nx_.n;
  for (;;) {
    Gt g = doc(sau + 1);
    if (g.k == K_HET) break;
    if (g.k == K_LENH) {
      const char* s = g.s;
      if (s[0] == ']' || (s[0] == '>' && s[1] == '>')) break;
      if (s[0] == 'R' && !s[1]) {
        if (nx_.n >= goc + 2 && nx_[nx_.n - 1].k == K_NGUYEN && nx_[nx_.n - 2].k == K_NGUYEN) {
          Gt r = gtRef(uint32_t(nx_[nx_.n - 2].i), uint32_t(nx_[nx_.n - 1].i));
          nx_.n -= 2;
          nx_.them(r);
        }
        continue;
      }
      if (!std::strcmp(s, "endobj") || !std::strcmp(s, "endstream") || !std::strcmp(s, "stream")) break;
      continue;
    }
    if (!nx_.them(g)) break;
  }
  Gt r;
  const uint32_t n = nx_.n - goc;
  if (mang) {
    Gt* p = v.xinMang<Gt>(n);
    if (p) { for (uint32_t i = 0; i < n; i++) p[i] = nx_[goc + i]; r.k = K_MANG; r.n = n; r.g = p; }
  } else {
    Gt* p = v.xinMang<Gt>(n + 2);
    if (p) {
      uint32_t m = 0, i = goc;
      while (i + 1 < nx_.n) {
        if (nx_[i].k != K_TEN) { i++; continue; }
        p[2 * m] = nx_[i]; p[2 * m + 1] = nx_[i + 1];
        m++; i += 2;
      }
      p[2 * m] = Gt(); p[2 * m + 1] = Gt();
      r.k = K_TUDIEN; r.n = m; r.g = p;
    }
  }
  nx_.n = goc;
  return r;
}

Gt PhanTich::doc(int sau) {
  static const char NGOAC[][3] = {"]", ">>", "{", "}"};
  Gt g;
  for (;;) {
    int c = d.lay();
    if (c < 0) { g.k = K_HET; return g; }
    if (laTrang(c) || c == ')') continue;
    if (c == '%') { while ((c = d.lay()) >= 0 && c != '\n' && c != '\r') {} continue; }
    if (c == '/') {
      ch_.n = 0;
      while ((c = d.xem()) >= 0 && !laTrang(c) && !laTach(c)) {
        d.lay();
        if (c == '#') {
          int h = hexSo(d.xem());
          if (h >= 0) { d.lay(); int l = hexSo(d.xem()); if (l >= 0) { d.lay(); c = h << 4 | l; } else c = h; if (!c) c = '?'; }
        }
        if (ch_.n < 1000) ch_.them(char(c));
      }
      return chuoi(K_TEN);
    }
    if (c == '(') return chuoiNgoac();
    if (c == '<') {
      if (d.xem() != '<') return chuoiHex();
      d.lay();
      if (sau >= SAU_GT) return g;
      return gom(false, sau);
    }
    if (c == '[') { if (sau >= SAU_GT) return g; return gom(true, sau); }
    if (c == ']' || c == '{' || c == '}' || c == '>') {
      if (c == '>') { if (d.xem() == '>') d.lay(); else continue; }
      g.k = K_LENH; g.s = NGOAC[c == ']' ? 0 : c == '>' ? 1 : c == '{' ? 2 : 3]; g.n = 1;
      return g;
    }
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') return so(c);
    ch_.n = 0;
    ch_.them(char(c));
    while ((c = d.xem()) >= 0 && !laTrang(c) && !laTach(c)) { d.lay(); if (ch_.n < 64) ch_.them(char(c)); }
    if (ch_.n == 4 && !std::memcmp(ch_.p, "true", 4)) { g.k = K_LOGIC; g.i = 1; return g; }
    if (ch_.n == 5 && !std::memcmp(ch_.p, "false", 5)) { g.k = K_LOGIC; return g; }
    if (ch_.n == 4 && !std::memcmp(ch_.p, "null", 4)) return g;
    g = chuoi(K_LENH);
    if (g.k == K_RONG) { g.k = K_LENH; g.s = "?"; g.n = 1; }
    return g;
  }
}

// ================================================================ đọc tệp qua vài ô nhớ
uint32_t Tep::docTho(uint32_t cho, void* ra, uint32_t n) {
  if (cho >= co) return 0;
  if (n > co - cho) n = co - cho;
  uint8_t* r = static_cast<uint8_t*>(ra);
  uint32_t xong = 0;
  while (xong < n) {
    uint32_t c = cho + xong, con = n - xong;
    if (con >= CO_O || !nho_) {
      uint32_t k = ng->doc(c, r + xong, con);
      if (k > con) k = con;
      return xong + k;
    }
    uint32_t dau = c & ~(CO_O - 1);
    int o = -1, cu = 0;
    for (int i = 0; i < int(SO_O); i++) {
      if (oCho_[i] == dau && oLan_[i]) { o = i; break; }
      if (oLan_[i] < oLan_[cu]) cu = i;
    }
    if (o < 0) {
      o = cu;
      oLan_[o] = 0;
      uint32_t k = ng->doc(dau, nho_.p + o * CO_O, CO_O);
      if (!k) return xong;
      oCho_[o] = dau; oCo_[o] = k > CO_O ? CO_O : k;
    }
    oLan_[o] = ++lan_;
    uint32_t i = c - dau;
    if (i >= oCo_[o]) return xong;
    uint32_t k = oCo_[o] - i < con ? oCo_[o] - i : con;
    std::memcpy(r + xong, nho_.p + o * CO_O + i, k);
    xong += k;
  }
  return xong;
}

// ================================================================ bảng xref
bool Tep::datMuc(uint32_t so, uint32_t gt, bool de) {
  if (so >= SO_DT_MAX) return false;
  uint32_t*& b = bang_[so >> 10];
  if (!b) {
    b = static_cast<uint32_t*>(capLon(4096));
    if (!b) return false;
    std::memset(b, 0, 4096);
  }
  if (de || !b[so & 1023]) b[so & 1023] = gt;
  if (so >= soLon_) soLon_ = so + 1;
  return true;
}
void Tep::xoaBang() {
  for (auto& b : bang_) { traLon(b); b = nullptr; }
  soLon_ = 0;
  for (auto& x : dt_) { x.so = 0; x.d.tra(); }
}

void Tep::nhanTrailer(const Gt& d) {
  // Bản mới nhất được đọc trước nên chỉ nhận khi chưa có.
  const Gt* g;
  if (goc.k != K_REF && (g = d.tim("Root")) && g->k == K_REF) goc = *g;
  if (thongTin.k == K_RONG && (g = d.tim("Info")) && g->k == K_REF) thongTin = *g;
  if (maHoaGt_.k == K_RONG && (g = d.tim("Encrypt"))) {
    // chép sang vùng sống lâu: đọc lại từ tệp sau, ở đây chỉ giữ tham chiếu hoặc giá trị (đã nằm trong vt_)
    maHoaGt_ = *g;
  }
  if (idGt_.k == K_RONG && (g = d.tim("ID"))) idGt_ = *g;
}

bool Tep::docBangDong(const Gt& d) {
  int w[3] = {0, 0, 0};
  const Gt* W = d.tim("W");
  if (!W || W->k != K_MANG || W->n < 3) return false;
  for (int i = 0; i < 3; i++) { w[i] = W->g[i].ng(); if (w[i] < 0 || w[i] > 8) return false; }
  const int dai = w[0] + w[1] + w[2];
  if (dai <= 0) return false;
  GiuLuong l(moDong(d, vt_));
  if (!l.p) return false;
  uint8_t bo[512];
  Dem m(l.p, bo, sizeof bo);
  const Gt* I = d.tim("Index");
  const uint32_t nI = I && I->k == K_MANG ? I->n / 2 : 1;
  for (uint32_t k = 0; k < nI; k++) {
    uint32_t dau = 0, n = SO_DT_MAX;
    if (I && I->k == K_MANG) {
      int a = I->g[2 * k].ng(-1), b = I->g[2 * k + 1].ng(-1);
      if (a < 0 || b < 0) continue;
      dau = uint32_t(a); n = uint32_t(b);
    }
    for (uint32_t i = 0; i < n; i++) {
      uint32_t t[3] = {1, 0, 0};
      for (int j = 0; j < 3; j++) {
        uint32_t x = 0;
        for (int q = 0; q < w[j]; q++) { int c = m.lay(); if (c < 0) return true; x = x << 8 | uint32_t(c); }
        if (w[j]) t[j] = x;
      }
      if (dau + i >= SO_DT_MAX) continue;
      uint32_t gt = 1;
      if (t[0] == 1) { if (t[1] && t[1] < co - lech_ && t[1] + lech_ < 0x80000000u) gt = t[1] + lech_; }
      else if (t[0] == 2 && t[1] && t[1] < SO_DT_MAX) gt = 0x80000000u | t[1];
      if (!datMuc(dau + i, gt, false)) return false;
    }
  }
  return true;
}

// Đọc một số nguyên không dấu, bỏ khoảng trắng phía trước; không có thì trả false và không nuốt ký tự lạ.
static bool soTran(Dem& d, uint32_t& r) {
  int c;
  while ((c = d.xem()) >= 0 && laTrang(c)) d.lay();
  if (c < '0' || c > '9') return false;
  uint32_t x = 0;
  while ((c = d.xem()) >= '0' && c <= '9') { d.lay(); x = x > 400000000u ? 0xffffffffu : x * 10 + uint32_t(c - '0'); }
  r = x;
  return true;
}

bool Tep::docMotBang(uint32_t cho, uint32_t& truoc, uint32_t& xrefStm) {
  truoc = xrefStm = 0;
  if (cho >= co) return false;
  uint8_t bo[512];
  LuongTep l(*this, cho, co - cho);
  Dem d(&l, bo, sizeof bo);
  while (d.xem() >= 0 && laTrang(d.xem())) d.lay();
  Gt td;
  if (d.xem() == 'x') {
    for (const char* q = "xref"; *q; q++) if (d.lay() != *q) return false;
    uint32_t dau, n;
    while (soTran(d, dau)) {
      if (!soTran(d, n)) return false;
      for (uint32_t i = 0; i < n; i++) {
        uint32_t a, g;
        if (!soTran(d, a) || !soTran(d, g)) break;
        int c;
        while ((c = d.xem()) == ' ') d.lay();
        if (c != 'n' && c != 'f') return false;
        d.lay();
        if (i == 0 && dau == 1 && c == 'f' && g == 65535) dau = 0;  // có phần mềm đánh số lệch một
        const uint32_t so = dau + i;
        if (so >= SO_DT_MAX || so < dau) continue;
        uint32_t gt = 1;
        if (c == 'n' && a && a < co - lech_ && a + lech_ < 0x80000000u) gt = a + lech_;
        if (!datMuc(so, gt, false)) return false;
      }
    }
    PhanTich pt(d, vt_);
    if (!pt.doc().lenh("trailer")) return false;
    td = pt.doc();
    if (td.k != K_TUDIEN) return false;
  } else {
    if (!docTai(cho, 0xffffffffu, td, vt_, false) || td.k != K_DONG) return false;
    const Gt* ty = td.tim("Type");
    if (!ty || !ty->ten("XRef") || !docBangDong(td)) return false;
  }
  nhanTrailer(td);
  const Gt* p = td.tim("Prev");
  if (p && p->laSo() && p->so() > 0) truoc = uint32_t(p->ng()) + lech_;
  p = td.tim("XRefStm");
  if (p && p->k == K_NGUYEN && p->i > 0) xrefStm = uint32_t(p->i) + lech_;
  return true;
}

bool Tep::docBang(uint32_t cho) {
  Mang<uint32_t> da;
  bool dau = true;
  while (cho) {
    for (uint32_t i = 0; i < da.n; i++) if (da[i] == cho) return goc.k == K_REF;  // vòng lặp
    if (da.n >= 2000 || !da.them(cho)) break;
    uint32_t truoc, xs;
    if (!docMotBang(cho, truoc, xs)) return false;
    if (xs) { uint32_t a, b; docMotBang(xs, a, b); }
    cho = truoc;
    dau = false;
  }
  return !dau && goc.k == K_REF;
}

// ================================================================ dựng lại bảng: quét cả tệp tìm "n g obj"
bool Tep::dungLaiBang() {
  if (daDungLai) return false;
  daDungLai = true;
  Khoi k(16384);
  if (!k) return false;
  xoaBang();
  goc = Gt();
  Mang<uint32_t> dongDT, trailer, xrefD;
  uint32_t catalog = 0;
  uint32_t so1 = 0, cho1 = 0, so2 = 0, cho2 = 0;  // hai số gần nhất và chỗ bắt đầu
  int nSo = 0;                                    // đang có mấy số liền nhau
  bool trongSo = false;
  char tu[12]; int nTu = 0;                       // từ đang gom (chữ cái hoặc tên)
  uint32_t dangO = 0, choO = 0;                   // đối tượng gần nhất
  bool xetTen = false;
  uint8_t cu = ' ';
  for (uint32_t vt = 0; vt < co;) {
    uint32_t n = ng->doc(vt, k.p, uint32_t(k.n));
    if (!n || n > k.n) break;
    for (uint32_t i = 0; i < n; i++) {
      const uint8_t c = k.p[i];
      const bool chuSo = c >= '0' && c <= '9';
      if (nTu && !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {  // hết từ
        tu[nTu < 11 ? nTu : 11] = 0;
        if (xetTen) {
          if (!std::strcmp(tu, "ObjStm")) { if (dangO && (!dongDT.n || dongDT.cuoi() != dangO)) dongDT.them(dangO); }
          else if (!std::strcmp(tu, "XRef")) { if (choO) xrefD.them(choO); }
          else if (!std::strcmp(tu, "Catalog")) { if (dangO) catalog = dangO; }
        } else if (!std::strcmp(tu, "trailer")) trailer.them(vt + i);
        nTu = 0;
        xetTen = false;
      }
      if (chuSo) {
        if (!trongSo) {
          if (laTrang(cu) || laTach(cu) || cu == 'j' || cu == 'm' || cu == 'f') {
            trongSo = true;
            if (nSo && laTrang(cu)) { so1 = so2; cho1 = cho2; nSo = 2; } else nSo = 1;
            so2 = 0; cho2 = vt + i;
          }
        }
        if (trongSo && so2 < 100000000u) so2 = so2 * 10 + uint32_t(c - '0');
      } else {
        trongSo = false;
        if (laTrang(c)) {
        } else {
          if (c == '/') { xetTen = true; nTu = 0; nSo = 0; }
          else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            if (nTu < 11) tu[nTu++] = char(c); else nTu = 11;
            if (!xetTen && nTu == 3 && c == 'j' && tu[0] == 'o' && tu[1] == 'b' && nSo == 2) {
              if (so1 && so1 < SO_DT_MAX && cho1 < 0x80000000u) { datMuc(so1, cho1 ? cho1 : 0, true); dangO = so1; choO = cho1; }
              nSo = 0;
              nTu = 0;
            } else if (nTu == 1 && c != 'o') nSo = 0;
          } else nSo = 0;
        }
      }
      cu = c;
    }
    vt += n;
  }
  k.tra();
  if (!soLon_) return false;
  // trailer ở cuối tệp mới hơn
  uint8_t bo[256];
  for (uint32_t i = trailer.n; i-- > 0 && i + 20 > trailer.n;) {
    LuongTep l(*this, trailer[i], co - trailer[i]);
    Dem d(&l, bo, sizeof bo);
    PhanTich pt(d, vt_);
    Gt td = pt.doc();
    if (td.k == K_TUDIEN) nhanTrailer(td);
  }
  for (uint32_t i = xrefD.n; i-- > 0 && i + 20 > xrefD.n;) {
    Gt td;
    if (docTai(xrefD[i], 0xffffffffu, td, vt_, false) && td.td()) nhanTrailer(td);
  }
  std::string boQua;
  if (maHoaGt_.k != K_RONG && !ma.co && !moMaHoa(boQua)) return false;
  // đối tượng nằm trong dòng đối tượng; dòng ở cuối tệp mới hơn nên ghi đè dòng trước
  for (uint32_t i = 0; i < dongDT.n; i++) {
    DongDT* x = moDongDT(dongDT[i]);
    if (!x) continue;
    LuongNho l(x->d.p, uint32_t(x->d.n));
    Dem d(&l, bo, sizeof bo);
    for (uint32_t j = 0; j < x->n; j++) {
      uint32_t so, cho;
      if (!soTran(d, so) || !soTran(d, cho)) break;
      if (!so || so >= SO_DT_MAX) continue;
      const uint32_t cuM = muc(so);
      if (cuM > 1 && !(cuM & 0x80000000u) && cuM > (muc(dongDT[i]) & 0x7fffffffu)) continue;
      datMuc(so, 0x80000000u | dongDT[i], true);
    }
  }
  if (goc.k == K_REF) {
    Vung tam(1 << 18, 4096);
    Gt g;
    if (!nap(uint32_t(goc.i), g, tam) || !g.tim("Pages")) goc = Gt();
  }
  if (goc.k != K_REF) {
    if (!catalog) {  // Catalog có thể nằm trong dòng đối tượng
      for (uint32_t so = 1; so < soLon_ && !catalog; so++) {
        if (!(muc(so) & 0x80000000u)) continue;
        Vung tam(1 << 18, 4096);
        Gt g;
        if (nap(so, g, tam)) { const Gt* ty = g.tim("Type"); if (ty && ty->ten("Catalog")) catalog = so; }
      }
    }
    if (catalog) goc = gtRef(catalog);
  }
  return true;
}

// ================================================================ đối tượng
bool Tep::hetDongTai(uint32_t cho) {
  uint8_t b[24];
  uint32_t n = docTho(cho, b, sizeof b), i = 0;
  while (i < n && laTrang(b[i])) i++;
  return (n - i >= 9 && !std::memcmp(b + i, "endstream", 9)) || (n - i >= 6 && !std::memcmp(b + i, "endobj", 6));
}
uint32_t Tep::timHetDong(uint32_t cho) {
  uint8_t b[520];
  uint32_t vt = cho;
  while (vt < co && vt - cho < (64u << 20)) {
    uint32_t n = docTho(vt, b, 512);
    if (n < 9) break;
    for (uint32_t i = 0; i + 9 <= n; i++) {
      const uint8_t* q = static_cast<const uint8_t*>(std::memchr(b + i, 'e', n - 8 - i));
      if (!q) break;
      i = uint32_t(q - b);
      if (!std::memcmp(q, "endstream", 9)) {
        uint32_t het = vt + i;
        uint8_t c[2];
        if (het >= cho + 2 && docTho(het - 2, c, 2) == 2) {
          if (c[1] == '\n') het -= c[0] == '\r' ? 2 : 1;
          else if (c[1] == '\r') het -= 1;
        }
        return het - cho;
      }
    }
    vt += n - 8;
  }
  return co - cho;
}

void Tep::giaiMaGt(Gt& g, const uint8_t* khoa, int nk, int sau) {
  if (sau > SAU_GT) return;
  if (g.k == K_CHUOI) {
    char* p = const_cast<char*>(g.s);
    g.n = giaiMaTaiCho(reinterpret_cast<uint8_t*>(p), g.n, ma.chuoi, khoa, nk);
    p[g.n] = 0;
  } else if (g.k == K_MANG) {
    for (uint32_t i = 0; i < g.n; i++) giaiMaGt(const_cast<Gt&>(g.g[i]), khoa, nk, sau + 1);
  } else if (g.td()) {
    for (uint32_t i = 0; i < g.n; i++) giaiMaGt(const_cast<Gt&>(g.g[2 * i + 1]), khoa, nk, sau + 1);
  }
}

bool Tep::docTai(uint32_t cho, uint32_t so, Gt& ra, Vung& v, bool giaiMa) {
  if (cho >= co) return false;
  uint8_t bo[256];
  LuongTep l(*this, cho, co - cho);
  Dem d(&l, bo, sizeof bo);
  uint32_t soThat, gen;
  if (!soTran(d, soThat) || !soTran(d, gen)) return false;
  while (d.xem() >= 0 && laTrang(d.xem())) d.lay();
  if (d.lay() != 'o' || d.lay() != 'b' || d.lay() != 'j') return false;
  if (so != 0xffffffffu && so != soThat) return false;
  PhanTich pt(d, v);
  ra = pt.doc();
  if (ra.k == K_LENH || ra.k == K_HET) ra = Gt();
  if (ra.k == K_NGUYEN) {
    Gt b = pt.doc();
    if (b.k == K_NGUYEN && pt.doc().lenh("R")) ra = gtRef(uint32_t(ra.i), uint32_t(b.i));
    return true;
  }
  if (ra.k == K_TUDIEN && pt.doc().lenh("stream")) {
    int c = d.xem();
    while (c == ' ' || c == '\t') { d.lay(); c = d.xem(); }
    if (c == '\r') { d.lay(); if (d.xem() == '\n') d.lay(); }
    else if (c == '\n') d.lay();
    const uint32_t dau = cho + d.cho();
    uint32_t dai = 0;
    const Gt* L = ra.tim("Length");
    Gt len = L ? giai(*L, v) : Gt();
    if (len.k == K_NGUYEN && len.i >= 0 && dau < co && uint32_t(len.i) <= co - dau && hetDongTai(dau + uint32_t(len.i))) dai = uint32_t(len.i);
    else dai = dau < co ? timHetDong(dau) : 0;
    Gt* g = const_cast<Gt*>(ra.g) + 2 * ra.n;
    g[0].k = K_NGUYEN; g[0].i = int32_t(dau); g[0].n = soThat;
    g[1].k = K_NGUYEN; g[1].i = int32_t(dai); g[1].n = gen;
    ra.k = K_DONG;
  }
  if (giaiMa && ma.co && ma.chuoi != MaHoa::KHONG) {
    uint8_t khoa[32]; int nk;
    khoaDoiTuong(ma, ma.chuoi, soThat, gen, khoa, nk);
    giaiMaGt(ra, khoa, nk, 0);
  }
  return true;
}

Tep::DongDT* Tep::moDongDT(uint32_t so) {
  DongDT* cu = &dt_[0];
  for (auto& x : dt_) {
    if (x.so == so && x.d) { x.lan = ++lan_; return &x; }
    if (!x.so || (cu->so && x.lan < cu->lan)) cu = &x;
  }
  const uint32_t m = muc(so);
  if (m <= 1 || (m & 0x80000000u) || sau_ >= SAU_NAP || so == quaCo_) return nullptr;
  sau_++;
  DongDT* kq = nullptr;
  {
    Vung tam(1 << 18, 4096);
    Gt g;
    if (docTai(m, so, g, tam, true) && g.k == K_DONG) {
      const int n = lay(g, "N", tam).ng(), f = lay(g, "First", tam).ng();
      size_t tong = 0;
      for (auto& x : dt_) if (&x != cu) tong += x.d.n;
      if (tong > (1u << 20)) for (auto& x : dt_) { x.so = 0; x.d.tra(); }
      cu->so = 0;
      cu->d.tra();
      Khoi k;
      if (n > 0 && f > 0 && docHet(g, tam, k, 2u << 20) && size_t(f) < k.n) {
        cu->so = so; cu->n = uint32_t(n); cu->dau = uint32_t(f); cu->lan = ++lan_;
        cu->d = static_cast<Khoi&&>(k);
        kq = cu;
      } else quaCo_ = so;
    }
  }
  sau_--;
  return kq;
}

// Có phần mềm dồn cả tệp vào một dòng đối tượng; khi đó giải nén tới đúng chỗ cần chứ không giữ lại.
bool Tep::napDongLon(uint32_t soDong, uint32_t so, Gt& ra, Vung& v) {
  constexpr uint32_t XA = 24u << 20, TONG = 64u << 20;
  const uint32_t m = muc(soDong);
  if (m <= 1 || (m & 0x80000000u) || daLon_ > TONG) return false;
  Vung tam(1 << 18, 4096);
  Gt g;
  if (!docTai(m, soDong, g, tam, true) || g.k != K_DONG) return false;
  const int n = lay(g, "N", tam).ng(), f = lay(g, "First", tam).ng();
  if (n <= 0 || f <= 0) return false;
  GiuLuong l(moDong(g, tam));
  if (!l.p) return false;
  uint8_t bo[512];
  Dem d(l.p, bo, sizeof bo);
  uint32_t a, b = 0;
  bool thay = false;
  for (int i = 0; i < n && !thay && d.cho() < uint32_t(f) && soTran(d, a) && soTran(d, b); i++) thay = a == so;
  if (!thay || b > XA || uint32_t(f) > XA) return false;
  const uint32_t toi = uint32_t(f) + b;
  daLon_ += toi;
  while (d.cho() < toi) if (d.lay() < 0) return false;
  PhanTich pt(d, v);
  ra = pt.doc();
  if (ra.k == K_LENH || ra.k == K_HET) ra = Gt();
  return true;
}

bool Tep::nap(uint32_t so, Gt& ra, Vung& v) {
  ra = Gt();
  for (int lan = 0; lan < 2; lan++) {
    const uint32_t m = muc(so);
    if (m <= 1 || sau_ >= SAU_NAP) return false;
    sau_++;
    bool ok = false, sai = false;
    if (m & 0x80000000u) {
      DongDT* x = moDongDT(m & 0x7fffffffu);
      if (x) {
        uint8_t bo[128];
        uint32_t a, b;
        bool thay = false;
        {
          LuongNho l(x->d.p, x->dau);
          Dem d(&l, bo, sizeof bo);
          for (uint32_t i = 0; i < x->n && soTran(d, a) && soTran(d, b); i++) if (a == so) { thay = true; break; }
        }
        if (thay && b < x->d.n - x->dau) {
          LuongNho l(x->d.p + x->dau + b, uint32_t(x->d.n) - x->dau - b);
          Dem d(&l, bo, sizeof bo);
          PhanTich pt(d, v);
          ra = pt.doc();
          if (ra.k == K_LENH || ra.k == K_HET) ra = Gt();
          ok = true;
        }
      } else ok = napDongLon(m & 0x7fffffffu, so, ra, v);
    } else {
      ok = docTai(m, so, ra, v, true);
      sai = !ok;
    }
    sau_--;
    if (ok) return true;
    if (!sai || daDungLai || lan || !dungLaiBang()) return false;
  }
  return false;
}

Gt Tep::giai(const Gt& g, Vung& v) {
  Gt r = g;
  for (int i = 0; i < 8 && r.k == K_REF; i++) {
    Gt x;
    if (r.i <= 0 || !nap(uint32_t(r.i), x, v)) return Gt();
    r = x;
  }
  return r.k == K_REF ? Gt() : r;
}

// ================================================================ dòng
Luong* Tep::loc(Luong* l0, const Gt& td, Vung& v, LoaiAnh* loai, int* soLoc) {
  GiuLuong l(l0);
  if (loai) *loai = A_THUONG;
  if (soLoc) *soLoc = 0;
  if (!l.p) return nullptr;
  Gt f = lay(td, "Filter", v);
  if (f.k == K_RONG) { f = lay(td, "F", v); if (f.k != K_TEN && f.k != K_MANG) f = Gt(); }
  Gt dp = lay2(td, "DecodeParms", "DP", v);
  const uint32_t n = f.k == K_TEN ? 1 : f.k == K_MANG ? f.n : 0;
  if (n > 8) return nullptr;
  for (uint32_t i = 0; i < n; i++) {
    const Gt t = f.k == K_TEN ? f : o(f, i, v);
    Gt p = dp.k == K_MANG ? o(dp, i, v) : i == 0 ? dp : Gt();
    if (t.k != K_TEN) return nullptr;
    if (t.ten("Crypt")) continue;
    if (soLoc) ++*soLoc;
    const bool fl = t.ten("FlateDecode") || t.ten("Fl"), lz = t.ten("LZWDecode") || t.ten("LZW");
    if (fl || lz) {
      l.dat(fl ? luongFlate(l.nha()) : luongLzw(l.nha(), lay(p, "EarlyChange", v).ng(1)));
      ThamSoLoc s;
      s.predictor = lay(p, "Predictor", v).ng(1);
      if (l.p && s.predictor > 1) {
        s.mau = lay(p, "Colors", v).ng(1);
        s.bit = lay(p, "BitsPerComponent", v).ng(8);
        s.cot = lay(p, "Columns", v).ng(1);
        l.dat(luongDuDoan(l.nha(), s));
      }
    } else if (t.ten("ASCII85Decode") || t.ten("A85")) l.dat(luongA85(l.nha()));
    else if (t.ten("ASCIIHexDecode") || t.ten("AHx")) l.dat(luongHex(l.nha()));
    else if (t.ten("RunLengthDecode") || t.ten("RL")) l.dat(luongRL(l.nha()));
    else if (t.ten("CCITTFaxDecode") || t.ten("CCF")) {
      if (!loai) return nullptr;
      ThamSoFax s;
      s.K = lay(p, "K", v).ng(0);
      s.cot = lay(p, "Columns", v).ng(1728);
      s.hang = lay(p, "Rows", v).ng(0);
      s.canByte = lay(p, "EncodedByteAlign", v).dung();
      s.den1 = lay(p, "BlackIs1", v).dung();
      l.dat(luongFax(l.nha(), s));
    } else {
      LoaiAnh a = t.ten("DCTDecode") || t.ten("DCT") ? A_JPEG : t.ten("JPXDecode") ? A_JPX : t.ten("JBIG2Decode") ? A_JBIG2 : A_THUONG;
      if (a == A_THUONG || !loai) return nullptr;
      *loai = a;
      return l.nha();
    }
    if (!l.p) return nullptr;
  }
  return l.nha();
}

Luong* Tep::moDong(const Gt& dong, Vung& v, LoaiAnh* loai, bool* tho) {
  if (tho) *tho = false;
  if (dong.k != K_DONG) return nullptr;
  const Gt &a = dong.g[2 * dong.n], &b = dong.g[2 * dong.n + 1];
  GiuLuong l(new (std::nothrow) LuongTep(*this, uint32_t(a.i), uint32_t(b.i)));
  if (!l.p) return nullptr;
  bool maDong = false;
  if (ma.co && ma.dong != MaHoa::KHONG) {
    maDong = true;
    const Gt* ty = dong.tim("Type");
    if (ty && (ty->ten("XRef") || (ty->ten("Metadata") && !ma.meta))) maDong = false;
    Gt f = lay(dong, "Filter", v);
    if (f.ten("Crypt") || (f.k == K_MANG && f.n && o(f, 0, v).ten("Crypt"))) maDong = false;  // dùng bộ lọc riêng, thường là Identity
    if (maDong) {
      uint8_t khoa[32]; int nk;
      khoaDoiTuong(ma, ma.dong, a.n, b.n, khoa, nk);
      l.dat(luongGiaiMa(l.nha(), ma.dong, khoa, nk));
    }
  }
  int nLoc = 0;
  Luong* r = loc(l.nha(), dong, v, loai, &nLoc);
  if (tho) *tho = r && !maDong && nLoc == 1;
  return r;
}

bool Tep::docHet(const Gt& dong, Vung& v, Khoi& ra, uint32_t max) {
  GiuLuong l(moDong(dong, v));
  if (!l.p) return false;
  uint32_t doan = uint32_t(dong.g[2 * dong.n + 1].i);
  int64_t L1 = 0;
  for (const char* k : {"Length1", "Length2", "Length3"}) L1 += std::max(lay(dong, k, v).ng(), 0);
  uint32_t cap = L1 > 0 && L1 < int64_t(max) ? uint32_t(L1) + 1 : doan > max / 3 ? max : doan * 3 + 1024;
  if (cap > max) cap = max;
  Khoi k(cap);
  if (!k) return false;
  uint32_t n = 0;
  for (;;) {
    if (n == k.n) {
      uint8_t thu;
      if (l.p->doc(&thu, 1) <= 0) break;
      if (n >= max) return false;
      uint32_t c = n + n / 2 + 1024;
      if (c > max) c = max;
      Khoi m(c);
      if (!m) return false;
      std::memcpy(m.p, k.p, n);
      m.p[n++] = thu;
      k = static_cast<Khoi&&>(m);
      continue;
    }
    int d = l.p->doc(k.p + n, int(k.n - n));
    if (d <= 0) break;
    n += uint32_t(d);
  }
  if (!n) return false;
  if (k.n - n > 32768) {
    Khoi m(n);
    if (m) { std::memcpy(m.p, k.p, n); k = static_cast<Khoi&&>(m); }
  }
  k.n = n;
  ra = static_cast<Khoi&&>(k);
  return true;
}

// ================================================================ mở tệp
bool Tep::moMaHoa(std::string& loi) {
  Gt e = giai(maHoaGt_, vt_);
  if (!e.td()) { maHoaGt_ = Gt(); return true; }
  const Gt f = lay(e, "Filter", vt_);
  if (f.k == K_TEN && !f.ten("Standard")) { loi = "Tệp được khoá bằng phần mềm riêng, máy không mở được"; return false; }
  ThamSoMa t;
  t.V = lay(e, "V", vt_).ng();
  t.R = lay(e, "R", vt_).ng();
  t.bit = lay(e, "Length", vt_).ng(40);
  t.O = lay(e, "O", vt_); t.U = lay(e, "U", vt_); t.OE = lay(e, "OE", vt_); t.UE = lay(e, "UE", vt_);
  const Gt p = lay(e, "P", vt_);
  t.P = p.k == K_THUC && p.n ? int32_t(p.n) : p.ng();
  t.id = o(giai(idGt_, vt_), 0, vt_);
  const Gt em = lay(e, "EncryptMetadata", vt_);
  ma.meta = !(em.k == K_LOGIC && !em.i);
  if (t.V == 1 || t.V == 2 || t.V == 3) {
    ma.dong = ma.chuoi = MaHoa::RC4;
    if (t.V == 1) t.bit = 40;
  } else if (t.V == 4 || t.V == 5) {
    const Gt cf = lay(e, "CF", vt_);
    auto cach = [&](const char* k) {
      const Gt ten = lay(e, k, vt_);
      if (ten.k != K_TEN || ten.ten("Identity")) return MaHoa::KHONG;
      const Gt c = lay(cf, ten.s, vt_), m = lay(c, "CFM", vt_);
      const int L = lay(c, "Length", vt_).ng();
      if (m.ten("V2")) { if (L >= 5 && L <= 16) t.bit = L * 8; else if (L >= 40 && L <= 128) t.bit = L; return MaHoa::RC4; }
      if (m.ten("AESV2")) { t.bit = 128; return MaHoa::AES128; }
      if (m.ten("AESV3")) { t.bit = 256; return MaHoa::AES256; }
      return MaHoa::KHONG;
    };
    ma.dong = cach("StmF");
    ma.chuoi = cach("StrF");
  } else { loi = "Tệp được khoá theo cách máy chưa hỗ trợ"; return false; }
  if (!tinhKhoa(t, ma)) { loi = "Tệp có mật khẩu"; return false; }
  ma.co = true;
  return true;
}

bool Tep::mo(Nguon* n, std::string& loi) {
  ng = n;
  co = ng->co();
  for (uint32_t i = 0; i < SO_O; i++) oLan_[i] = oCho_[i] = oCo_[i] = 0;
  nho_.cap(CO_O * SO_O);
  if (!nho_) { loi = "Thiếu bộ nhớ"; return false; }
  if (co < 32) { loi = "Tệp hỏng"; return false; }
  uint8_t b[1100];
  uint32_t k = docTho(0, b, 1024), dau = 0xffffffffu;
  for (uint32_t i = 0; i + 5 <= k; i++) if (!std::memcmp(b + i, "%PDF-", 5)) { dau = i; break; }
  // startxref nằm gần cuối tệp
  uint32_t sx = 0;
  {
    const uint32_t cho = co > 1024 ? co - 1024 : 0;
    k = docTho(cho, b, 1024);
    b[k] = 0;
    for (uint32_t i = k; i-- > 0;) {
      if (i + 9 <= k && !std::memcmp(b + i, "startxref", 9)) {
        uint32_t j = i + 9;
        while (j < k && laTrang(b[j])) j++;
        while (j < k && b[j] >= '0' && b[j] <= '9' && sx < 400000000u) sx = sx * 10 + uint32_t(b[j++] - '0');
        break;
      }
    }
  }
  auto thuGoc = [&] {
    Vung tam(1 << 18, 4096);
    const Gt g = giai(goc, tam);
    return g.td() && g.tim("Pages");
  };
  bool ok = false;
  for (int lan = 0; lan < 2 && !ok && sx; lan++) {
    if (lan == 1 && (dau == 0 || dau == 0xffffffffu)) break;
    lech_ = lan ? dau : 0;
    if (lan) { xoaBang(); goc = thongTin = maHoaGt_ = idGt_ = Gt(); }
    if (sx + lech_ < co && docBang(sx + lech_)) {
      if (maHoaGt_.k != K_RONG && !ma.co && !moMaHoa(loi)) return false;
      ok = thuGoc();
    }
  }
  lech_ = 0;
  if (!ok) {
    const bool coBangHong = !daDungLai;
    if (coBangHong) { ma = MaHoa(); thongTin = maHoaGt_ = idGt_ = Gt(); dungLaiBang(); }
    if (maHoaGt_.k != K_RONG && !ma.co) {
      if (!moMaHoa(loi)) return false;
    }
    ok = thuGoc();
  }
  if (!ok) { loi = dau == 0xffffffffu ? "Tệp này không phải PDF" : "Tệp hỏng"; return false; }
  return true;
}

// ================================================================ vài thứ dùng chung
bool docMaTran(Tep& t, const Gt& g, Vung& v, MaTran& m) {
  if (g.k != K_MANG || g.n < 6) return false;
  float a[6];
  for (int i = 0; i < 6; i++) a[i] = t.o(g, uint32_t(i), v).so();
  m = MaTran{a[0], a[1], a[2], a[3], a[4], a[5]};
  return m.tot();
}
bool docHop(Tep& t, const Gt& g, Vung& v, float h[4]) {
  if (g.k != K_MANG || g.n < 4) return false;
  float a[4];
  for (int i = 0; i < 4; i++) {
    const Gt x = t.o(g, uint32_t(i), v);
    if (!x.laSo() || !std::isfinite(x.so())) return false;
    a[i] = x.so();
  }
  h[0] = a[0] < a[2] ? a[0] : a[2]; h[2] = a[0] < a[2] ? a[2] : a[0];
  h[1] = a[1] < a[3] ? a[1] : a[3]; h[3] = a[1] < a[3] ? a[3] : a[1];
  return true;
}

}  // namespace pdf
}  // namespace kg
