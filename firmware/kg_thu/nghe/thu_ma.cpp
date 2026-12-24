// Thử kg_nghe_ma trên máy tính. Lệnh: giai <tệp> <ra.raw> | nhay <tệp> <ms...> | mo <tệp> <ms...> | the <tệp> | pha <tệp> <số biến thể> <hạt>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "kg_nghe_ma.h"
using namespace kg;
extern "C" size_t chanDinh;

struct NguonTep : Nguon {
  FILE* f; uint32_t n; uint64_t doDoc = 0; uint32_t lan = 0;
  explicit NguonTep(const char* t) : f(fopen(t, "rb")), n(0) { if (f) { fseek(f, 0, SEEK_END); n = uint32_t(ftell(f)); } }
  ~NguonTep() override { if (f) fclose(f); }
  uint32_t co() override { return n; }
  uint32_t doc(uint32_t cho, void* ra, uint32_t c) override {
    if (!f || cho >= n) return 0;
    fseek(f, long(cho), SEEK_SET);
    const uint32_t d = uint32_t(fread(ra, 1, c, f));
    doDoc += d; ++lan;
    return d;
  }
};
static std::vector<int16_t> het(NguonPcm& m, size_t tran = SIZE_MAX) {
  std::vector<int16_t> v, b(size_t(777) * m.kenh());
  for (int n; v.size() < tran && (n = m.doc(b.data(), 777)) > 0;) v.insert(v.end(), b.begin(), b.begin() + n * m.kenh());
  return v;
}
int main(int c, char** v) {
  if (c < 3) return 2;
  const std::string l = v[1];
  std::string loi;
  if (l == "the") {
    NguonTep g(v[2]);
    std::string a, b, d;
    const bool co = docTheMp3(g, a, b, d);
    printf("%d|%s|%s|%s\n", co, a.c_str(), b.c_str(), d.c_str());
    return 0;
  }
  if (l == "giai") {
    NguonTep g(v[2]);
    auto m = moNhac(&g, loi);
    if (!m) { printf("LOI %s\n", loi.c_str()); return 1; }
    const uint64_t d0 = g.doDoc; const uint32_t l0 = g.lan, dai0 = m->dai();
    const auto t = std::chrono::steady_clock::now();
    auto p = het(*m);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
    if (FILE* o = fopen(v[3], "wb")) { fwrite(p.data(), 2, p.size(), o); fclose(o); }
    printf("{\"tan\":%d,\"kenh\":%d,\"dai\":%u,\"daiSau\":%u,\"cho\":%u,\"khung\":%zu,\"moDoc\":%llu,\"moLan\":%u,\"giay\":%.4f,\"psram\":%zu}\n",
           m->tanSo(), m->kenh(), dai0, m->dai(), m->cho(), p.size() / m->kenh(), (unsigned long long)d0, l0, s, chanDinh);
    return 0;
  }
  if (l == "mo") {  // mở và nhảy trong tệp dài: đếm byte phải đọc
    NguonTep g(v[2]);
    auto m = moNhac(&g, loi);
    if (!m) { printf("LOI %s\n", loi.c_str()); return 1; }
    printf("{\"dai\":%u,\"doc\":%llu,\"lan\":%u,\"ms\":0}\n", m->dai(), (unsigned long long)g.doDoc, g.lan);
    for (int i = 3; i < c; ++i) {
      const uint64_t d0 = g.doDoc; const uint32_t l0 = g.lan;
      const auto t = std::chrono::steady_clock::now();
      int16_t b[1000];
      m->nhay(uint32_t(atoi(v[i])));
      m->doc(b, 400);
      printf("{\"cho\":%u,\"doc\":%llu,\"lan\":%u,\"ms\":%.2f}\n", m->cho(), (unsigned long long)(g.doDoc - d0), g.lan - l0,
             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
    }
    return 0;
  }
  if (l == "nhay") {  // so đoạn sau khi nhảy với đúng đoạn đó của bản giải mã liền mạch
    NguonTep g(v[2]);
    auto m = moNhac(&g, loi), n = moNhac(&g, loi);
    if (!m) { printf("LOI %s\n", loi.c_str()); return 1; }
    auto p = het(*m);
    const int k = m->kenh();
    for (int i = 3; i < c; ++i) {
      const uint32_t ms = uint32_t(atoi(v[i]));
      const uint64_t d0 = g.doDoc;
      if (!n->nhay(ms)) { printf("%u HONG\n", ms); continue; }
      const uint64_t doc = g.doDoc - d0;
      const uint32_t cho = n->cho();
      auto q = het(*n, size_t(k) * 8000);
      // tìm độ lệch khớp nhất trong cả tệp quanh chỗ mong đợi
      const long moc = long(uint64_t(ms) * m->tanSo() / 1000), co = long(p.size() / k), dq = long(q.size() / k);
      long tot = -1; long long sai = -1;
      auto thu = [&](long o) {
        if (o < 0 || o + dq > co) return false;
        long long s = 0;
        for (long x = 0; x < dq * k; ++x) { s += std::abs(p[size_t(o * k + x)] - q[size_t(x)]); if (sai >= 0 && s >= sai) return false; }
        sai = s; tot = o; return s == 0;
      };
      if (dq && !thu(moc)) for (long d = 1; d < co; ++d) if (thu(moc + d) || thu(moc - d)) break;
      printf("{\"ms\":%u,\"cho\":%u,\"lech\":%ld,\"sai\":%.3f,\"n\":%ld,\"doc\":%llu}\n", ms, cho, dq ? tot - moc : 0, dq ? double(sai) / double(dq * k) : 0.0, dq, (unsigned long long)doc);
    }
    return 0;
  }
  if (l == "pha") {
    NguonTep g(v[2]);
    std::vector<uint8_t> goc(g.co());
    g.doc(0, goc.data(), g.co());
    const int so = atoi(v[3]);
    uint32_t h = uint32_t(atoi(v[4])) * 2654435761u + 1;
    auto r = [&](uint32_t m) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return m ? h % m : 0; };
    int mo = 0;
    double lau = 0;
    for (int i = 0; i < so; ++i) {
      std::vector<uint8_t> b = goc;
      const uint32_t n = uint32_t(b.size());
      switch (i % 6) {
        case 0: b.resize(r(n)); break;                                                        // cắt cụt
        case 1: for (int k = 0; k < 40; ++k) b[r(n)] = uint8_t(r(256)); break;                 // đổi byte rải rác
        case 2: for (int k = 0; k < 6; ++k) b[r(n < 600 ? n : 600)] = uint8_t(r(256)); break;  // đổi phần đầu
        case 3: { const uint32_t o = r(n), d = r(4000); b.erase(b.begin() + o, b.begin() + (o + d < n ? o + d : n)); break; }
        case 4: { const uint32_t o = r(n), d = r(20000); for (uint32_t k = o; k < n && k < o + d; ++k) b[k] = r(8) ? 0xFF : uint8_t(r(256)); break; }
        default: for (uint32_t k = 0; k < n; k += 1 + r(900)) b[k] ^= uint8_t(1u << r(8));     // lật bit dày
      }
      uint8_t* p = static_cast<uint8_t*>(capLon(b.size() + 4096));  // sát trang cấm
      uint8_t* q = p + 4096;
      if (!b.empty()) memcpy(q, b.data(), b.size());
      NguonNho m(q, uint32_t(b.size()));
      const auto t = std::chrono::steady_clock::now();
      std::string x, y, z;
      docTheMp3(m, x, y, z);
      if (auto a = moNhac(&m, loi)) {
        ++mo;
        int16_t pcm[2 * 500];
        size_t tong = 0;
        for (int k; tong < 4000000 && (k = a->doc(pcm, 500)) > 0;) tong += size_t(k);
        for (int k = 0; k < 6; ++k) { a->nhay(r(a->dai() + 2000)); a->doc(pcm, 500); a->cho(); }
        a->nhay(0); a->doc(pcm, 500);
      }
      const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
      if (s > lau) lau = s;
      traLon(p);
    }
    printf("{\"bienThe\":%d,\"moDuoc\":%d,\"lauNhat\":%.3f}\n", so, mo, lau);
    return 0;
  }
  return 2;
}
