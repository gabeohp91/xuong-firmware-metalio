#pragma once
// Phần bên trong của kg_pdf*, không dùng ở nơi khác.
#include <cmath>
#include <cstring>
#include <new>
#include <type_traits>

#include "kg_pdf.h"

namespace kg {
namespace pdf {

// ---------------------------------------------------------------- giới hạn chống tệp phá
constexpr uint32_t SO_DT_MAX = 1u << 20;        // số hiệu đối tượng lớn nhất
constexpr int SAU_NAP = 6;                      // đọc đối tượng lồng nhau
constexpr int SAU_GT = 24;                      // mảng, từ điển lồng nhau
constexpr int SAU_FORM = 8;                     // Form XObject, Type3, mẫu tô lồng nhau
constexpr uint32_t LENH_MAX = 3000000;          // số lệnh mỗi trang
constexpr uint32_t KY_MAX = 40000;              // số ký tự giữ khi rút chữ
constexpr uint32_t TRANG_MAX = 100000;

// ---------------------------------------------------------------- bộ nhớ
// Mảng lớn dần nằm ở PSRAM; chỉ chứa kiểu chép được bằng memcpy. Hết chỗ thì trả false.
template <class T>
struct Mang {
  static_assert(std::is_trivially_copyable<T>::value, "chỉ dùng kiểu chép được bằng memcpy");
  T* p = nullptr;
  uint32_t n = 0, c = 0;
  Mang() = default;
  ~Mang() { traLon(p); }
  Mang(const Mang&) = delete;
  Mang& operator=(const Mang&) = delete;
  bool danh(uint32_t m) {
    if (m <= c) return true;
    if (m > 0x7fffffffu / sizeof(T)) return false;
    T* q = static_cast<T*>(capLon(size_t(m) * sizeof(T)));
    if (!q) return false;
    if (n) std::memcpy(static_cast<void*>(q), p, size_t(n) * sizeof(T));
    traLon(p);
    p = q;
    c = m;
    return true;
  }
  bool them(const T& v) {
    if (n == c) {
      T giu = v;  // v có thể nằm trong chính mảng này
      if (!danh(c < 16 ? 16 : c + c / 2)) return false;
      p[n++] = giu;
      return true;
    }
    p[n++] = v;
    return true;
  }
  void gon() {  // trả phần thừa
    if (c > n + 16 && n) {
      T* q = static_cast<T*>(capLon(size_t(n) * sizeof(T)));
      if (q) { std::memcpy(static_cast<void*>(q), p, size_t(n) * sizeof(T)); traLon(p); p = q; c = n; }
    }
  }
  void tra() { traLon(p); p = nullptr; n = c = 0; }
  T& operator[](uint32_t i) { return p[i]; }
  const T& operator[](uint32_t i) const { return p[i]; }
  T& cuoi() { return p[n - 1]; }
};

#ifdef KG_PDF_KIEM_NHO  // bản thử: cấm phần chưa cấp trong Vung để ASan bắt được tràn giữa hai lần cấp
extern "C" void __asan_poison_memory_region(void const volatile*, size_t);
extern "C" void __asan_unpoison_memory_region(void const volatile*, size_t);
#define KG_CAM(p, n) __asan_poison_memory_region(p, n)
#define KG_CHO(p, n) __asan_unpoison_memory_region(p, n)
constexpr uint32_t KG_DEM = 16;
#else
#define KG_CAM(p, n) (void)0
#define KG_CHO(p, n) (void)0
constexpr uint32_t KG_DEM = 0;
#endif

// Vùng nhớ cấp dồn, trả một lượt. Vượt giới hạn thì xin() trả nullptr.
class Vung {
  struct Tang { Tang* truoc; uint32_t n, c; };
  Tang* dau_ = nullptr;
  uint32_t tong_ = 0, max_, tang_;
 public:
  explicit Vung(uint32_t max, uint32_t tang = 16384) : max_(max), tang_(tang) {}
  ~Vung() { xoa(); }
  Vung(const Vung&) = delete;
  Vung& operator=(const Vung&) = delete;
  struct Moc { void* t; uint32_t n; };
  Moc moc() const { return {dau_, dau_ ? dau_->n : 0}; }
  void lui(const Moc& m) {
    while (dau_ && dau_ != m.t) { Tang* t = dau_; dau_ = t->truoc; tong_ -= t->c; KG_CHO(t, t->c); traLon(t); }
    if (dau_) { dau_->n = m.n; KG_CAM(reinterpret_cast<uint8_t*>(dau_) + m.n, dau_->c - m.n); }
  }
  void xoa() { lui({nullptr, 0}); }
  uint32_t dung() const { return tong_; }
  void* xin(size_t n) {
    if (n > max_) return nullptr;
    uint32_t k = (uint32_t(n) + 7u) & ~7u;
    if (!k) k = 8;
    k += KG_DEM;
    if (!dau_ || dau_->c - dau_->n < k) {
      constexpr uint32_t D = (sizeof(Tang) + 7u) & ~7u;
      uint32_t c = k + D > tang_ ? k + D : tang_;
      if (tong_ + c > max_) return nullptr;
      Tang* t = static_cast<Tang*>(capLon(c));
      if (!t) return nullptr;
      t->truoc = dau_; t->n = D; t->c = c;
      dau_ = t; tong_ += c;
      KG_CAM(reinterpret_cast<uint8_t*>(t) + D, c - D);
    }
    void* r = reinterpret_cast<uint8_t*>(dau_) + dau_->n;
    KG_CHO(r, n);
    dau_->n += k;
    return r;
  }
  template <class T> T* xinMang(uint32_t n) {
    if (n > max_ / sizeof(T)) return nullptr;
    return static_cast<T*>(xin(size_t(n) * sizeof(T)));
  }
};

// Dựng một đối tượng lớn ở PSRAM.
template <class T>
struct GiuLon {
  T* p = nullptr;
  template <class... A> bool dung(A&&... a) {
    void* m = capLon(sizeof(T));
    if (m) p = new (m) T(static_cast<A&&>(a)...);
    return p != nullptr;
  }
  ~GiuLon() { if (p) { p->~T(); traLon(p); } }
  GiuLon() = default;
  GiuLon(const GiuLon&) = delete;
  GiuLon& operator=(const GiuLon&) = delete;
  T* operator->() { return p; }
  T& operator*() { return *p; }
};

// ---------------------------------------------------------------- giá trị PDF
enum Kieu : uint8_t { K_RONG, K_LOGIC, K_NGUYEN, K_THUC, K_CHUOI, K_TEN, K_MANG, K_TUDIEN, K_DONG, K_REF, K_LENH, K_HET };

// Giá trị nhỏ gọn; chuỗi, mảng, từ điển trỏ vào Vung. Từ điển: g[2k] khoá, g[2k+1] giá trị.
// Dòng (stream) là từ điển có thêm g[2n]: i = chỗ dữ liệu trong tệp, n = số hiệu; g[2n+1]: i = độ dài, n = thế hệ.
struct Gt {
  Kieu k = K_RONG;
  uint32_t n = 0;  // số byte, số phần tử, số cặp, hoặc thế hệ (K_REF)
  union { int32_t i; float f; const char* s; const Gt* g; };
  Gt() : i(0) {}
  bool laSo() const { return k == K_NGUYEN || k == K_THUC; }
  float so(float md = 0) const { return k == K_NGUYEN ? float(i) : k == K_THUC ? f : md; }
  int ng(int md = 0) const { return k == K_NGUYEN ? i : k == K_THUC ? (f > 2e9f ? 2000000000 : f < -2e9f ? -2000000000 : int(f)) : md; }
  bool dung(bool md = false) const { return k == K_LOGIC ? i != 0 : md; }
  bool ten(const char* t) const { return k == K_TEN && std::strcmp(s, t) == 0; }
  bool lenh(const char* t) const { return k == K_LENH && std::strcmp(s, t) == 0; }
  bool td() const { return k == K_TUDIEN || k == K_DONG; }
  const Gt* tim(const char* khoa) const {
    if (!td()) return nullptr;
    for (uint32_t j = 0; j < n; j++) if (std::strcmp(g[2 * j].s, khoa) == 0) return &g[2 * j + 1];
    return nullptr;
  }
};
inline Gt gtSo(int v) { Gt g; g.k = K_NGUYEN; g.i = v; return g; }
inline Gt gtRef(uint32_t so, uint32_t gen = 0) { Gt g; g.k = K_REF; g.i = int32_t(so); g.n = gen; return g; }

// ---------------------------------------------------------------- dòng byte
struct Luong {
  virtual ~Luong() = default;
  virtual int doc(uint8_t* ra, int n) = 0;  // số byte đọc được; 0 là hết (lỗi giữa chừng cũng coi là hết)
};
inline int docDu(Luong& l, uint8_t* ra, int n) {  // đọc cho đủ n byte nếu còn
  int d = 0;
  while (d < n) { int k = l.doc(ra + d, n - d); if (k <= 0) break; d += k; }
  return d;
}
struct LuongNho : Luong {
  const uint8_t* p; uint32_t n, i = 0;
  LuongNho(const void* d, uint32_t c) : p(static_cast<const uint8_t*>(d)), n(c) {}
  int doc(uint8_t* ra, int c) override {
    if (c <= 0 || i >= n) return 0;
    uint32_t k = uint32_t(c) < n - i ? uint32_t(c) : n - i;
    std::memcpy(ra, p + i, k); i += k;
    return int(k);
  }
};
struct GiuLuong {  // sở hữu một Luong
  Luong* p = nullptr;
  GiuLuong() = default;
  explicit GiuLuong(Luong* q) : p(q) {}
  ~GiuLuong() { delete p; }
  GiuLuong(const GiuLuong&) = delete;
  GiuLuong& operator=(const GiuLuong&) = delete;
  void dat(Luong* q) { if (q != p) { delete p; p = q; } }
  Luong* nha() { Luong* q = p; p = nullptr; return q; }
};

// Đọc từng byte qua bộ đệm do nơi gọi đưa.
struct Dem {
  Luong* l; uint8_t* b; int c, i = 0, n = 0;
  uint32_t qua = 0;  // số byte đã nạp trước bộ đệm hiện tại
  Dem(Luong* lu, uint8_t* bo, int cap) : l(lu), b(bo), c(cap) {}
  bool nap() { qua += uint32_t(n); i = 0; n = l->doc(b, c); if (n < 0) n = 0; return n > 0; }
  int xem() { return i < n || nap() ? b[i] : -1; }
  int lay() { return i < n || nap() ? b[i++] : -1; }
  uint32_t cho() const { return qua + uint32_t(i); }
};

// Tách từ và dựng giá trị.
class PhanTich {
 public:
  Dem& d;
  Vung& v;
  PhanTich(Dem& de, Vung& vu) : d(de), v(vu) {}
  Gt doc(int sau = 0);  // giá trị kế tiếp; lệnh trả K_LENH, hết trả K_HET. Trong mảng, từ điển "a b R" thành K_REF
 private:
  Mang<Gt> nx_;
  Mang<char> ch_;
  Gt gom(bool mang, int sau);
  Gt chuoi(Kieu k);
  Gt chuoiNgoac();
  Gt chuoiHex();
  Gt so(int c);
};
inline bool laTrang(int c) { return c == 32 || c == 10 || c == 13 || c == 9 || c == 12 || c == 0; }
inline bool laTach(int c) { return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '/' || c == '%'; }

// ---------------------------------------------------------------- mã hoá
struct MaHoa {
  enum Cach : uint8_t { KHONG, RC4, AES128, AES256 };
  bool co = false, meta = true;
  Cach dong = KHONG, chuoi = KHONG;
  uint8_t khoa[32];
  int nKhoa = 0;
};
struct ThamSoMa { int V = 0, R = 0, bit = 40; Gt O, U, OE, UE, id; int32_t P = 0; };
bool tinhKhoa(const ThamSoMa& t, MaHoa& m);  // với mật khẩu rỗng; false là cần mật khẩu
void khoaDoiTuong(const MaHoa& m, MaHoa::Cach c, uint32_t so, uint32_t gen, uint8_t ra[32], int& n);
Luong* luongGiaiMa(Luong* goc, MaHoa::Cach c, const uint8_t* khoa, int n);  // nhận sở hữu goc
uint32_t giaiMaTaiCho(uint8_t* p, uint32_t n, MaHoa::Cach c, const uint8_t* khoa, int nk);

// ---------------------------------------------------------------- bộ lọc (đều nhận sở hữu goc; hết bộ nhớ trả nullptr)
struct ThamSoLoc { int predictor = 1, mau = 1, bit = 8, cot = 1; };
struct ThamSoFax { int K = 0, cot = 1728, hang = 0; bool canByte = false, den1 = false; };
Luong* luongFlate(Luong* goc);
Luong* luongLzw(Luong* goc, int som);
Luong* luongA85(Luong* goc);
Luong* luongHex(Luong* goc);
Luong* luongRL(Luong* goc);
Luong* luongDuDoan(Luong* goc, const ThamSoLoc& t);
Luong* luongFax(Luong* goc, const ThamSoFax& t);
enum LoaiAnh : uint8_t { A_THUONG, A_JPEG, A_JPX, A_JBIG2 };

// ---------------------------------------------------------------- tệp
class Tep {
 public:
  Nguon* ng = nullptr;
  uint32_t co = 0;
  MaHoa ma;
  Gt goc, thongTin;  // tham chiếu Root và Info
  std::string canhBao;
  bool daDungLai = false;

  ~Tep() { xoaBang(); }
  bool mo(Nguon* n, std::string& loi);
  uint32_t docTho(uint32_t cho, void* ra, uint32_t n);
  bool nap(uint32_t so, Gt& ra, Vung& v);     // đọc đối tượng
  Gt giai(const Gt& g, Vung& v);              // theo tham chiếu tới giá trị thật
  Gt lay(const Gt& d, const char* k, Vung& v) { const Gt* g = d.tim(k); return g ? giai(*g, v) : Gt(); }
  Gt lay2(const Gt& d, const char* k, const char* k2, Vung& v) { Gt g = lay(d, k, v); return g.k == K_RONG ? lay(d, k2, v) : g; }
  Gt o(const Gt& m, uint32_t i, Vung& v) { return m.k == K_MANG && i < m.n ? giai(m.g[i], v) : Gt(); }
  // Mở dòng đã giải mã và giải nén. Gặp bộ lọc ảnh: loai != nullptr thì dừng trước nó và ghi loại, không thì trả nullptr.
  // tho: true nếu dữ liệu ảnh nằm nguyên trong tệp (không mã hoá, không lọc trước).
  Luong* moDong(const Gt& dong, Vung& v, LoaiAnh* loai = nullptr, bool* tho = nullptr);
  Luong* loc(Luong* l, const Gt& td, Vung& v, LoaiAnh* loai, int* soLoc);  // nhận sở hữu l
  bool docHet(const Gt& dong, Vung& v, Khoi& ra, uint32_t max);  // cả dòng vào bộ nhớ; dài hơn max thì trả false
  bool dungLaiBang();
  uint32_t soLon() const { return soLon_; }
  bool coDT(uint32_t so) const { return muc(so) > 1; }
  void baoThieu(const char* s) { if (canhBao.empty()) canhBao = s; }

 private:
  static constexpr uint32_t CO_O = 4096, SO_O = 8;
  Khoi nho_;
  uint32_t oCho_[SO_O], oLan_[SO_O], oCo_[SO_O], lan_ = 0;
  // số hiệu -> chỗ trong tệp, hoặc bit 31 + số hiệu dòng đối tượng; 0 chưa biết, 1 đã xoá
  uint32_t* bang_[SO_DT_MAX / 1024] = {};
  uint32_t soLon_ = 0, lech_ = 0;
  int sau_ = 0;
  Vung vt_{1 << 20, 4096};
  Gt maHoaGt_, idGt_;
  struct DongDT { uint32_t so = 0, n = 0, dau = 0, lan = 0; Khoi d; } dt_[4];

  uint32_t muc(uint32_t so) const { return so < SO_DT_MAX && bang_[so >> 10] ? bang_[so >> 10][so & 1023] : 0; }
  bool datMuc(uint32_t so, uint32_t gt, bool de);
  void xoaBang();
  bool docBang(uint32_t cho);
  bool docMotBang(uint32_t cho, uint32_t& truoc, uint32_t& xrefStm);
  bool docBangDong(const Gt& d);
  void nhanTrailer(const Gt& d);
  bool docTai(uint32_t cho, uint32_t so, Gt& ra, Vung& v, bool giaiMa);
  bool hetDongTai(uint32_t cho);
  uint32_t timHetDong(uint32_t cho);
  DongDT* moDongDT(uint32_t so);
  bool napDongLon(uint32_t soDong, uint32_t so, Gt& ra, Vung& v);  // dòng đối tượng quá lớn để giữ trong RAM
  uint32_t daLon_ = 0, quaCo_ = 0;
  bool moMaHoa(std::string& loi);
  void giaiMaGt(Gt& g, const uint8_t* khoa, int nk, int sau);
};

// Đọc một khúc của tệp.
struct LuongTep : Luong {
  Tep& t; uint32_t i, het;
  LuongTep(Tep& te, uint32_t cho, uint32_t n) : t(te), i(cho), het(n > 0xffffffffu - cho ? 0xffffffffu : cho + n) { if (het > t.co) het = t.co; }
  int doc(uint8_t* ra, int n) override {
    if (i >= het || n <= 0) return 0;
    uint32_t k = uint32_t(n) < het - i ? uint32_t(n) : het - i;
    k = t.docTho(i, ra, k);
    i += k;
    return int(k);
  }
};

// ---------------------------------------------------------------- ma trận
struct MaTran {
  float a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
  void ap(float x, float y, float& X, float& Y) const { X = a * x + c * y + e; Y = b * x + d * y + f; }
  float dinh() const { return a * d - b * c; }
  bool nghich(MaTran& r) const {
    float D = dinh();
    if (!(std::fabs(D) > 1e-20f) || !std::isfinite(D)) return false;
    r.a = d / D; r.b = -b / D; r.c = -c / D; r.d = a / D;
    r.e = (c * f - d * e) / D; r.f = (b * e - a * f) / D;
    return r.tot();
  }
  bool tot() const { return std::isfinite(a) && std::isfinite(b) && std::isfinite(c) && std::isfinite(d) && std::isfinite(e) && std::isfinite(f); }
};
inline MaTran nhan(const MaTran& m, const MaTran& n) {  // m trước rồi n sau
  return {m.a * n.a + m.b * n.c, m.a * n.b + m.b * n.d, m.c * n.a + m.d * n.c, m.c * n.b + m.d * n.d,
          m.e * n.a + m.f * n.c + n.e, m.e * n.b + m.f * n.d + n.f};
}
bool docMaTran(Tep& t, const Gt& g, Vung& v, MaTran& m);
bool docHop(Tep& t, const Gt& g, Vung& v, float h[4]);  // hình chữ nhật đã xếp x0<x1, y0<y1

// ---------------------------------------------------------------- phông
struct DoanMa { uint32_t lo, hi, ra; };  // mã lo..hi -> ra + (mã - lo); ra có bit 31: chỉ số vào kho chuỗi
struct RongCid { uint16_t lo, hi; float w; };
struct CMap {
  struct Khong { uint8_t n; uint32_t lo, hi; } kg[40];
  int nKg = 0;
  bool doc = false;     // chữ dọc
  Mang<DoanMa> m;
  Mang<uint32_t> kho;   // chuỗi nhiều ký tự: số lượng rồi tới các mã Unicode
  void xep();
  const DoanMa* tim(uint32_t ma) const;
};
bool docCMap(Luong& l, CMap& c, bool uni);

enum TepPhong : uint8_t { TP_KHONG, TP_TRUETYPE, TP_CFF, TP_TYPE1 };
struct Phong {
  uint32_t so = 0;
  bool cid = false, t3 = false, dam = false, nghieng = false, doc = false, kyHieu = false, coMa = false, utf16 = false, daSuy = false,
       maUni = false, gidChuan = false;  // mã chữ chính là Unicode; mã chữ là số glyph theo thứ tự của Arial, Times
  TepPhong tep = TP_KHONG;
  Gt dongTep;                  // dòng chứa phông nhúng
  float* rong = nullptr;       // 256, phần nghìn em (Type3: đơn vị của FontMatrix)
  uint16_t* uni = nullptr;     // 256
  const char** ten = nullptr;  // 256 tên glyph
  RongCid* w = nullptr; uint32_t nw = 0; float dw = 1000;
  CMap* toUni = nullptr;
  CMap* maHoa = nullptr;       // CMap nhúng của phông Type0
  const uint8_t* gid = nullptr; uint32_t nGid = 0;  // CIDToGIDMap
  uint32_t* uniGid = nullptr; uint32_t nUniGid = 0; // suy từ phông nhúng khi thiếu ToUnicode
  Gt charProcs, taiNguyen; MaTran fm;
  ~Phong() { delete toUni; delete maHoa; }
  float rongCua(uint32_t cid) const;                            // phần nghìn em
  int layMa(const uint8_t* p, uint32_t n, uint32_t& ma, uint32_t& cid) const;  // số byte đã dùng
  uint32_t gidCua(uint32_t c) const { return gid ? (2 * c + 1 < nGid ? uint32_t(gid[2 * c]) << 8 | gid[2 * c + 1] : 0) : c; }
  int unicode(uint32_t ma, uint32_t cid, uint32_t* ra, int max) const;        // số ký tự; 0 là không biết
};
// Kho phông của tài liệu, dùng lại giữa các trang.
class BoPhong {
 public:
  Vung v{2 << 20};
  Phong* lay(Tep& t, const Gt& g, Vung& vTam);
  void donNeuDay();  // gọi đầu mỗi trang
  void xoa();
  ~BoPhong() { xoa(); }
 private:
  static constexpr int MAX = 96;
  Phong* p_[MAX] = {};
  int n_ = 0;
  bool nap(Tep& t, const Gt& g, const Gt& d, Phong& p, Vung& vTam);
  bool napDon(Tep& t, const Gt& g, const Gt& d, Phong& p, Vung& vTam);
  bool napCid(Tep& t, const Gt& d, Phong& p, Vung& vTam);
  void napMoTa(Tep& t, const Gt& fd, Phong& p, Vung& vTam);
};
int uniCuaTen(const char* ten, uint32_t* ra, int max);  // tên glyph -> Unicode, trả số ký tự
const char* tenCuaUni(uint32_t u);

// Phông Type1 (FontFile): FreeType của dự án không kèm trình đọc loại này nên tự giải.
struct ButVe {  // nơi nhận nét của glyph, toạ độ đơn vị phông
  virtual ~ButVe() = default;
  virtual void toi(float x, float y) = 0;
  virtual void thang(float x, float y) = 0;
  virtual void cong(float x1, float y1, float x2, float y2, float x3, float y3) = 0;
};
class Type1 {
 public:
  bool mo(const uint8_t* d, uint32_t n);
  bool ve(const char* ten, ButVe& b);
  const char* maHoa(int ma) const { return ma >= 0 && ma < 256 ? ma_[ma] : nullptr; }
  MaTran fm{0.001f, 0, 0, 0.001f, 0, 0};
 private:
  struct Muc { const char* ten; uint32_t cho, n; };
  Vung v_{1 << 20};
  Khoi d_;
  Mang<Muc> glyph_, sub_;
  const char* ma_[256] = {};
  int lenIV_ = 4;
  struct Chay;
  bool chay(uint32_t cho, uint32_t n, Chay& c, int sau);
  const Muc* tim(const char* ten) const;
};
// Bù bảng Unicode từ tệp phông nhúng khi PDF không có ToUnicode (kg_pdf_ve.cpp, dùng FreeType).
void suyUnicode(Tep& t, Phong& p, Vung& v, Vung& vTam);

// ---------------------------------------------------------------- máy chạy nội dung trang
struct Mau;
struct TrangThai {
  MaTran ctm;
  float tc = 0, tw = 0, th = 1, tl = 0, tfs = 0, tr = 0;
  int tmode = 0;
  Phong* ph = nullptr;
  float ca = 1, CA = 1;
  float lw = 1, miter = 10;
  uint8_t cap = 0, join = 0, nDash = 0, nhan = 0;  // nhan: hoà trộn kiểu nhân
  float dash[8], dashPha = 0;
  uint8_t to = 0, net = 0;         // màu xám hiện tại
  const Mau *mTo = nullptr, *mNet = nullptr;
  Gt mauTo, mauNet;                // mẫu tô (Pattern), K_RONG là không có
  int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;  // khung cắt
  int mat = -1, mem = -1;          // mặt nạ cắt, mặt nạ mềm (SMask của ExtGState)
};

class May {
 public:
  May(Tep& te, BoPhong& b, Vung& vu) : t(te), bp(b), v(vu) {}
  virtual ~May() = default;
  bool (*dungLai)() = nullptr;
  bool bo = false;  // người gọi bảo dừng
  const Mang<uint32_t>* ocTat = nullptr;
  bool chayTrang(const Gt& trang, const Gt& res, const MaTran& ctm);

 protected:
  Tep& t; BoPhong& bp; Vung& v;
  TrangThai s;
  Mang<TrangThai> nganS;
  MaTran tm, tlm, ctmGoc;
  int sauForm = 0;
  uint32_t soLenh = 0, soKy = 0;
  int an = 0, dauTrang = 0;       // đang trong lớp ẩn, trong phần đầu/chân trang tự khai
  bool khongMau = false;          // Type3 d1 hoặc mẫu tô không màu: bỏ lệnh đổi màu

  bool chay(Luong& l, const Gt& res);
  bool chayDong(const Gt& dong, const Gt& res);
  void form(const Gt& f, const Gt& res);
  void luu();
  void tra(uint32_t toi);
  Gt taiNguyen(const Gt& res, const char* loai, const Gt& ten, bool giuRef = false);
  bool lopAn(const Gt& g);
  bool bo_();                     // hỏi người gọi còn cần kết quả không

  virtual void kyTu(Phong& p, uint32_t ma, uint32_t cid, const MaTran& trm, float rong, const Gt& res) = 0;
  virtual void anh(const Gt& dong, Luong* trong, const Gt& res) = 0;  // trong != nullptr: ảnh nội dòng, đã qua bộ lọc
  virtual void moDuong(float, float) {}
  virtual void keDuong(float, float) {}
  virtual void congDuong(float, float, float, float, float, float) {}
  virtual void dongDuong() {}
  virtual void veDuong(bool /*to*/, bool /*net*/, bool /*chanLe*/) {}
  virtual void catDuong(bool /*chanLe*/) {}
  virtual void hetDuong() {}
  virtual void lenhMau(const char*, const Gt*, int, const Gt&) {}
  virtual void lenhGs(const Gt&) {}
  virtual void lenhSh(const Gt&) {}
  virtual void moChu() {}
  virtual void hetChu() {}
  virtual void giuMat(int) {}     // thêm một nơi trỏ tới mặt nạ cắt
  virtual void boMat(int) {}

  float curX = 0, curY = 0;
  const uint8_t* jpegTrong = nullptr; uint32_t nJpegTrong = 0;  // ảnh JPEG nội dòng
 private:
  struct NhoTN { const Gt* res; char loai[4]; const char* ten; Gt gt; bool ref; };
  Mang<NhoTN> nhoTN_;
  uint32_t dayS_ = 0, thuaS_ = 0;
  int cat_ = 0;                   // W hay W* đang chờ lệnh vẽ
  void lenh(const Gt& l, const Gt* a, int n, const Gt& res, PhanTich& pt);
  void hienChuoi(const Gt& g, const Gt& res);
  void anhTrong(PhanTich& pt, const Gt& res);
  Mang<uint8_t> nganMC;           // loại của từng BDC đang mở
};

// ---------------------------------------------------------------- tài liệu
// Một ký tự đã đặt chỗ trên trang (toạ độ điểm, y hướng xuống, đã xoay cho đứng).
struct Ky {
  float x0, x1, y, co;
  uint32_t cp : 21, dam : 1, nghieng : 1, huong : 3;
};
struct DauTrang { int trang = -1; uint32_t dau[4] = {}; float y[4] = {}; };  // dấu nhận dạng 2 dòng đầu, 2 dòng cuối
struct TrangChu {  // kết quả chạy một trang ở chế độ rút chữ
  int trang = -1;
  float w = 0, h = 0;
  Mang<Ky> ky;
  uint32_t khongRo = 0;   // số ký tự không đổi được ra Unicode
  bool coHinh = false;    // có ảnh hoặc nét vẽ
  float dtAnh = 0;        // phần diện tích trang bị ảnh phủ (0..1)
};
struct Trang { Gt d, res; float hop[4]; int xoay; };

struct Than {
  Tep tep;
  BoPhong bp;
  Mang<uint32_t> trang;     // số hiệu đối tượng của từng trang
  Mang<uint32_t> ocTat;     // lớp nội dung đang tắt
  TrangChu* sau = nullptr;  // trang kế đã chạy sẵn khi so đầu trang
  DauTrang nhoDau[6];
  int iDau = 0;
  float coThan = 0;         // cỡ chữ thân bài của cả tài liệu
  bool moTrang(int i, Trang& tr, Vung& v);
  void khung(const Trang& tr, float& w, float& h, MaTran& m) const;  // ma trận đưa toạ độ PDF về điểm, y xuống
  ~Than() { delete sau; }
};
bool rutTrang(Than& t, int i, std::vector<Doan>& ra);
bool veTrangPdf(Than& t, int i, Anh& ra, int rong, float x0, float y0, float x1, float y1, bool (*dungLai)());
void datPhongThay(const uint8_t* thuong, size_t n1, const uint8_t* dam, size_t n2);
void themUtf8(std::string& s, uint32_t cp);
uint32_t ghepDau(uint32_t goc, uint32_t dau);  // 0: không ghép được
void chuoiPdf(const Gt& g, std::string& ra);   // chuỗi văn bản của PDF (UTF-16, UTF-8, PDFDoc) -> UTF-8 NFC

// Màu
struct Mau {
  enum Loai : uint8_t { XAM, RGB, CMYK, LAB, BANG, TACH, MAU } loai = XAM;
  int n = 1;
  int bangMax = 0;
  const Mau* nen = nullptr;  // không gian gốc của Pattern
  uint8_t lut[256];          // n == 1: bảng màu; TACH n > 1: lut[k] là sức đậm của mực thứ k
  uint8_t xam(const float* c) const;
};

}  // namespace pdf
}  // namespace kg
