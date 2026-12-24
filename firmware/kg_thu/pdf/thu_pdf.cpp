// Chương trình thử kg_pdf trên máy tính.
//   thu_pdf chu <pdf> [trang]            in chữ rút được (mỗi đoạn một dòng JSON)
//   thu_pdf ve <pdf> <trang> <ra.pgm> [rong x0 y0 x1 y1]
//   thu_pdf mucluc <pdf>
//   thu_pdf do <pdf> [số trang tối đa]   đo thời gian, bộ nhớ đỉnh, stack đỉnh
//   thu_pdf het <pdf> [bước]             giả hết bộ nhớ ở từng lần cấp phát
//   thu_pdf pha <pdf> <hạt> <số biến thể> [dòng]  phá tệp ngẫu nhiên rồi chạy đủ mọi hàm
#include <chrono>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "kg_pdf.h"
#ifdef DEM_BO_NHO  // bộ nhớ của stb không tính vào số đo
extern "C" { void* __real_malloc(size_t); void* __real_realloc(void*, size_t); void __real_free(void*); }
#define STBI_MALLOC __real_malloc
#define STBI_REALLOC __real_realloc
#define STBI_FREE __real_free
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#ifndef STBI_MALLOC
#define STBI_MALLOC malloc
#define STBI_REALLOC realloc
#define STBI_FREE free
#endif
#include "stb_image.h"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

using namespace kg;

// ---------------------------------------------------------------- đếm bộ nhớ (nối bằng -Wl,--wrap=malloc...)
static size_t g_dang = 0, g_dinh = 0, g_soLan = 0, g_lonNhat = 0;
static bool g_dem = true;
static long g_hetSau = -1;  // cấp phát thứ mấy thì giả hết bộ nhớ; -1 không giả
#ifdef DEM_BO_NHO
extern "C" {
void* __real_malloc(size_t); void* __real_calloc(size_t, size_t); void* __real_realloc(void*, size_t); void __real_free(void*);
size_t _msize(void*);
static void cong(void* p) { if (p && g_dem) { const size_t n = _msize(p); g_dang += n; g_soLan++; if (n > g_lonNhat) g_lonNhat = n; if (g_dang > g_dinh) g_dinh = g_dang; } }
static void tru(void* p) { if (p && g_dem) g_dang -= _msize(p); }
static bool het() { return g_hetSau >= 0 && --g_hetSau < 0; }  // chỉ lần cấp thứ N hỏng
void* __wrap_malloc(size_t n) { if (het()) return nullptr; void* p = __real_malloc(n); cong(p); return p; }
void* __wrap_calloc(size_t a, size_t b) { void* p = __real_calloc(a, b); cong(p); return p; }
void* __wrap_realloc(void* q, size_t n) { tru(q); void* p = __real_realloc(q, n); if (!p) cong(q); else cong(p); return p; }
void __wrap_free(void* p) { tru(p); __real_free(p); }
}
// new thường (std::string, std::vector) trên máy hỏng là dừng máy nên không giả hết ở đây; mô-đun dùng capLon và new (nothrow)
static void* moi(size_t n) { void* p = __real_malloc(n ? n : 1); cong(p); return p; }
void* operator new(size_t n) { return moi(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return __wrap_malloc(n ? n : 1); }
void* operator new[](size_t n) { return moi(n); }
void operator delete(void* p) noexcept { __wrap_free(p); }
void operator delete(void* p, size_t) noexcept { __wrap_free(p); }
void operator delete[](void* p) noexcept { __wrap_free(p); }
void operator delete[](void* p, size_t) noexcept { __wrap_free(p); }
#endif

// ---------------------------------------------------------------- giaiAnh giả, dùng stb_image; phần giải nén không tính vào bộ nhớ đo
namespace kg {
bool giaiAnh(Nguon& ng, int wM, int hM, Anh& ra, bool phu, bool (*dungLai)(), std::string* loi, int) {
  const uint32_t n0 = ng.co();
  uint8_t* b = static_cast<uint8_t*>(STBI_MALLOC(n0 + 1));
  const uint32_t nb = b ? ng.doc(0, b, n0) : 0;
  int w = 0, h = 0, n = 0;
  uint8_t* p = nullptr;
  if (stbi_info_from_memory(b, int(nb), &w, &h, &n) && int64_t(w) * h < 60000000) p = stbi_load_from_memory(b, int(nb), &w, &h, &n, 1);
  STBI_FREE(b);
  if (!p || (dungLai && dungLai())) { if (loi) *loi = "Ảnh hỏng"; stbi_image_free(p); return false; }
  const float a = float(wM) / w, c = float(hM) / h;
  float s = phu ? std::max(a, c) : std::min(a, c);
  const int dw = s >= 1 ? w : std::max(1, int(w * s + .5f)), dh = s >= 1 ? h : std::max(1, int(h * s + .5f));
  const bool ok = ra.cap(dw, dh);
  for (int y = 0; ok && y < dh; y++)
    for (int x = 0; x < dw; x++) {
      const int x0 = int(int64_t(x) * w / dw), x1 = std::max(x0 + 1, int(int64_t(x + 1) * w / dw)), y0 = int(int64_t(y) * h / dh), y1 = std::max(y0 + 1, int(int64_t(y + 1) * h / dh));
      uint64_t t = 0;
      for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) t += p[size_t(j) * w + i];
      ra.d.p[size_t(y) * dw + x] = uint8_t(t / (uint64_t(x1 - x0) * (y1 - y0)));
    }
  stbi_image_free(p);
  return ok;
}
}

// ---------------------------------------------------------------- nguồn tệp, đếm lượt đọc
struct NguonTep : Nguon {
  FILE* f; uint32_t n; uint64_t luot = 0, byte = 0;
  explicit NguonTep(const char* t) { f = fopen(t, "rb"); n = 0; if (f) { fseek(f, 0, SEEK_END); n = uint32_t(ftell(f)); } }
  ~NguonTep() override { if (f) fclose(f); }
  uint32_t co() override { return n; }
  uint32_t doc(uint32_t c, void* ra, uint32_t k) override {
    luot++; byte += k;
    if (!f || c >= n || fseek(f, long(c), SEEK_SET)) return 0;
    return uint32_t(fread(ra, 1, k, f));
  }
};
static double gio() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string js(const std::string& s) {
  std::string r = "\"";
  for (unsigned char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += char(c); } else if (c < 32) { char b[8]; snprintf(b, 8, "\\u%04x", c); r += b; } else r += char(c); }
  return r + "\"";
}
static std::vector<uint8_t> docTep(const char* t) {
  std::vector<uint8_t> b;
  if (FILE* f = fopen(t, "rb")) { fseek(f, 0, SEEK_END); b.resize(size_t(ftell(f))); fseek(f, 0, SEEK_SET); b.resize(fread(b.data(), 1, b.size(), f)); fclose(f); }
  return b;
}

// ---------------------------------------------------------------- đo stack: tô mẫu vào stack của một luồng riêng rồi xem đã bị ghi tới đâu
static size_t g_stack = 0;
static volatile uintptr_t g_day = 0;
#ifndef __has_feature
#define __has_feature(x) 0
#endif
__attribute__((noinline)) static void son(size_t n) { volatile uint8_t* q = static_cast<volatile uint8_t*>(__builtin_alloca(n)); for (size_t i = 0; i < n; i++) q[i] = 0xA5; g_day = uintptr_t(q); }
template <class F> __attribute__((noinline)) static void goi(F& f) { f(); }
template <class F>
static void doStack(F f) {
#if defined(__SANITIZE_ADDRESS__) || __has_feature(address_sanitizer)
  f();
#else
  constexpr size_t N = 300000;
  son(N);
  goi(f);
  volatile uint8_t* d = reinterpret_cast<volatile uint8_t*>(uintptr_t(g_day));
  size_t i = 0;
  while (i < N && d[i] == 0xA5) i++;
  g_stack = std::max(g_stack, N - i);
#endif
}

static bool luuPgm(const char* t, const Anh& a) {
  FILE* f = fopen(t, "wb");
  if (!f) return false;
  fprintf(f, "P5\n%d %d\n255\n", a.w, a.h);
  fwrite(a.d.p, 1, size_t(a.w) * a.h, f);
  fclose(f);
  return true;
}

static int g_dungDem = 0;
static bool dungSau() { return --g_dungDem < 0; }

// Chạy đủ các hàm trên một tệp; dùng cho phép thử phá.
static void chayHet(Nguon& ng, int maxTrang, uint32_t hat) {
  Pdf p;
  std::string loi;
  if (!p.mo(&ng, loi)) { if (loi.empty()) { printf("LOI: thieu ly do\n"); exit(3); } return; }
  std::vector<MucLuc> ml;
  p.mucLuc(ml);
  p.tieuDe();
  const int n = p.soTrang();
  for (int i = 0; i < n && i < maxTrang; i++) {
    float w, h;
    p.khoTrang(i, w, h);
    std::vector<Doan> d;
    p.rutChu(i, d);
    Anh a;
    g_dungDem = (hat % 5 == 0) ? int(hat % 97) : 4000;
    if (hat % 3) p.veTrang(i, a, 342, 0, 0, 1, 1, dungSau);
    else p.veTrang(i, a, 300, 0.2f, 0.3f, 0.5f, 0.6f, dungSau);
  }
}

int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
#ifdef _WIN32
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#endif
  if (c < 3) return 2;
  const std::string l = v[1];
  static std::vector<uint8_t> f1, f2;
  g_dem = false;
  if (const char* e = getenv("KG_PHONG")) f1 = docTep(e);
  if (const char* e = getenv("KG_PHONG_DAM")) f2 = docTep(e);
  g_dem = true;
  Pdf::phongThay(f1.data(), f1.size(), f2.empty() ? nullptr : f2.data(), f2.size());

  if (l == "pha") {
    g_dem = false;
    const std::vector<uint8_t> goc = docTep(v[2]);
    g_dem = true;
    const uint32_t hat0 = uint32_t(atoi(v[3])), so = uint32_t(atoi(v[4]));
    double lau = 0; uint32_t lauO = 0; size_t dinhMax = 0;
    for (uint32_t k = 0; k < so; k++) {
      uint32_t r = (hat0 + k) * 2654435761u + 12345;
      auto ngau = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r; };
      g_dem = false;
      std::vector<uint8_t>* b = new std::vector<uint8_t>(goc);
      const int kieu = int((hat0 + k) % 6);
      const size_t n = b->size();
      if (kieu == 0) b->resize(ngau() % n);                                              // cắt cụt
      else if (kieu == 1) for (int i = 0; i < 1 + int(ngau() % 8); i++) (*b)[ngau() % n] = uint8_t(ngau());           // vài byte
      else if (kieu == 2) for (size_t i = 0; i < n / 200 + 1; i++) (*b)[ngau() % n] = uint8_t(ngau());                 // nhiều byte
      else if (kieu == 3) { const size_t a = ngau() % n, m = std::min<size_t>(n - a, ngau() % 2000); b->erase(b->begin() + long(a), b->begin() + long(a + m)); }  // mất một khúc
      else if (kieu == 4) { const size_t a = ngau() % n, m = std::min<size_t>(n - a, ngau() % 4000), d = ngau() % n; std::vector<uint8_t> x(b->begin() + long(a), b->begin() + long(a + m)); b->insert(b->begin() + long(d), x.begin(), x.end()); }  // chép lặp
      else {                                                                              // đổi chữ số trong phần chữ: độ dài, số hiệu, chỗ
        for (int i = 0; i < 40; i++) { size_t a = ngau() % n; for (int q = 0; q < 200 && a < n; q++, a++) if ((*b)[a] >= '0' && (*b)[a] <= '9') { (*b)[a] = uint8_t('0' + ngau() % 10); if (ngau() % 4 == 0) (*b)[a] = '-'; break; } }
      }
      g_dem = true;
      printf("%u ", hat0 + k); fflush(stdout);
      const double t0 = gio();
      g_dinh = g_dang;
      const size_t nen = g_dang;
      { NguonNho ng(b->data(), uint32_t(b->size())); chayHet(ng, 3, hat0 + k); }
      dinhMax = std::max(dinhMax, g_dinh - nen);
      if (g_dang != nen) { printf("\nLOI: ro ri %zu byte o bien the %u\n", g_dang - nen, hat0 + k); return 4; }
      const double t = gio() - t0;
      if (t > lau) { lau = t; lauO = hat0 + k; }
      g_dem = false; delete b; g_dem = true;
    }
    printf("\nXONG %u bien the; lau nhat %.0f ms (bien the %u); bo nho dinh %.2f MB\n", so, lau, lauO, dinhMax / 1048576.0);
    return 0;
  }

  if (l == "het") {  // cho từng lần cấp phát thứ N hỏng, mọi hàm phải trả lỗi êm và không rò rỉ
    g_dem = false;
    const std::vector<uint8_t> goc = docTep(v[2]);
    g_dem = true;
    const int buoc = c > 3 ? atoi(v[3]) : 1;
    long k = 0;
    for (;; k += buoc) {
      const size_t nen = g_dang;
      g_hetSau = k;
      { NguonNho ng(goc.data(), uint32_t(goc.size())); chayHet(ng, 2, 1); }
      const bool xong = g_hetSau >= 0;
      g_hetSau = -1;
      if (g_dang != nen) { printf("LOI: ro ri %zu byte khi lan cap %ld hong\n", g_dang - nen, k); return 4; }
      if (xong) break;
    }
    printf("XONG gia het bo nho o %ld cho\n", k / buoc);
    return 0;
  }

  NguonTep ng(v[2]);
  size_t nen = g_dang;
  g_dinh = g_dang;
  Pdf p;
  std::string loi;
  double t0 = gio();
  bool ok = false;
  doStack([&] { ok = p.mo(&ng, loi); });
  const double tMo = gio() - t0;
  const size_t dMo = g_dinh - nen;
  if (!ok) { printf("LOI MO: %s\n", loi.c_str()); return 1; }
  if (l == "chu") {
    const int tu = c > 3 ? atoi(v[3]) : 0, den = c > 3 ? tu + 1 : p.soTrang();
    static const char* const LO[] = {"THUONG", "TD1", "TD2", "TD3", "GACH", "TRICH", "GIUA", "ANH", "NGAT"};
    for (int i = tu; i < den; i++) {
      std::vector<Doan> d;
      const bool r = p.rutChu(i, d);
      if (!r) printf("{\"trang\":%d,\"loi\":1}\n", i);
      for (auto& x : d) printf("{\"trang\":%u,\"loai\":\"%s\",\"chu\":%s}\n", x.trangGoc, LO[x.loai], js(x.chu).c_str());
      if (!p.canhBao().empty()) fprintf(stderr, "canh bao trang %d: %s\n", i, p.canhBao().c_str());
    }
  } else if (l == "ve" && c > 4) {
    Anh a;
    const int rong = c > 5 ? atoi(v[5]) : 684;
    const float o[4] = {c > 9 ? float(atof(v[6])) : 0, c > 9 ? float(atof(v[7])) : 0, c > 9 ? float(atof(v[8])) : 1, c > 9 ? float(atof(v[9])) : 1};
    t0 = gio();
    const bool r = p.veTrang(atoi(v[3]), a, rong, o[0], o[1], o[2], o[3]);
    printf("ve %s %dx%d %.1f ms dinh %.2f MB %s\n", r ? "duoc" : "HONG", a.w, a.h, gio() - t0, (g_dinh - nen) / 1048576.0, p.canhBao().c_str());
    if (r) luuPgm(v[4], a);
    return r ? 0 : 1;
  } else if (l == "mucluc") {
    std::vector<MucLuc> m;
    p.mucLuc(m);
    printf("tieu de: %s\nso trang: %d\n", p.tieuDe().c_str(), p.soTrang());
    for (int i = 0; i < p.soTrang() && i < 5; i++) { float w = 0, h = 0; p.khoTrang(i, w, h); printf("kho %d: %.1f x %.1f\n", i, w, h); }
    for (auto& x : m) printf("%*s%s -> %u\n", x.cap * 2, "", x.ten.c_str(), x.cho);
  } else if (l == "do") {
    const int n = std::min(p.soTrang(), c > 3 ? atoi(v[3]) : 100000);
    double tc = 0, tcM = 0, tv = 0, tvM = 0; size_t dc = 0, dv = 0; int hongC = 0, hongV = 0; std::string cb;
    const uint64_t b0 = ng.byte;
    size_t stC = 0, stV = 0;
    g_stack = 0;
    for (int i = 0; i < n; i++) {
      std::vector<Doan> d;
      g_dinh = g_dang;
      double a = gio();
      bool r = false;
      doStack([&] { r = p.rutChu(i, d); });
      a = gio() - a; tc += a; tcM = std::max(tcM, a); dc = std::max(dc, g_dinh - nen); hongC += !r;
    }
    stC = g_stack; g_stack = 0;
    for (int i = 0; i < n; i++) {
      Anh x;
      g_dinh = g_dang;
      double a = gio();
      bool r = false;
      doStack([&] { r = p.veTrang(i, x, 684, 0, 0, 1, 1); });
      a = gio() - a; tv += a; tvM = std::max(tvM, a); dv = std::max(dv, g_dinh - nen); hongV += !r;
      if (cb.empty()) cb = p.canhBao();
    }
    stV = g_stack;
    printf("trang %d | mo %.1f ms %.2f MB | chu tb %.2f max %.1f ms, dinh %.2f MB, stack %zu, hong %d | ve tb %.2f max %.1f ms, dinh %.2f MB, stack %zu, hong %d | doc %.1f MB | %s\n",
           p.soTrang(), tMo, dMo / 1048576.0, tc / n, tcM, dc / 1048576.0, stC, hongC, tv / n, tvM, dv / 1048576.0, stV, hongV, (ng.byte - b0) / 1048576.0, cb.c_str());
  }
  return 0;
}
