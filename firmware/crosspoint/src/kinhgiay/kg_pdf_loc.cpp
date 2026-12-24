// Bộ lọc dòng dữ liệu PDF: Flate, LZW, ASCII85, Hex, RunLength, dự đoán PNG/TIFF, Fax G3/G4; và giải mã RC4, AES.
#include <MinizConfig.h>  // không dùng <miniz.h>: ROM của chip có bản khác cấu trúc cùng tên

#include "kg_pdf_noi.h"

namespace kg {
namespace pdf {
namespace {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "kg_pdf_bang.inc"
#pragma GCC diagnostic pop

template <class T>
Luong* chot(T* l) {  // cấp hỏng thì huỷ
  if (l && !l->ok) { delete l; return nullptr; }
  return l;
}

// ---------------------------------------------------------------- Flate
struct LFlate : Luong {
  static constexpr uint32_t TU = 32768, VAO = 4096;
  GiuLuong g;
  Khoi b;
  tinfl_decompressor* z = nullptr;
  uint8_t *tu = nullptr, *vao = nullptr;
  uint32_t i = 0, n = 0, vt = 0, dau = 0, co = 0;
  bool ok, dauDong = true, zlib = true, hetVao = false, het = false;
  explicit LFlate(Luong* l) : g(l) {
    ok = b.cap(sizeof(tinfl_decompressor) + TU + VAO);
    if (!ok) return;
    z = reinterpret_cast<tinfl_decompressor*>(b.p);
    tu = b.p + sizeof(tinfl_decompressor);
    vao = tu + TU;
    tinfl_init(z);
  }
  int doc(uint8_t* ra, int c) override {
    if (c <= 0) return 0;
    while (!co) {
      if (het) return 0;
      if (i == n && !hetVao) {
        int k = g.p->doc(vao, VAO);
        i = 0; n = k > 0 ? uint32_t(k) : 0;
        if (!n) hetVao = true;
        if (dauDong && n) {
          dauDong = false;
          while (i < n && (vao[i] == '\r' || vao[i] == '\n')) i++;  // có tệp thừa dấu xuống dòng
          if (n - i >= 2 && !((vao[i] & 15) == 8 && ((vao[i] << 8 | vao[i + 1]) % 31) == 0)) {
            zlib = false;
            if ((vao[i] & 15) == 8 && (vao[i] >> 4) <= 7) i += 2;  // đầu zlib sai số kiểm: bỏ qua đầu
          }
        }
      }
      size_t a = n - i, r = TU - vt;
      const int f = (zlib ? int(TINFL_FLAG_PARSE_ZLIB_HEADER) : 0) | (hetVao ? 0 : int(TINFL_FLAG_HAS_MORE_INPUT));
      const tinfl_status s = tinfl_decompress(z, vao + i, &a, tu, tu + vt, &r, mz_uint32(f));
      i += uint32_t(a);
      dau = vt; co = uint32_t(r);
      vt = (vt + co) & (TU - 1);
      if (s == TINFL_STATUS_DONE || s < 0 || (s == TINFL_STATUS_NEEDS_MORE_INPUT && hetVao) || (!a && !r && i < n)) het = true;
    }
    const uint32_t k = uint32_t(c) < co ? uint32_t(c) : co;
    std::memcpy(ra, tu + dau, k);
    dau += k; co -= k;
    return int(k);
  }
};

// Nền cho các bộ lọc đọc từng byte.
struct LByte : Luong {
  GiuLuong g;
  uint8_t bo[256];
  Dem d;
  bool ok = true, het = false;
  explicit LByte(Luong* l) : g(l), d(l, bo, sizeof bo) {}
};

// ---------------------------------------------------------------- LZW
struct LLzw : LByte {
  Khoi b;
  uint16_t* truoc; uint8_t *duoi, *ngan;
  int som, tiep = 258, rong = 9, cu = -1, nNgan = 0, dauCu = 0;
  uint32_t acc = 0; int nBit = 0;
  LLzw(Luong* l, int s) : LByte(l), som(s ? 1 : 0) {
    ok = b.cap(4096 * 4);
    truoc = reinterpret_cast<uint16_t*>(b.p); duoi = b.p + 8192; ngan = b.p + 12288;
  }
  bool ma() {  // giải một mã vào ngan (đảo ngược)
    for (;;) {
      while (nBit < rong) { int c = d.lay(); if (c < 0) return false; acc = acc << 8 | uint32_t(c); nBit += 8; }
      const int m = int(acc >> (nBit - rong)) & ((1 << rong) - 1);
      nBit -= rong;
      if (m == 257) return false;
      if (m == 256) { tiep = 258; rong = 9; cu = -1; continue; }
      int x = m;
      if (cu < 0) { if (m > 255) return false; ngan[nNgan++] = uint8_t(m); cu = dauCu = m; return true; }
      if (m > tiep || (m == tiep && tiep >= 4096)) return false;
      if (m == tiep) { ngan[nNgan++] = uint8_t(dauCu); x = cu; }
      while (x > 257 && nNgan < 4095) { ngan[nNgan++] = duoi[x]; x = truoc[x]; }
      if (x > 255) return false;
      ngan[nNgan++] = uint8_t(x);
      dauCu = x;
      if (tiep < 4096) { truoc[tiep] = uint16_t(cu); duoi[tiep] = uint8_t(x); tiep++; }
      const int m2 = tiep + som;
      rong = m2 >= 2048 ? 12 : m2 >= 1024 ? 11 : m2 >= 512 ? 10 : 9;
      cu = m;
      return true;
    }
  }
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c) {
      if (nNgan) { ra[k++] = ngan[--nNgan]; continue; }
      if (het || !ma()) { het = true; nNgan = 0; break; }
    }
    return k;
  }
};

// ---------------------------------------------------------------- ASCII85, Hex, RunLength
struct LA85 : LByte {
  uint8_t o[4]; int i = 0, n = 0;
  using LByte::LByte;
  bool nhom() {
    uint32_t x = 0; int k = 0;
    i = 0; n = 0;
    while (k < 5) {
      int c = d.lay();
      if (c < 0 || c == '~') { het = true; break; }
      if (c == 'z' && !k) { std::memset(o, 0, 4); n = 4; return true; }
      if (c < '!' || c > 'u') continue;
      x = x * 85 + uint32_t(c - '!');
      k++;
    }
    if (k < 2) return false;
    for (int j = k; j < 5; j++) x = x * 85 + 84;
    o[0] = uint8_t(x >> 24); o[1] = uint8_t(x >> 16); o[2] = uint8_t(x >> 8); o[3] = uint8_t(x);
    n = k - 1;
    return true;
  }
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c) {
      if (i < n) { ra[k++] = o[i++]; continue; }
      if (het || !nhom()) { het = true; break; }
    }
    return k;
  }
};
struct LHex : LByte {
  using LByte::LByte;
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c && !het) {
      int cao = -1, x = 0;
      for (;;) {
        int e = d.lay();
        if (e < 0 || e == '>') { het = true; break; }
        int h = e >= '0' && e <= '9' ? e - '0' : (e | 32) >= 'a' && (e | 32) <= 'f' ? (e | 32) - 'a' + 10 : -1;
        if (h < 0) continue;
        if (cao < 0) cao = h; else { x = h; break; }
      }
      if (cao >= 0) ra[k++] = uint8_t(cao << 4 | x);
    }
    return k;
  }
};
struct LRL : LByte {
  int con = 0, lap = -1;
  using LByte::LByte;
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c && !het) {
      if (con) {
        int x = lap >= 0 ? lap : d.lay();
        if (x < 0) { het = true; break; }
        ra[k++] = uint8_t(x); con--;
        continue;
      }
      int l = d.lay();
      if (l < 0 || l == 128) { het = true; break; }
      if (l < 128) { con = l + 1; lap = -1; }
      else { con = 257 - l; lap = d.lay(); if (lap < 0) het = true; }
    }
    return k;
  }
};

// ---------------------------------------------------------------- dự đoán
struct LDuDoan : Luong {
  GiuLuong g;
  ThamSoLoc t;
  Khoi b;
  uint8_t *nay, *truoc;
  int rb, bpp, i = 0, n = 0;
  bool ok = false, het = false;
  LDuDoan(Luong* l, const ThamSoLoc& ts) : g(l), t(ts) {
    if (t.mau < 1 || t.mau > 32 || !(t.bit == 1 || t.bit == 2 || t.bit == 4 || t.bit == 8 || t.bit == 16) || t.cot < 1 || t.cot > 200000) return;
    rb = (t.cot * t.mau * t.bit + 7) / 8;
    if (rb > (1 << 20)) return;
    bpp = (t.mau * t.bit + 7) / 8;
    ok = b.cap(size_t(rb) * 2);
    if (!ok) return;
    std::memset(b.p, 0, b.n);
    nay = b.p; truoc = b.p + rb;
  }
  bool hang() {
    uint8_t loai = 0;
    if (t.predictor >= 10 && g.p->doc(&loai, 1) != 1) return false;
    uint8_t* x = nay; nay = truoc; truoc = x;
    n = docDu(*g.p, nay, rb);
    i = 0;
    if (n <= 0) return false;
    if (n < rb) std::memset(nay + n, 0, size_t(rb - n));
    uint8_t* r = nay; const uint8_t* u = truoc;
    if (t.predictor < 10) {
      if (t.predictor != 2) return true;
      if (t.bit == 8) for (int k = t.mau; k < rb; k++) r[k] = uint8_t(r[k] + r[k - t.mau]);
      else if (t.bit == 16) {
        for (int k = 2 * t.mau; k + 1 < rb; k += 2) {
          const int s = (r[k] << 8 | r[k + 1]) + (r[k - 2 * t.mau] << 8 | r[k - 2 * t.mau + 1]);
          r[k] = uint8_t(s >> 8); r[k + 1] = uint8_t(s);
        }
      } else {
        uint8_t giu[32] = {};
        const int m = (1 << t.bit) - 1;
        int vt = 0;
        for (int c = 0; c < t.cot; c++)
          for (int k = 0; k < t.mau; k++, vt += t.bit) {
            const int s = 8 - t.bit - (vt & 7);
            giu[k] = uint8_t((giu[k] + (r[vt >> 3] >> s)) & m);
            r[vt >> 3] = uint8_t((r[vt >> 3] & ~(m << s)) | giu[k] << s);
          }
      }
      return true;
    }
    switch (loai) {
      case 1: for (int k = bpp; k < rb; k++) r[k] = uint8_t(r[k] + r[k - bpp]); break;
      case 2: for (int k = 0; k < rb; k++) r[k] = uint8_t(r[k] + u[k]); break;
      case 3: for (int k = 0; k < rb; k++) r[k] = uint8_t(r[k] + (((k >= bpp ? r[k - bpp] : 0) + u[k]) >> 1)); break;
      case 4:
        for (int k = 0; k < rb; k++) {
          const int A = k >= bpp ? r[k - bpp] : 0, B = u[k], C = k >= bpp ? u[k - bpp] : 0, p = A + B - C;
          const int a = p > A ? p - A : A - p, bb = p > B ? p - B : B - p, c = p > C ? p - C : C - p;
          r[k] = uint8_t(r[k] + (a <= bb && a <= c ? A : bb <= c ? B : C));
        }
        break;
      default: break;
    }
    return true;
  }
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c) {
      if (i >= n) { if (het || !hang()) { het = true; break; } }
      int m = n - i < c - k ? n - i : c - k;
      std::memcpy(ra + k, nay + i, size_t(m));
      i += m; k += m;
    }
    return k;
  }
};

// ---------------------------------------------------------------- Fax G3, G4
struct LFax : LByte {
  ThamSoFax t;
  Khoi b;
  uint16_t *bT, *bD;       // tra 12 bit và 13 bit: đoạn chạy << 4 | số bit
  int32_t *ref, *cur;
  uint8_t* hangRa;
  int rb, nCur = 0, y = 0, i = 0, n = 0, thua = 0;
  uint32_t acc = 0; int nBit = 0;
  LFax(Luong* l, const ThamSoFax& ts) : LByte(l), t(ts) {
    ok = false;
    if (t.cot < 1 || t.cot > 30000) return;
    rb = (t.cot + 7) / 8;
    const size_t m = size_t(t.cot) + 8;
    if (!b.cap((4096 + 8192) * 2 + m * 8 + size_t(rb))) return;
    bT = reinterpret_cast<uint16_t*>(b.p); bD = bT + 4096;
    ref = reinterpret_cast<int32_t*>(bD + 8192); cur = ref + m;
    hangRa = reinterpret_cast<uint8_t*>(cur + m);
    std::memset(b.p, 0, (4096 + 8192) * 2);
    for (const auto& x : FAX_TRANG) dien(bT, 12, x.ma, x.dai, x.chay);
    for (const auto& x : FAX_DEN) dien(bD, 13, x.ma, x.dai, x.chay);
    for (int k = 0; k < 4; k++) ref[k] = cur[k] = t.cot;
    ok = true;
  }
  static void dien(uint16_t* bang, int w, int ma, int dai, int chay) {
    const int d = ma << (w - dai), m = 1 << (w - dai);
    for (int k = 0; k < m; k++) bang[d + k] = uint16_t(chay << 4 | dai);
  }
  int nhin(int k) {
    while (nBit < k) { int c = d.lay(); if (c < 0) { c = 0; thua += 8; } acc = acc << 8 | uint32_t(c); nBit += 8; }
    return int(acc >> (nBit - k)) & ((1 << k) - 1);
  }
  void bo_(int k) { nBit -= k; }
  bool can() const { return thua > nBit + 32; }  // đã đọc quá cuối dữ liệu
  int chay(bool den) {
    int tong = 0;
    for (;;) {
      const uint16_t e = den ? bD[nhin(13)] : bT[nhin(12)];
      if (!e) return -1;
      bo_(e & 15);
      tong += e >> 4;
      if ((e >> 4) < 64) return tong;
      if (tong > t.cot + 2560) return -1;
    }
  }
  void them(int x) { cur[nCur++] = x; }
  bool hang1D() {
    int a = 0; bool den = false;
    while (a < t.cot) {
      int r = chay(den);
      if (r < 0 || nCur > t.cot) return false;
      a += r;
      if (a > t.cot) a = t.cot;
      them(a);
      den = !den;
    }
    return true;
  }
  // 1 xong hàng, 0 hỏng, -1 hết ảnh
  int hang2D() {
    int a0 = -1, bi = 0; bool den = false;
    while (a0 < t.cot) {
      if (nCur > t.cot || can()) return 0;
      while (ref[bi] <= a0 && ref[bi] < t.cot) bi += 2;
      const int b1 = ref[bi], b2 = b1 < t.cot ? ref[bi + 1] : t.cot;
      const int m = nhin(7);
      int dd;
      if (m & 64) { bo_(1); dd = 0; }
      else if ((m >> 4) == 3) { bo_(3); dd = 1; }
      else if ((m >> 4) == 2) { bo_(3); dd = -1; }
      else if ((m >> 4) == 1) {
        bo_(3);
        const int r1 = chay(den), r2 = r1 < 0 ? -1 : chay(!den);
        if (r2 < 0) return 0;
        int a = (a0 < 0 ? 0 : a0) + r1;
        if (a > t.cot) a = t.cot;
        them(a);
        a += r2;
        if (a > t.cot) a = t.cot;
        them(a);
        a0 = a;
        continue;
      } else if ((m >> 3) == 1) { bo_(4); a0 = b2; continue; }
      else if ((m >> 1) == 3) { bo_(6); dd = 2; }
      else if ((m >> 1) == 2) { bo_(6); dd = -2; }
      else if (m == 3) { bo_(7); dd = 3; }
      else if (m == 2) { bo_(7); dd = -3; }
      else return nhin(12) == 1 ? -1 : 0;
      int a1 = b1 + dd;
      const int san = a0 < 0 ? 0 : a0;
      if (a1 < san) a1 = san;
      if (a1 > t.cot) a1 = t.cot;
      them(a1);
      a0 = a1;
      den = !den;
      if (bi > 0) bi--; else bi++;
      if (a1 == t.cot) break;
    }
    return 1;
  }
  bool boEol() {  // nuốt một EOL nếu có
    if (nhin(11)) return false;
    while (!nhin(1)) { bo_(1); if (can()) return false; }
    bo_(1);
    return true;
  }
  bool hang() {
    if (het || (t.hang > 0 && y >= t.hang) || can()) return false;
    if (t.canByte && t.K < 0) bo_(nBit & 7);
    int32_t* x = ref; ref = cur; cur = x;
    for (int k = 0; k < 4; k++) ref[nCur + k] = t.cot;
    const int nTruoc = nCur;
    nCur = 0;
    int kq;
    if (t.K < 0) kq = hang2D();
    else {
      int soEol = 0;
      bool mot = true, tag = false;
      while (boEol()) { soEol++; tag = true; if (t.K > 0) { mot = nhin(1); bo_(1); } if (soEol >= 2) { het = true; return false; } }
      if (t.canByte && !tag) bo_(nBit & 7);
      if (can()) return false;
      if (t.K > 0 && !tag) { mot = nhin(1); bo_(1); }
      kq = mot ? hang1D() : hang2D();
      if (kq == 0) {  // hàng hỏng: tìm EOL kế, dùng lại hàng trước
        while (!can() && nhin(12) != 1) bo_(1);
        if (can()) return false;
        std::memcpy(cur, ref, size_t(nTruoc) * 4);
        nCur = nTruoc;
        kq = 1;
      }
    }
    if (kq <= 0) { het = true; return false; }
    std::memset(hangRa, 0xff, size_t(rb));
    for (int k = 0; k < nCur; k += 2) {
      const int a = cur[k], e = k + 1 < nCur ? cur[k + 1] : t.cot;
      if (a >= e) continue;
      const int A = a >> 3, E = e >> 3;
      const uint8_t m0 = uint8_t(0xff >> (a & 7)), m1 = uint8_t(~(0xff >> (e & 7)));
      if (A == E) hangRa[A] = uint8_t(hangRa[A] & ~(m0 & m1));
      else {
        hangRa[A] = uint8_t(hangRa[A] & ~m0);
        if (E > A + 1) std::memset(hangRa + A + 1, 0, size_t(E - A - 1));
        if (m1) hangRa[E] = uint8_t(hangRa[E] & ~m1);
      }
    }
    if (t.den1) for (int k = 0; k < rb; k++) hangRa[k] = uint8_t(~hangRa[k]);
    y++;
    i = 0; n = rb;
    return true;
  }
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c) {
      if (i >= n && !hang()) break;
      int m = n - i < c - k ? n - i : c - k;
      std::memcpy(ra + k, hangRa + i, size_t(m));
      i += m; k += m;
    }
    return k;
  }
};

// ================================================================ băm và mã
inline uint32_t xoayT(uint32_t x, int n) { return x << n | x >> (32 - n); }
struct Bam {  // MD5, SHA-256, SHA-384, SHA-512 dùng chung phần gom khối
  enum Loai { MD5, S256, S384, S512 } l;
  uint32_t h[8]; uint64_t H[8];
  uint8_t b[128]; uint32_t n = 0; uint64_t tong = 0;
  explicit Bam(Loai lo) : l(lo) {
    static const uint32_t M[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    for (int i = 0; i < 8; i++) { h[i] = l == MD5 ? (i < 4 ? M[i] : 0) : uint32_t(H512[i] >> 32); H[i] = l == S384 ? H384[i] : H512[i]; }
  }
  uint32_t khoi() const { return l >= S384 ? 128 : 64; }
  void md5() {
    static const uint8_t S[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
    uint32_t A = h[0], B = h[1], C = h[2], D = h[3], w[16];
    std::memcpy(w, b, 64);
    for (int i = 0; i < 64; i++) {
      uint32_t f; int g;
      if (i < 16) { f = (B & C) | (~B & D); g = i; }
      else if (i < 32) { f = (D & B) | (~D & C); g = (5 * i + 1) & 15; }
      else if (i < 48) { f = B ^ C ^ D; g = (3 * i + 5) & 15; }
      else { f = C ^ (B | ~D); g = (7 * i) & 15; }
      f += A + K_MD5[i] + w[g];
      A = D; D = C; C = B; B += xoayT(f, S[(i >> 4) * 4 + (i & 3)]);
    }
    h[0] += A; h[1] += B; h[2] += C; h[3] += D;
  }
  void sha256() {
    uint32_t w[16], s[8];
    for (int i = 0; i < 16; i++) w[i] = uint32_t(b[4 * i]) << 24 | uint32_t(b[4 * i + 1]) << 16 | uint32_t(b[4 * i + 2]) << 8 | b[4 * i + 3];
    std::memcpy(s, h, 32);
    auto r = [](uint32_t x, int k) { return x >> k | x << (32 - k); };
    for (int i = 0; i < 64; i++) {
      if (i >= 16) {
        const uint32_t a = w[(i + 1) & 15], c = w[(i + 14) & 15];
        w[i & 15] += (r(a, 7) ^ r(a, 18) ^ a >> 3) + w[(i + 9) & 15] + (r(c, 17) ^ r(c, 19) ^ c >> 10);
      }
      const uint32_t t1 = s[7] + (r(s[4], 6) ^ r(s[4], 11) ^ r(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + uint32_t(K512[i] >> 32) + w[i & 15];
      const uint32_t t2 = (r(s[0], 2) ^ r(s[0], 13) ^ r(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
      s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) h[i] += s[i];
  }
  void sha512() {
    uint64_t w[16], s[8];
    for (int i = 0; i < 16; i++) { w[i] = 0; for (int k = 0; k < 8; k++) w[i] = w[i] << 8 | b[8 * i + k]; }
    std::memcpy(s, H, 64);
    auto r = [](uint64_t x, int k) { return x >> k | x << (64 - k); };
    for (int i = 0; i < 80; i++) {
      if (i >= 16) {
        const uint64_t a = w[(i + 1) & 15], c = w[(i + 14) & 15];
        w[i & 15] += (r(a, 1) ^ r(a, 8) ^ a >> 7) + w[(i + 9) & 15] + (r(c, 19) ^ r(c, 61) ^ c >> 6);
      }
      const uint64_t t1 = s[7] + (r(s[4], 14) ^ r(s[4], 18) ^ r(s[4], 41)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K512[i] + w[i & 15];
      const uint64_t t2 = (r(s[0], 28) ^ r(s[0], 34) ^ r(s[0], 39)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
      s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) H[i] += s[i];
  }
  void them(const void* d, uint32_t c) {
    const uint8_t* p = static_cast<const uint8_t*>(d);
    tong += c;
    while (c) {
      uint32_t k = khoi() - n < c ? khoi() - n : c;
      std::memcpy(b + n, p, k);
      n += k; p += k; c -= k;
      if (n == khoi()) { if (l == MD5) md5(); else if (l == S256) sha256(); else sha512(); n = 0; }
    }
  }
  int xong(uint8_t* ra) {
    const uint64_t bit = tong * 8;
    uint8_t x = 0x80;
    them(&x, 1);
    x = 0;
    while (n != khoi() - 8) them(&x, 1);
    uint8_t d[8];
    for (int i = 0; i < 8; i++) d[i] = uint8_t(l == MD5 ? bit >> (8 * i) : bit >> (56 - 8 * i));
    them(d, 8);
    if (l == MD5) { std::memcpy(ra, h, 16); return 16; }
    if (l == S256) { for (int i = 0; i < 32; i++) ra[i] = uint8_t(h[i / 4] >> (24 - 8 * (i & 3))); return 32; }
    const int m = l == S384 ? 48 : 64;
    for (int i = 0; i < m; i++) ra[i] = uint8_t(H[i / 8] >> (56 - 8 * (i & 7)));
    return m;
  }
};
void md5(const void* p, uint32_t n, uint8_t* ra) { Bam b(Bam::MD5); b.them(p, n); b.xong(ra); }

struct Rc4 {
  uint8_t s[256], i = 0, j = 0;
  Rc4(const uint8_t* k, int n) {
    for (int a = 0; a < 256; a++) s[a] = uint8_t(a);
    uint8_t q = 0;
    for (int a = 0; a < 256; a++) { q = uint8_t(q + s[a] + k[a % n]); uint8_t x = s[a]; s[a] = s[q]; s[q] = x; }
  }
  void chay(uint8_t* p, uint32_t n) {
    while (n--) { j = uint8_t(j + s[++i]); uint8_t x = s[i]; s[i] = s[j]; s[j] = x; *p++ ^= s[uint8_t(s[i] + s[j])]; }
  }
};

inline uint8_t x2(uint8_t a) { return uint8_t(a << 1 ^ (a & 0x80 ? 0x1b : 0)); }
struct Aes {
  uint8_t k[240]; int vong;
  Aes(const uint8_t* khoa, int n) {  // n = 16 hoặc 32
    const int nk = n / 4;
    vong = nk + 6;
    std::memcpy(k, khoa, size_t(n));
    uint8_t rc = 1;
    for (int i = nk; i < 4 * (vong + 1); i++) {
      uint8_t t[4];
      std::memcpy(t, k + 4 * (i - 1), 4);
      if (i % nk == 0) {
        const uint8_t a = t[0];
        t[0] = uint8_t(SBOX[t[1]] ^ rc); t[1] = SBOX[t[2]]; t[2] = SBOX[t[3]]; t[3] = SBOX[a];
        rc = x2(rc);
      } else if (nk > 6 && i % nk == 4) for (auto& c : t) c = SBOX[c];
      for (int j = 0; j < 4; j++) k[4 * i + j] = uint8_t(k[4 * (i - nk) + j] ^ t[j]);
    }
  }
  void congKhoa(uint8_t* s, int v) const { for (int i = 0; i < 16; i++) s[i] ^= k[16 * v + i]; }
  void giai(uint8_t* s) const {
    congKhoa(s, vong);
    for (int v = vong - 1; v >= 0; v--) {
      uint8_t t[16];
      for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) t[4 * ((c + r) & 3) + r] = ISBOX[s[4 * c + r]];
      std::memcpy(s, t, 16);
      congKhoa(s, v);
      if (!v) break;
      for (int c = 0; c < 4; c++) {
        uint8_t* p = s + 4 * c;
        const uint8_t u = x2(x2(uint8_t(p[0] ^ p[2]))), w = x2(x2(uint8_t(p[1] ^ p[3])));
        const uint8_t a = uint8_t(p[0] ^ u), b = uint8_t(p[1] ^ w), e = uint8_t(p[2] ^ u), d = uint8_t(p[3] ^ w), x = uint8_t(a ^ b ^ e ^ d);
        p[0] = uint8_t(a ^ x ^ x2(uint8_t(a ^ b))); p[1] = uint8_t(b ^ x ^ x2(uint8_t(b ^ e)));
        p[2] = uint8_t(e ^ x ^ x2(uint8_t(e ^ d))); p[3] = uint8_t(d ^ x ^ x2(uint8_t(d ^ a)));
      }
    }
  }
  void ma(uint8_t* s) const {
    congKhoa(s, 0);
    for (int v = 1; v <= vong; v++) {
      uint8_t t[16];
      for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) t[4 * c + r] = SBOX[s[4 * ((c + r) & 3) + r]];
      if (v < vong)
        for (int c = 0; c < 4; c++) {
          uint8_t* p = t + 4 * c;
          const uint8_t a = p[0], b = p[1], e = p[2], d = p[3], x = uint8_t(a ^ b ^ e ^ d);
          p[0] = uint8_t(a ^ x ^ x2(uint8_t(a ^ b))); p[1] = uint8_t(b ^ x ^ x2(uint8_t(b ^ e)));
          p[2] = uint8_t(e ^ x ^ x2(uint8_t(e ^ d))); p[3] = uint8_t(d ^ x ^ x2(uint8_t(d ^ a)));
        }
      std::memcpy(s, t, 16);
      congKhoa(s, v);
    }
  }
};

struct LRc4 : Luong {
  GiuLuong g; Rc4 r;
  LRc4(Luong* l, const uint8_t* k, int n) : g(l), r(k, n) {}
  int doc(uint8_t* ra, int n) override { int k = g.p->doc(ra, n); if (k > 0) r.chay(ra, uint32_t(k)); return k; }
};
struct LAes : Luong {
  GiuLuong g; Aes a;
  uint8_t iv[16], sau[16], ra_[16];
  int i = 0, n = 0;
  bool dau = true, con = false;
  LAes(Luong* l, const uint8_t* k, int m) : g(l), a(k, m) {}
  bool khoi() {
    if (dau) {
      dau = false;
      if (docDu(*g.p, iv, 16) != 16) return false;
      con = docDu(*g.p, sau, 16) == 16;
    }
    if (!con) return false;
    uint8_t c[16];
    std::memcpy(c, sau, 16);
    con = docDu(*g.p, sau, 16) == 16;
    std::memcpy(ra_, c, 16);
    a.giai(ra_);
    for (int k = 0; k < 16; k++) ra_[k] ^= iv[k];
    std::memcpy(iv, c, 16);
    i = 0; n = 16;
    if (!con && ra_[15] >= 1 && ra_[15] <= 16) n = 16 - ra_[15];
    return n > 0;
  }
  int doc(uint8_t* ra, int c) override {
    int k = 0;
    while (k < c) {
      if (i >= n && !khoi()) break;
      int m = n - i < c - k ? n - i : c - k;
      std::memcpy(ra + k, ra_ + i, size_t(m));
      i += m; k += m;
    }
    return k;
  }
};

const uint8_t DEM[33] = "\x28\xBF\x4E\x5E\x4E\x75\x8A\x41\x64\x00\x4E\x56\xFF\xFA\x01\x08\x2E\x2E\x00\xB6\xD0\x68\x3E\x80\x2F\x0C\xA9\xFE\x64\x53\x69\x7A";

// Băm của AES-256 (thuật toán 2.B) với mật khẩu rỗng.
bool bam2B(const uint8_t* muoi, int R, uint8_t ra[32]) {
  uint8_t k[64];
  Bam h(Bam::S256);
  h.them(muoi, 8);
  h.xong(k);
  if (R >= 6) {
    Khoi b(4096);
    if (!b) return false;
    int nk = 32;
    for (int v = 0;; v++) {
      const int n = nk * 64;
      for (int i = 0; i < 64; i++) std::memcpy(b.p + i * nk, k, size_t(nk));
      Aes a(k, 16);
      uint8_t iv[16];
      std::memcpy(iv, k + 16, 16);
      int du = 0;
      for (int i = 0; i < n; i += 16) {
        for (int j = 0; j < 16; j++) b.p[i + j] ^= iv[j];
        a.ma(b.p + i);
        std::memcpy(iv, b.p + i, 16);
      }
      for (int j = 0; j < 16; j++) du += b.p[j];
      Bam m(du % 3 == 0 ? Bam::S256 : du % 3 == 1 ? Bam::S384 : Bam::S512);
      m.them(b.p, uint32_t(n));
      nk = m.xong(k);
      if (v >= 63 && b.p[n - 1] <= v - 31) break;
      if (v > 2000) return false;
    }
  }
  std::memcpy(ra, k, 32);
  return true;
}
}  // namespace

Luong* luongFlate(Luong* g) { auto* l = new (std::nothrow) LFlate(g); if (!l) delete g; return chot(l); }
Luong* luongLzw(Luong* g, int som) { auto* l = new (std::nothrow) LLzw(g, som); if (!l) delete g; return chot(l); }
Luong* luongA85(Luong* g) { auto* l = new (std::nothrow) LA85(g); if (!l) delete g; return l; }
Luong* luongHex(Luong* g) { auto* l = new (std::nothrow) LHex(g); if (!l) delete g; return l; }
Luong* luongRL(Luong* g) { auto* l = new (std::nothrow) LRL(g); if (!l) delete g; return l; }
Luong* luongDuDoan(Luong* g, const ThamSoLoc& t) { auto* l = new (std::nothrow) LDuDoan(g, t); if (!l) delete g; return chot(l); }
Luong* luongFax(Luong* g, const ThamSoFax& t) { auto* l = new (std::nothrow) LFax(g, t); if (!l) delete g; return chot(l); }

Luong* luongGiaiMa(Luong* g, MaHoa::Cach c, const uint8_t* k, int n) {
  if (c == MaHoa::KHONG) return g;
  Luong* l;
  if (c == MaHoa::RC4) l = new (std::nothrow) LRc4(g, k, n);
  else l = new (std::nothrow) LAes(g, k, n);
  if (!l) delete g;
  return l;
}
uint32_t giaiMaTaiCho(uint8_t* p, uint32_t n, MaHoa::Cach c, const uint8_t* k, int nk) {
  if (c == MaHoa::KHONG || !n) return n;
  if (c == MaHoa::RC4) { Rc4 r(k, nk); r.chay(p, n); return n; }
  LAes a(new (std::nothrow) LuongNho(p, n), k, nk);
  if (!a.g.p) return 0;
  // ghi đè dần từ đầu: đầu ra luôn chậm hơn chỗ đang đọc ít nhất 16 byte
  return uint32_t(docDu(a, p, int(n)));
}
void khoaDoiTuong(const MaHoa& m, MaHoa::Cach c, uint32_t so, uint32_t gen, uint8_t ra[32], int& n) {
  if (c == MaHoa::AES256) { std::memcpy(ra, m.khoa, 32); n = 32; return; }
  uint8_t b[32 + 9];
  std::memcpy(b, m.khoa, size_t(m.nKhoa));
  int k = m.nKhoa;
  b[k++] = uint8_t(so); b[k++] = uint8_t(so >> 8); b[k++] = uint8_t(so >> 16);
  b[k++] = uint8_t(gen); b[k++] = uint8_t(gen >> 8);
  if (c == MaHoa::AES128) { std::memcpy(b + k, "sAlT", 4); k += 4; }
  md5(b, uint32_t(k), ra);
  n = m.nKhoa + 5 > 16 ? 16 : m.nKhoa + 5;
}

bool tinhKhoa(const ThamSoMa& t, MaHoa& m) {
  auto by = [](const Gt& g) { return reinterpret_cast<const uint8_t*>(g.s); };
  if (t.R >= 5) {
    if (t.U.k != K_CHUOI || t.U.n < 48 || t.UE.k != K_CHUOI || t.UE.n < 32) return false;
    uint8_t h[32];
    if (!bam2B(by(t.U) + 32, t.R, h) || std::memcmp(h, by(t.U), 32) || !bam2B(by(t.U) + 40, t.R, h)) return false;
    Aes a(h, 32);
    std::memcpy(m.khoa, by(t.UE), 32);
    a.giai(m.khoa);
    a.giai(m.khoa + 16);
    for (int i = 0; i < 16; i++) m.khoa[16 + i] ^= by(t.UE)[i];
    m.nKhoa = 32;
    return true;
  }
  if (t.R < 2 || t.O.k != K_CHUOI || t.O.n < 32 || t.U.k != K_CHUOI || t.U.n < 16) return false;
  int n = t.R == 2 ? 5 : t.bit / 8;
  if (n < 5 || n > 16) n = t.V >= 4 ? 16 : 5;
  uint8_t h[16];
  Bam b(Bam::MD5);
  b.them(DEM, 32);
  b.them(t.O.s, 32);
  const uint8_t p[4] = {uint8_t(t.P), uint8_t(uint32_t(t.P) >> 8), uint8_t(uint32_t(t.P) >> 16), uint8_t(uint32_t(t.P) >> 24)};
  b.them(p, 4);
  if (t.id.k == K_CHUOI) b.them(t.id.s, t.id.n);
  if (t.R >= 4 && !m.meta) b.them("\xff\xff\xff\xff", 4);
  b.xong(h);
  if (t.R >= 3) for (int i = 0; i < 50; i++) md5(h, uint32_t(n), h);
  std::memcpy(m.khoa, h, 16);
  m.nKhoa = n;
  uint8_t u[32];
  if (t.R == 2) {
    if (t.U.n < 32) return false;
    std::memcpy(u, DEM, 32);
    Rc4 r(h, n);
    r.chay(u, 32);
    return !std::memcmp(u, t.U.s, 32);
  }
  Bam c(Bam::MD5);
  c.them(DEM, 32);
  if (t.id.k == K_CHUOI) c.them(t.id.s, t.id.n);
  c.xong(u);
  for (int i = 0; i < 20; i++) {
    uint8_t k[16];
    for (int j = 0; j < n; j++) k[j] = uint8_t(h[j] ^ i);
    Rc4 r(k, n);
    r.chay(u, 16);
  }
  return !std::memcmp(u, t.U.s, 16);
}

}  // namespace pdf
}  // namespace kg
