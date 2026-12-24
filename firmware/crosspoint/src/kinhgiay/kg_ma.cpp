#include "kg_ma.h"

#include <cmath>
#include <cstring>

namespace kg {
static inline uint32_t rl(uint32_t x, int n) { return x << n | x >> (32 - n); }
static inline uint32_t rr(uint32_t x, int n) { return x >> n | x << (32 - n); }

Md5::Md5() { h[0] = 0x67452301; h[1] = 0xefcdab89; h[2] = 0x98badcfe; h[3] = 0x10325476; }
void Md5::khoi(const uint8_t* p) {
  static const uint8_t S[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
  static uint32_t K[64]; static bool co = false;
  if (!co) { for (int i = 0; i < 64; ++i) K[i] = uint32_t(std::floor(std::fabs(std::sin(double(i + 1))) * 4294967296.0)); co = true; }
  uint32_t w[16]; for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i * 4]) | uint32_t(p[i * 4 + 1]) << 8 | uint32_t(p[i * 4 + 2]) << 16 | uint32_t(p[i * 4 + 3]) << 24;
  uint32_t a = h[0], b_ = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 64; ++i) {
    uint32_t f; int g;
    if (i < 16) { f = (b_ & c) | (~b_ & d); g = i; } else if (i < 32) { f = (d & b_) | (~d & c); g = (5 * i + 1) & 15; }
    else if (i < 48) { f = b_ ^ c ^ d; g = (3 * i + 5) & 15; } else { f = c ^ (b_ | ~d); g = (7 * i) & 15; }
    const uint32_t t = d; d = c; c = b_; b_ += rl(a + f + K[i] + w[g], S[(i / 16) * 4 + (i & 3)]); a = t;
  }
  h[0] += a; h[1] += b_; h[2] += c; h[3] += d;
}
void Md5::them(const void* v, size_t c) { const uint8_t* p = static_cast<const uint8_t*>(v); while (c) { const size_t o = n & 63, m = c < 64 - o ? c : 64 - o; std::memcpy(b + o, p, m); n += m; p += m; c -= m; if (!(n & 63)) khoi(b); } }
std::string Md5::xong() { const uint64_t bit = n * 8; const uint8_t x = 0x80, z = 0; them(&x, 1); while ((n & 63) != 56) them(&z, 1); uint8_t l[8]; for (int i = 0; i < 8; ++i) l[i] = uint8_t(bit >> (8 * i)); them(l, 8); uint8_t r[16]; for (int i = 0; i < 16; ++i) r[i] = uint8_t(h[i / 4] >> (8 * (i & 3))); return hex(r, 16); }

static const uint32_t K2[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
Sha256::Sha256() { static const uint32_t I[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}; std::memcpy(h, I, 32); }
void Sha256::khoi(const uint8_t* p) {
  uint32_t w[64]; for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
  for (int i = 16; i < 64; ++i) w[i] = w[i - 16] + (rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ w[i - 2] >> 10);
  uint32_t v[8]; std::memcpy(v, h, 32);
  for (int i = 0; i < 64; ++i) {
    const uint32_t t = v[7] + (rr(v[4], 6) ^ rr(v[4], 11) ^ rr(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K2[i] + w[i];
    const uint32_t u = (rr(v[0], 2) ^ rr(v[0], 13) ^ rr(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
    v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t + u;
  }
  for (int i = 0; i < 8; ++i) h[i] += v[i];
}
void Sha256::them(const void* v, size_t c) { const uint8_t* p = static_cast<const uint8_t*>(v); while (c) { const size_t o = n & 63, m = c < 64 - o ? c : 64 - o; std::memcpy(b + o, p, m); n += m; p += m; c -= m; if (!(n & 63)) khoi(b); } }
void Sha256::xong(uint8_t r[32]) { const uint64_t bit = n * 8; const uint8_t x = 0x80, z = 0; them(&x, 1); while ((n & 63) != 56) them(&z, 1); uint8_t l[8]; for (int i = 0; i < 8; ++i) l[i] = uint8_t(bit >> (56 - 8 * i)); them(l, 8); for (int i = 0; i < 32; ++i) r[i] = uint8_t(h[i / 4] >> (24 - 8 * (i & 3))); }
void hmacSha256(const void* k, size_t kn, const void* d, size_t n, uint8_t r[32]) {
  uint8_t kk[64] = {}, t[64];
  if (kn > 64) { Sha256 s; s.them(k, kn); s.xong(kk); } else std::memcpy(kk, k, kn);
  for (int i = 0; i < 64; ++i) t[i] = kk[i] ^ 0x36;
  Sha256 a; a.them(t, 64); a.them(d, n); a.xong(r);
  for (int i = 0; i < 64; ++i) t[i] = kk[i] ^ 0x5c;
  Sha256 b; b.them(t, 64); b.them(r, 32); b.xong(r);
}
void danKhoa(const std::string& pin, const uint8_t* m, size_t mn, int vong, uint8_t ra[32]) {
  uint8_t u[32]; std::string s(reinterpret_cast<const char*>(m), mn); s += std::string("\0\0\0\1", 4);
  hmacSha256(pin.data(), pin.size(), s.data(), s.size(), u);
  std::memcpy(ra, u, 32);
  for (int i = 1; i < vong; ++i) { hmacSha256(pin.data(), pin.size(), u, 32, u); for (int j = 0; j < 32; ++j) ra[j] ^= u[j]; }
}
ChaCha20::ChaCha20(const uint8_t kh[32], const uint8_t so[12]) {
  const auto r = [](const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; };
  s[0] = 0x61707865; s[1] = 0x3320646e; s[2] = 0x79622d32; s[3] = 0x6b206574;
  for (int i = 0; i < 8; ++i) s[4 + i] = r(kh + i * 4);
  s[12] = 0; for (int i = 0; i < 3; ++i) s[13 + i] = r(so + i * 4);
}
void ChaCha20::khoi(uint32_t i) {
  uint32_t x[16]; s[12] = i; std::memcpy(x, s, 64);
  const auto q = [&](int a, int b, int c, int d) { x[a] += x[b]; x[d] = rl(x[d] ^ x[a], 16); x[c] += x[d]; x[b] = rl(x[b] ^ x[c], 12); x[a] += x[b]; x[d] = rl(x[d] ^ x[a], 8); x[c] += x[d]; x[b] = rl(x[b] ^ x[c], 7); };
  for (int r = 0; r < 10; ++r) { q(0, 4, 8, 12); q(1, 5, 9, 13); q(2, 6, 10, 14); q(3, 7, 11, 15); q(0, 5, 10, 15); q(1, 6, 11, 12); q(2, 7, 8, 13); q(3, 4, 9, 14); }
  for (int j = 0; j < 16; ++j) { const uint32_t v = x[j] + s[j]; for (int b = 0; b < 4; ++b) k[j * 4 + b] = uint8_t(v >> (8 * b)); }
  cho = i;
}
void ChaCha20::xor_(uint64_t vt, uint8_t* p, size_t n) { for (size_t i = 0; i < n; ++i, ++vt) { const uint64_t b = vt / 64 + 1; if (b != cho) khoi(uint32_t(b)); p[i] ^= k[vt & 63]; } }
std::string hex(const uint8_t* p, size_t n) { static const char* H = "0123456789abcdef"; std::string s; for (size_t i = 0; i < n; ++i) { s += H[p[i] >> 4]; s += H[p[i] & 15]; } return s; }
std::string base64(const uint8_t* p, size_t n) {
  static const char* B = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string s; s.reserve(n * 4 / 3 + 4);
  for (size_t i = 0; i < n; i += 3) { const uint32_t v = uint32_t(p[i]) << 16 | (i + 1 < n ? uint32_t(p[i + 1]) << 8 : 0) | (i + 2 < n ? p[i + 2] : 0); s += B[v >> 18]; s += B[v >> 12 & 63]; s += i + 1 < n ? B[v >> 6 & 63] : '='; s += i + 2 < n ? B[v & 63] : '='; }
  return s;
}
}  // namespace kg
