#include "kg_goi.h"

#include <MinizConfig.h>

#include <algorithm>
#include <cstring>

namespace kg {
namespace {
inline uint32_t u16(const uint8_t* p) { return p[0] | p[1] << 8; }
inline uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
bool giong(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) if (std::tolower(uint8_t(a[i])) != std::tolower(uint8_t(b[i]))) return false;
  return true;
}
}  // namespace

bool NguonTep::mo(const std::string& d) {
  dong();
  if (!Storage.openFileForRead("KG", d, f_) || f_.isDirectory()) return false;
  const uint64_t c = f_.fileSize64();
  if (c > 0xFFFFFFF0ull) return false;
  n_ = uint32_t(c);
  return dem_ || dem_.cap(8192);
}
void NguonTep::dong() { f_.close(); n_ = demN_ = 0; hong_ = false; }
uint32_t NguonTep::doc(uint32_t cho, void* ra, uint32_t n) {
  if (cho >= n_) return 0;
  n = std::min(n, n_ - cho);
  uint8_t* r = static_cast<uint8_t*>(ra);
  uint32_t xong = 0;
  while (xong < n) {
    const uint32_t c = cho + xong;
    if (demN_ && c >= demCho_ && c < demCho_ + demN_) {
      const uint32_t k = std::min(n - xong, demCho_ + demN_ - c);
      std::memcpy(r + xong, dem_.p + c - demCho_, k);
      xong += k;
      continue;
    }
    if (n - xong >= dem_.n) {
      const uint32_t k = std::min<uint32_t>(n - xong, 65536);
      if (!f_.seekSet(c)) { hong_ = true; return xong; }
      const int d = f_.read(r + xong, k);
      if (d <= 0) { hong_ = true; return xong; }
      xong += d;
      continue;
    }
    const uint32_t dau = c & ~511u;
    if (!f_.seekSet(dau)) { hong_ = true; return xong; }
    const int d = f_.read(dem_.p, dem_.n);
    if (d <= 0 || dau + uint32_t(d) <= c) { demN_ = 0; hong_ = true; return xong; }
    demCho_ = dau; demN_ = d;
  }
  return xong;
}

bool giaiNen(Nguon& ng, uint32_t cho, uint32_t csize, uint32_t usize, Khoi& ra, bool zlib) {
  if (!ra.cap(usize + 1)) return false;
  auto* z = static_cast<tinfl_decompressor*>(capLon(sizeof(tinfl_decompressor)));
  Khoi vao(16384);
  if (!z || !vao) { traLon(z); return false; }
  tinfl_init(z);
  uint32_t doc = 0, co = 0, dung = 0, o = 0;
  bool ok = false;
  for (;;) {
    if (dung == co && doc < csize) {
      co = ng.doc(cho + doc, vao.p, std::min<uint32_t>(vao.n, csize - doc));
      if (!co) break;
      doc += co; dung = 0;
    }
    size_t i = co - dung, r = usize - o;
    const tinfl_status s = tinfl_decompress(z, vao.p + dung, &i, ra.p, ra.p + o, &r,
        (zlib ? TINFL_FLAG_PARSE_ZLIB_HEADER : 0) | (doc < csize ? TINFL_FLAG_HAS_MORE_INPUT : 0) | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    dung += i; o += r;
    if (s == TINFL_STATUS_DONE) { ok = o == usize; break; }
    if (s < 0 || s == TINFL_STATUS_HAS_MORE_OUTPUT || (i == 0 && r == 0 && doc >= csize)) break;
  }
  traLon(z);
  if (!ok) { ra.tra(); return false; }
  ra.p[usize] = 0; ra.n = usize;
  return true;
}

bool Zip::mo(Nguon* ng) {
  ng_ = ng; m_.clear();
  const uint32_t n = ng->co();
  if (n < 22) return false;
  // tìm bảng cuối gói trong 64 KB sau cùng
  const uint32_t lay = std::min<uint32_t>(n, 65557);
  Khoi d(lay);
  if (!d || ng->doc(n - lay, d.p, lay) != lay) return false;
  int e = int(lay) - 22;
  while (e >= 0 && u32(d.p + e) != 0x06054b50) --e;
  if (e < 0) return false;
  uint32_t so = u16(d.p + e + 10), cd = u32(d.p + e + 12), dau = u32(d.p + e + 16);
  if (dau == 0xFFFFFFFFu || dau >= n || cd > n - dau || cd > (8u << 20)) return false;  // zip64: tệp trên 4 GB, máy không mở
  Khoi b(cd);
  if (!b || ng->doc(dau, b.p, cd) != cd) return false;
  m_.reserve(std::min<uint32_t>(so, 20000));
  for (uint32_t i = 0; i + 46 <= cd && m_.size() < 20000;) {
    const uint8_t* q = b.p + i;
    if (u32(q) != 0x02014b50) break;
    const uint32_t a = u16(q + 28), x = u16(q + 30), c = u16(q + 32);
    if (i + 46 + a > cd) break;
    MucZip m{std::string(reinterpret_cast<const char*>(q + 46), a), u32(q + 42), u32(q + 20), u32(q + 24), uint16_t(u16(q + 10))};
    if (u16(q + 8) & 1) m.kieu = 99;  // có mật khẩu
    if (!m.ten.empty() && m.ten.back() != '/') m_.push_back(std::move(m));
    i += 46 + a + x + c;
  }
  return !m_.empty();
}
int Zip::tim(const std::string& t) const {
  for (size_t i = 0; i < m_.size(); ++i) if (m_[i].ten == t) return int(i);
  for (size_t i = 0; i < m_.size(); ++i) if (giong(m_[i].ten, t)) return int(i);
  return -1;
}
bool Zip::dauDuLieu(const MucZip& m, uint32_t& cho) {
  uint8_t h[30];
  if (ng_->doc(m.cho, h, 30) != 30 || u32(h) != 0x04034b50) return false;
  cho = m.cho + 30 + u16(h + 26) + u16(h + 28);
  return cho <= ng_->co() && m.csize <= ng_->co() - cho;
}
bool Zip::chuaNen(int i, uint32_t& cho) { return i >= 0 && i < int(m_.size()) && m_[i].kieu == 0 && dauDuLieu(m_[i], cho); }
bool Zip::doc(int i, Khoi& ra, uint32_t toiDa) {
  if (i < 0 || i >= int(m_.size())) return false;
  const MucZip& m = m_[i];
  uint32_t cho;
  if (m.usize > toiDa || !dauDuLieu(m, cho)) return false;
  if (m.kieu == 8) return giaiNen(*ng_, cho, m.csize, m.usize, ra);
  if (m.kieu != 0 || !ra.cap(m.csize + 1)) return false;
  if (ng_->doc(cho, ra.p, m.csize) != m.csize) { ra.tra(); return false; }
  ra.p[m.csize] = 0; ra.n = m.csize;
  return true;
}
bool Zip::docChu(const std::string& t, std::string& ra) {
  Khoi k;
  if (!doc(tim(t), k, 4u << 20)) return false;
  ra.assign(reinterpret_cast<char*>(k.p), k.n);
  return true;
}

}  // namespace kg
