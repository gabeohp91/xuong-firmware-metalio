#pragma once
// Kiểu dùng chung của firmware Kính giấy. Không phụ thuộc Arduino để thử được trên máy tính.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

namespace kg {

constexpr int MAN_W = 684, MAN_H = 1216;   // khổ thật của màn khi cầm dọc
inline int RONG = MAN_W, CAO = MAN_H;      // khổ khung đang vẽ, đổi theo hướng xoay (datHuong)

// Bộ nhớ lớn (ảnh, trang, văn bản) nằm ở PSRAM; máy chỉ còn khoảng 120 KB RAM trong.
inline void* capLon(size_t n) {
#if defined(ESP_PLATFORM)
  return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
  return std::malloc(n);
#endif
}
void hetTacVu();   // tác vụ có ngăn xếp ở PSRAM tự kết thúc
inline void traLon(void* p) { std::free(p); }

// Khối nhớ lớn tự trả. Cấp hỏng thì p == nullptr, nơi dùng phải kiểm.
struct Khoi {
  uint8_t* p = nullptr;
  size_t n = 0;
  Khoi() = default;
  explicit Khoi(size_t c) { cap(c); }
  ~Khoi() { tra(); }
  Khoi(const Khoi&) = delete;
  Khoi& operator=(const Khoi&) = delete;
  Khoi(Khoi&& o) noexcept : p(o.p), n(o.n) { o.p = nullptr; o.n = 0; }
  Khoi& operator=(Khoi&& o) noexcept {
    if (this != &o) { tra(); p = o.p; n = o.n; o.p = nullptr; o.n = 0; }
    return *this;
  }
  bool cap(size_t c) { tra(); p = static_cast<uint8_t*>(capLon(c ? c : 1)); n = p ? c : 0; return p != nullptr; }
  void tra() { traLon(p); p = nullptr; n = 0; }
  explicit operator bool() const { return p != nullptr; }
};

// Nơi đọc byte ngẫu nhiên: tệp trên thẻ, một mục trong gói zip, hay vùng nhớ.
struct Nguon {
  virtual ~Nguon() = default;
  virtual uint32_t co() = 0;                                        // số byte
  virtual uint32_t doc(uint32_t cho, void* ra, uint32_t n) = 0;     // trả về số byte đọc được
};
struct NguonNho : Nguon {
  const uint8_t* p; uint32_t n;
  NguonNho(const void* d, uint32_t c) : p(static_cast<const uint8_t*>(d)), n(c) {}
  uint32_t co() override { return n; }
  uint32_t doc(uint32_t cho, void* ra, uint32_t c) override {
    if (cho >= n) return 0;
    if (c > n - cho) c = n - cho;
    __builtin_memcpy(ra, p + cho, c);
    return c;
  }
};
// Một khúc của nguồn khác.
struct NguonKhuc : Nguon {
  Nguon& g; uint32_t dau, n;
  NguonKhuc(Nguon& nguon, uint32_t d, uint32_t c) : g(nguon), dau(d), n(c) {}
  uint32_t co() override { return n; }
  uint32_t doc(uint32_t cho, void* ra, uint32_t c) override {
    if (cho >= n) return 0;
    if (c > n - cho) c = n - cho;
    return g.doc(dau + cho, ra, c);
  }
};

// Ảnh xám 8 bit, 0 đen, 255 trắng, mỗi hàng w byte.
struct Anh {
  int w = 0, h = 0;
  Khoi d;
  explicit operator bool() const { return d.p != nullptr && w > 0 && h > 0; }
  bool cap(int rong, int cao) { w = rong; h = cao; if (!d.cap(static_cast<size_t>(rong) * cao)) { w = h = 0; return false; } return true; }
};

// Giải JPEG hoặc PNG thành ảnh xám vừa trong khung wMax x hMax (giữ tỉ lệ, không phóng to).
// phu = true: ảnh phủ kín khung (cạnh nhỏ vừa khung), dùng cho bìa và hình nền.
// dungLai trả true thì bỏ dở (người dùng đã sang trang khác). Hỏng thì trả false và ghi lý do vào loi.
bool giaiAnh(Nguon& ng, int wMax, int hMax, Anh& ra, bool phu = false, bool (*dungLai)() = nullptr, std::string* loi = nullptr, int nguocMuc = -1);  // nguocMuc: xem kg_jpeg.h
// Chỉ đọc đầu tệp để biết cỡ.
bool coAnh(Nguon& ng, int& w, int& h);

// Một đoạn văn của tài liệu. Chữ là UTF-8 dựng sẵn (NFC), đã bỏ khoảng trắng thừa.
// Trong chữ, byte \x01 bật tắt đậm, \x02 bật tắt nghiêng.
struct Doan {
  enum Loai : uint8_t { THUONG, TIEU_DE1, TIEU_DE2, TIEU_DE3, GACH_DAU, TRICH, GIUA, ANH, NGAT_TRANG };
  Loai loai = THUONG;
  std::string chu;      // với ANH: đường dẫn hoặc mã ảnh trong tài liệu
  std::vector<std::string> lien;  // chú thích: cặp \x03 thứ i trỏ tới "tệp#neo", rỗng là chữ nhỏ thường (m²)
  uint32_t trangGoc = 0;  // PDF: trang gốc, tính từ 0
};
struct MucLuc { std::string ten; uint8_t cap = 0; uint32_t cho = 0; };  // cho: số thứ tự đoạn hoặc trang

}  // namespace kg
