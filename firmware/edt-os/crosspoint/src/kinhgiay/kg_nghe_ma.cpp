#include "kg_nghe_ma.h"

#include <minimp3.h>

#include <cstring>
#include <new>

namespace kg {
namespace {

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t be24(const uint8_t* p) { return uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2]; }
uint32_t be16(const uint8_t* p) { return uint32_t(p[0]) << 8 | p[1]; }
uint32_t le32(const uint8_t* p) { return uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; }
uint32_t le16(const uint8_t* p) { return uint32_t(p[1]) << 8 | p[0]; }
uint32_t bay(const uint8_t* p) { return uint32_t(p[0] & 127) << 21 | uint32_t(p[1] & 127) << 14 | uint32_t(p[2] & 127) << 7 | (p[3] & 127); }

// Số byte của các thẻ ID3v2 ở đầu tệp (có thể vài thẻ nối nhau).
uint32_t boId3v2(Nguon& ng) {
  const uint32_t co = ng.co();
  uint32_t o = 0;
  for (int lan = 0; lan < 8; ++lan) {
    uint8_t h[10];
    if (ng.doc(o, h, 10) != 10 || std::memcmp(h, "ID3", 3) != 0 || h[3] == 0xFF) break;
    const uint32_t n = 10 + bay(h + 6) + ((h[5] & 0x10) ? 10 : 0);
    if (n > co - o) return o + 10;  // độ dài vô lý: dò khung ngay sau đầu thẻ
    o += n;
  }
  return o;
}

// ---------------------------------------------------------------- khung MP3

struct Khung {
  uint8_t ban = 0;   // hai bit phiên bản: 3 MPEG-1, 2 MPEG-2, 0 MPEG-2.5
  uint8_t kenh = 0;
  uint16_t kbps = 0, byte = 0, mau = 0;
  uint32_t tan = 0;
  uint32_t nen() const { return (mau == 1152 ? 144000u : 72000u) * kbps; }  // nen/tan = cỡ khung chưa độn
};

bool giaiDau(const uint8_t* h, Khung& k) {
  static const uint16_t KBPS[2][16] = {{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
                                       {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}};
  static const uint32_t TAN[3] = {44100, 48000, 32000};
  if (h[0] != 0xFF || (h[1] & 0xE0) != 0xE0) return false;
  const int ban = (h[1] >> 3) & 3, lop = (h[1] >> 1) & 3, r = (h[2] >> 2) & 3;
  if (ban == 1 || lop != 1 || r == 3) return false;
  k.ban = uint8_t(ban);
  k.kbps = KBPS[ban == 3][h[2] >> 4];
  if (!k.kbps) return false;  // cũng loại dạng free-format, không gặp ở tệp nghe thật
  k.tan = TAN[r] >> (ban == 3 ? 0 : ban == 2 ? 1 : 2);
  k.kenh = (h[3] >> 6) == 3 ? 1 : 2;
  k.mau = ban == 3 ? 1152 : 576;
  k.byte = uint16_t(k.nen() / k.tan + ((h[2] >> 1) & 1));
  return true;
}
bool cungDong(const Khung& a, const Khung& b) { return a.ban == b.ban && a.tan == b.tan; }
int phuKhung(const Khung& k) { return k.ban == 3 ? (k.kenh == 1 ? 17 : 32) : (k.kenh == 1 ? 9 : 17); }

constexpr uint32_t DEM = 16384;       // cửa sổ đọc tệp
constexpr uint32_t CHI_MAX = 4096;    // số mốc của bảng chỉ chỗ
constexpr uint32_t DO_MO = 1u << 20;  // dò khung đầu tối đa 1 MB
constexpr uint32_t DO_GIUA = 1u << 21;

class Mp3 final : public NguonPcm {
 public:
  explicit Mp3(Nguon* g) : ng_(*g) {}

  bool mo(std::string& loi) {
    const size_t cDec = (sizeof(mp3dec_t) + 15) & ~size_t(15), cNhap = (mp3dec_scratch_bytes() + 15) & ~size_t(15);
    if (!bo_.cap(cDec + cNhap + CHI_MAX * 4 + 1152 * 2 * 2 + DEM)) { loi = "Thiếu bộ nhớ để mở tệp nhạc"; return false; }
    dec_ = reinterpret_cast<mp3dec_t*>(bo_.p);
    nhap_ = bo_.p + cDec;
    chi_ = reinterpret_cast<uint32_t*>(bo_.p + cDec + cNhap);
    pcm_ = reinterpret_cast<int16_t*>(chi_ + CHI_MAX);
    dem_ = reinterpret_cast<uint8_t*>(pcm_ + 1152 * 2);
    std::memset(bo_.p, 0, cDec + cNhap);

    cuoi_ = ng_.co();
    const uint32_t dau = boId3v2(ng_);
    boDuoi(dau);
    uint32_t o;
    if (!timKhung(dau, DO_MO, goc_, o, true)) { loi = "Không phải tệp MP3 hoặc tệp đã hỏng"; return false; }
    dau_ = xingO_ = o;
    docXing(o);
    if (kieu_ == Kieu::CHUA) doKieu();
    if (!tongKhung_) tongKhung_ = uint32_t(uint64_t(cuoi_ - dau_) * tbMau_ / tbTu_);
    if (!tongKhung_) tongKhung_ = 1;
    const uint64_t tho = uint64_t(tongKhung_) * goc_.mau;
    tongMau_ = tho > uint64_t(boDau_) + boCuoi_ ? tho - boDau_ - boCuoi_ : 0;
    veDau();
    return true;
  }

  int tanSo() override { return int(goc_.tan); }
  int kenh() override { return goc_.kenh; }
  uint32_t dai() override { return uint32_t(tongMau_ * 1000 / goc_.tan); }
  uint32_t cho() override { return uint32_t(ra_ * 1000 / goc_.tan); }

  int doc(int16_t* ra, int soKhung) override {
    int xong = 0;
    while (xong < soKhung) {
      if (chanCuoi_ && ra_ >= tongMau_) break;
      if (pcmO_ >= pcmN_ && !khungKe()) {
        if (!hetTep_) { hetTep_ = true; tongMau_ = ra_; }  // đã tới cuối thật: độ dài hết là ước lượng
        break;
      }
      int n = pcmN_ - pcmO_;
      if (n > soKhung - xong) n = soKhung - xong;
      if (chanCuoi_ && uint64_t(n) > tongMau_ - ra_) n = int(tongMau_ - ra_);
      std::memcpy(ra + size_t(xong) * goc_.kenh, pcm_ + size_t(pcmO_) * goc_.kenh, size_t(n) * goc_.kenh * 2);
      pcmO_ += n;
      xong += n;
      ra_ += uint32_t(n);
    }
    return xong;
  }

  bool nhay(uint32_t ms) override {
    uint64_t dich = uint64_t(ms) * goc_.tan / 1000;
    if (dich >= tongMau_) {  // đứng ở cuối
      ra_ = tongMau_;
      pcmO_ = pcmN_ = 0;
      viTri_ = cuoi_;
      khung_ = tongKhung_;
      return true;
    }
    const uint64_t tho = dich + boDau_;
    const uint32_t khDich = uint32_t(tho / goc_.mau);
    // Khung MP3 mượn dữ liệu của vài khung trước (tối đa 511 byte) và chồng mép một khung: giải mã mồi rồi bỏ.
    const uint32_t ruot = tbByte() > uint32_t(phuKhung(goc_)) + 10 ? tbByte() - uint32_t(phuKhung(goc_)) - 6 : 4;
    uint32_t moi = 511 / ruot + 3;
    if (moi > 60) moi = 60;
    const uint32_t bat = khDich > moi ? khDich - moi : 0;
    if (!denKhung(bat)) return false;
    mp3dec_init(dec_);
    pcmO_ = pcmN_ = 0;
    hetTep_ = false;
    while (khung_ < khDich) if (!khungKe()) break;
    pcmO_ = pcmN_ = 0;
    ra_ = dich;
    if (khungKe()) {
      const uint64_t bo = tho - uint64_t(khung_ - 1) * goc_.mau;
      pcmO_ = bo < uint64_t(pcmN_) ? int(bo) : pcmN_;
    }
    return true;
  }

 private:
  enum class Kieu : uint8_t { CHUA, DEU, BANG, VBRI, UOC };  // cách tìm chỗ: đều, bảng Xing, bảng VBRI, ước trung bình

  // n byte liền nhau tại o (n <= DEM - 512); nullptr khi không đủ.
  const uint8_t* lay(uint32_t o, uint32_t n, uint32_t doc = DEM) {
    if (o > cuoi_ || n > cuoi_ - o) return nullptr;
    if (o < demO_ || o + n > demO_ + demN_) {
      demO_ = o & ~511u;
      uint32_t c = doc < DEM ? doc : DEM;
      if (c < o - demO_ + n) c = o - demO_ + n;
      if (c > cuoi_ - demO_) c = cuoi_ - demO_;
      demN_ = ng_.doc(demO_, dem_, c);
      if (demN_ > c) demN_ = 0;
      if (o + n > demO_ + demN_) { demN_ = 0; return nullptr; }
    }
    return dem_ + (o - demO_);
  }

  // Bỏ ID3v1 và APEv2 ở cuối.
  void boDuoi(uint32_t dau) {
    uint8_t h[32];
    if (cuoi_ >= dau + 128 && ng_.doc(cuoi_ - 128, h, 3) == 3 && std::memcmp(h, "TAG", 3) == 0) cuoi_ -= 128;
    if (cuoi_ >= dau + 32 && ng_.doc(cuoi_ - 32, h, 32) == 32 && std::memcmp(h, "APETAGEX", 8) == 0) {
      const uint32_t n = le32(h + 12), dauApe = (h[23] & 0x80) ? 32 : 0;
      if (n >= 32 && n < cuoi_ - dau && dauApe < cuoi_ - dau - n) cuoi_ -= n + dauApe;
    }
  }

  // Khung hợp lệ đầu tiên từ `o`. Phải thấy khung kế cùng dòng (moi: hai khung kế), hoặc khung nằm sát cuối tệp.
  bool timKhung(uint32_t o, uint32_t tamDo, Khung& k, uint32_t& cho, bool moi, uint32_t doc = DEM) {
    const uint32_t het = tamDo < cuoi_ - (o < cuoi_ ? o : cuoi_) ? o + tamDo : cuoi_;
    while (o + 4 <= het) {
      const uint32_t c = het - o < 1024 ? het - o : 1024;
      const uint8_t* p = lay(o, c, doc);
      if (!p) return false;
      uint32_t i = 0;
      Khung a;
      for (; i + 4 <= c; ++i) {
        if (p[i] != 0xFF) {
          const void* q = std::memchr(p + i, 0xFF, c - 3 - i);
          if (!q) { i = c - 3; break; }
          i = uint32_t(static_cast<const uint8_t*>(q) - p);
        }
        if (giaiDau(p + i, a) && (moi || cungDong(a, goc_))) break;
      }
      if (i + 4 > c) { o += c - 3; continue; }
      const uint32_t tai = o + i;
      uint32_t ke = tai + a.byte;
      bool duoc = ke <= cuoi_;
      for (int j = 0; duoc && j < (moi ? 2 : 1) && ke + 4 <= cuoi_; ++j) {
        const uint8_t* h = lay(ke, 4, doc);
        Khung b;
        duoc = h && giaiDau(h, b) && cungDong(a, b);
        ke += b.byte;
      }
      if (duoc) { k = a; cho = tai; return true; }
      o = tai + 1;
    }
    return false;
  }

  void docXing(uint32_t o) {
    const uint32_t c = goc_.byte;
    const uint8_t* p = lay(o, c);
    if (!p) return;
    for (uint32_t them = 0; them <= 2; them += 2) {
      uint32_t x = 4 + them + uint32_t(phuKhung(goc_));
      if (x + 8 > c || (std::memcmp(p + x, "Xing", 4) != 0 && std::memcmp(p + x, "Info", 4) != 0)) continue;
      const bool deu = p[x] == 'I';
      const uint32_t co = be32(p + x + 4);
      x += 8;
      uint32_t nKhung = 0, nByte = 0;
      if ((co & 1) && x + 4 <= c) { nKhung = be32(p + x); x += 4; }
      if ((co & 2) && x + 4 <= c) { nByte = be32(p + x); x += 4; }
      bool coBang = false;
      if ((co & 4) && x + 100 <= c) {
        std::memcpy(toc_, p + x, 100);
        coBang = true;
        for (int i = 1; i < 100; ++i) if (toc_[i] < toc_[i - 1]) coBang = false;
        x += 100;
      }
      if (co & 8) x += 4;
      const bool lame = x + 24 <= c && (std::memcmp(p + x, "LAME", 4) == 0 || std::memcmp(p + x, "Lav", 3) == 0);
      const uint32_t that = cuoi_ - o;
      dau_ = o + goc_.byte;  // khung này không có tiếng
      // Bảng nói nhiều khung hơn sức chứa của tệp là bảng hỏng.
      const uint32_t khungMin = goc_.ban == 3 ? 72 : 24;
      if (nKhung && nKhung <= that / khungMin + 1 && (!nByte || (nByte > goc_.byte))) {
        const bool cut = nByte > that + that / 64 + 4096;
        tongKhung_ = cut ? uint32_t(uint64_t(nKhung) * that / nByte) : nKhung;
        if (lame && !cut) {
          const uint32_t v = be24(p + x + 21), d = v >> 12, s = v & 0xFFF;
          if (uint64_t(tongKhung_) * goc_.mau > uint64_t(d) + s + 1152) {
            boDau_ = d + 529;
            boCuoi_ = s > 529 ? s - 529 : 0;
            chanCuoi_ = true;
          }
        }
      }
      if (deu) {
        // Khung bảng thường được ghi ở tốc độ bit cao hơn cho đủ chỗ: lấy tốc độ của khung có tiếng đầu tiên.
        Khung a;
        const uint8_t* h = lay(dau_, 4);
        if (h && giaiDau(h, a) && cungDong(a, goc_)) goc_ = a;
        kieu_ = Kieu::DEU;
        datDeu();
        return;
      }
      if (tongKhung_) {
        byteXing_ = nByte ? nByte : that;
        tbTu_ = that; tbMau_ = tongKhung_;
        kieu_ = coBang ? Kieu::BANG : Kieu::UOC;
      }
      return;
    }
    if (c >= 36 + 26 && std::memcmp(p + 36, "VBRI", 4) == 0) {
      const uint8_t* v = p + 36;
      const uint32_t nByte = be32(v + 10), nKhung = be32(v + 14), n = be16(v + 18), hs = be16(v + 20), cm = be16(v + 22), kb = be16(v + 24);
      dau_ = o + goc_.byte;
      const uint32_t that = cuoi_ - o;
      if (nKhung && nKhung <= that / 24 + 1) {
        tongKhung_ = nByte > that + that / 64 + 4096 ? uint32_t(uint64_t(nKhung) * that / nByte) : nKhung;
        tbTu_ = that; tbMau_ = tongKhung_;
        kieu_ = Kieu::UOC;
        if (n && hs && kb && cm >= 1 && cm <= 4 && 62 + n * cm <= c) {
          vbriO_ = o + 62; vbriN_ = n; vbriHs_ = hs; vbriCm_ = uint8_t(cm); vbriKh_ = kb;
          kieu_ = Kieu::VBRI;
        }
      }
    }
  }

  void datDeu() { tbTu_ = goc_.nen(); tbMau_ = goc_.tan; }

  // Không có bảng: xem 48 khung đầu và 12 chỗ rải đều để biết tệp đều hay thay đổi tốc độ bit.
  void doKieu() {
    uint64_t tong = 0;
    uint32_t dem = 0, don = 0;
    bool deu = true;
    Khung k;
    uint32_t o = dau_;
    for (int i = 0; i < 48; ++i) {
      const uint8_t* h = lay(o, 4);
      if (!h || !giaiDau(h, k) || !cungDong(k, goc_)) break;
      deu = deu && k.kbps == goc_.kbps;
      don += (h[2] >> 1) & 1;
      tong += k.byte; ++dem; o += k.byte;
    }
    const uint32_t dai = cuoi_ - dau_;
    if (dai > 65536) {
      for (uint32_t i = 1; i <= 12; ++i) {
        uint32_t q;
        if (!timKhung(dau_ + uint32_t(uint64_t(dai) * i / 13), 8192, k, q, false, 4096)) continue;
        for (int j = 0; j < 8; ++j) {
          deu = deu && k.kbps == goc_.kbps;
          tong += k.byte; ++dem; q += k.byte;
          const uint8_t* h = lay(q, 4, 4096);
          if (!h || !giaiDau(h, k) || !cungDong(k, goc_)) break;
        }
      }
    }
    if (deu || !dem) {
      kieu_ = Kieu::DEU;
      datDeu();
      // Có bộ mã hoá không bao giờ độn khung: khi đó cỡ khung là số nguyên.
      if (dem >= 40 && don == 0 && goc_.nen() % goc_.tan) { tbTu_ = goc_.nen() / goc_.tan; tbMau_ = 1; }
    } else {
      kieu_ = Kieu::UOC;
      tbTu_ = tong; tbMau_ = dem;
    }
  }

  uint32_t tbByte() const { const uint64_t b = tbTu_ / tbMau_; return b < 24 ? 24 : b > 1441 ? 1441 : uint32_t(b); }

  void veDau() {
    khung_ = 0;
    viTri_ = dau_;
    pcmO_ = pcmN_ = 0;
    ra_ = 0;
    chiGoc_ = 0; chiN_ = 0; chiBuoc_ = 32;
    hetTep_ = false;
    mp3dec_init(dec_);
    boTruoc_ = boDau_;
  }

  // Ghi mốc khi đi tới khung kế tiếp của bảng chỉ chỗ.
  void ghiMoc() {
    if (khung_ != chiGoc_ + chiN_ * chiBuoc_) return;
    if (chiN_ == CHI_MAX) {
      for (uint32_t i = 0; i < CHI_MAX / 2; ++i) chi_[i] = chi_[2 * i];
      chiN_ = CHI_MAX / 2;
      chiBuoc_ *= 2;
      if (khung_ != chiGoc_ + chiN_ * chiBuoc_) return;
    }
    chi_[chiN_++] = viTri_;
  }

  // Đứng đúng đầu khung khung_ (dò lại nếu gặp rác). false = hết tệp.
  bool toiDauKhung(Khung& k) {
    const uint8_t* h = lay(viTri_, 4);
    if (h && giaiDau(h, k) && cungDong(k, goc_) && k.byte <= cuoi_ - viTri_) { ghiMoc(); return true; }
    uint32_t o;
    if (viTri_ >= cuoi_ || !timKhung(viTri_, DO_GIUA, k, o, false)) return false;
    viTri_ = o;
    ghiMoc();
    return true;
  }

  // Giải mã khung kế vào pcm_.
  bool khungKe() {
    for (;;) {
      Khung k;
      if (!toiDauKhung(k)) return false;
      const uint8_t* p = lay(viTri_, k.byte);
      if (!p) return false;
      mp3dec_frame_info_t tin;
      std::memset(&tin, 0, sizeof tin);
      const int n = mp3dec_decode_frame_ngoai(dec_, p, k.byte, pcm_, &tin, nhap_);
      viTri_ += k.byte;
      ++khung_;
      pcmN_ = goc_.mau;
      pcmO_ = 0;
      if (n != goc_.mau || tin.channels != k.kenh) {
        std::memset(pcm_, 0, size_t(goc_.mau) * goc_.kenh * 2);  // khung hỏng: im lặng, giữ đúng nhịp thời gian
      } else if (k.kenh == 1 && goc_.kenh == 2) {
        for (int i = n - 1; i >= 0; --i) pcm_[2 * i] = pcm_[2 * i + 1] = pcm_[i];
      } else if (k.kenh == 2 && goc_.kenh == 1) {
        for (int i = 0; i < n; ++i) pcm_[i] = int16_t((pcm_[2 * i] + pcm_[2 * i + 1]) / 2);
      }
      if (boTruoc_ >= uint32_t(pcmN_)) { boTruoc_ -= uint32_t(pcmN_); continue; }  // phần độn đầu của bộ mã hoá
      pcmO_ = int(boTruoc_);
      boTruoc_ = 0;
      return true;
    }
  }

  // Tới đầu khung số `k` mà không giải mã.
  bool denKhung(uint32_t k) {
    boTruoc_ = 0;
    if (kieu_ == Kieu::DEU && k) {
      const uint32_t uoc = uint32_t(uint64_t(k) * tbTu_ / tbMau_), nua = tbByte() / 2;
      Khung a;
      uint32_t o;
      if (uoc < cuoi_ - dau_ && timKhung(dau_ + uoc - (uoc > nua ? nua : uoc), DO_GIUA, a, o, false)) {
        khung_ = uint32_t((uint64_t(o - dau_) * tbMau_ + tbTu_ / 2) / tbTu_);
        viTri_ = o;
        chiGoc_ = khung_; chiN_ = 0; chiBuoc_ = 32;
        return true;
      }
      return false;
    }
    if (k < chiGoc_ && k > GAN) { if (!uocKhung(k)) return false; }
    else if (k < chiGoc_ || k == 0) { khung_ = 0; viTri_ = dau_; if (chiGoc_) { chiGoc_ = 0; chiN_ = 0; chiBuoc_ = 32; } }
    else if (chiN_) {
      uint32_t i = (k - chiGoc_) / chiBuoc_;
      if (i >= chiN_) i = chiN_ - 1;
      const uint32_t moc = chiGoc_ + i * chiBuoc_;
      if (k - moc > GAN + chiBuoc_) { if (!uocKhung(k)) return false; }
      else { khung_ = moc; viTri_ = chi_[i]; }
    } else if (k > GAN) { if (!uocKhung(k)) return false; }
    else { khung_ = 0; viTri_ = dau_; }
    Khung a;
    while (khung_ < k && toiDauKhung(a)) { viTri_ += a.byte; ++khung_; }
    return true;
  }

  // Tệp tốc độ bit thay đổi, chỗ chưa đi qua: ước theo bảng của tệp hoặc theo trung bình.
  bool uocKhung(uint32_t k) {
    const uint32_t that = cuoi_ - xingO_;
    uint64_t o = 0;
    if (kieu_ == Kieu::BANG) {
      const double pt = 100.0 * k / tongKhung_;
      int i = int(pt);
      if (i > 99) i = 99;
      const double a = toc_[i], b = i < 99 ? toc_[i + 1] : 256.0;
      o = uint64_t((a + (b - a) * (pt - i)) / 256.0 * byteXing_);
    } else if (kieu_ == Kieu::VBRI) {
      uint32_t i = k / vbriKh_;
      if (i > vbriN_) i = vbriN_;
      const uint8_t* p = lay(vbriO_, vbriN_ * vbriCm_);
      if (!p) return false;
      for (uint32_t j = 0; j < i; ++j) {
        uint32_t v = 0;
        for (int t = 0; t < vbriCm_; ++t) v = v << 8 | p[j * vbriCm_ + uint32_t(t)];
        o += uint64_t(v) * vbriHs_;
      }
      k = i * vbriKh_;
    } else {
      o = uint64_t(k) * tbTu_ / tbMau_;
    }
    if (o >= that) o = that - 1;
    Khung a;
    uint32_t t;
    uint32_t tu = xingO_ + uint32_t(o);
    if (tu < dau_) tu = dau_;
    if (!timKhung(tu, DO_GIUA, a, t, false)) return false;
    khung_ = k;
    viTri_ = t;
    chiGoc_ = k; chiN_ = 0; chiBuoc_ = 32;
    return true;
  }

  static constexpr uint32_t GAN = 3000;  // gần chừng này khung (khoảng 78 giây) thì đi từng khung cho đúng tuyệt đối

  Nguon& ng_;
  Khoi bo_;
  mp3dec_t* dec_ = nullptr;
  uint8_t* nhap_ = nullptr;
  uint8_t* dem_ = nullptr;
  uint32_t* chi_ = nullptr;
  int16_t* pcm_ = nullptr;
  uint32_t demO_ = 0, demN_ = 0;
  Khung goc_;
  Kieu kieu_ = Kieu::CHUA;
  uint32_t dau_ = 0, cuoi_ = 0, xingO_ = 0;  // khung tiếng đầu, hết phần tiếng, khung mang bảng
  uint32_t tongKhung_ = 0, byteXing_ = 0;
  uint64_t tbTu_ = 1, tbMau_ = 1;  // cỡ khung trung bình = tbTu_ / tbMau_
  uint64_t tongMau_ = 0, ra_ = 0;
  uint32_t boDau_ = 0, boCuoi_ = 0, boTruoc_ = 0;
  bool chanCuoi_ = false, hetTep_ = false;
  uint32_t khung_ = 0, viTri_ = 0;  // khung kế và chỗ của nó
  int pcmO_ = 0, pcmN_ = 0;
  uint32_t chiGoc_ = 0, chiN_ = 0, chiBuoc_ = 32;
  uint32_t vbriO_ = 0, vbriN_ = 0, vbriHs_ = 0, vbriKh_ = 1;
  uint8_t vbriCm_ = 0;
  uint8_t toc_[100] = {};
};

// ---------------------------------------------------------------- WAV

class Wav final : public NguonPcm {
 public:
  explicit Wav(Nguon* g) : ng_(*g) {}
  bool mo(std::string& loi) {
    const uint32_t co = ng_.co();
    uint8_t h[40];
    if (ng_.doc(0, h, 12) != 12 || std::memcmp(h, "RIFF", 4) != 0 || std::memcmp(h + 8, "WAVE", 4) != 0) { loi = "Không phải tệp WAV"; return false; }
    uint32_t o = 12;
    bool coFmt = false;
    for (int i = 0; i < 64 && o + 8 <= co; ++i) {
      if (ng_.doc(o, h, 8) != 8) break;
      const uint32_t n = le32(h + 4), con = co - o - 8;
      if (std::memcmp(h, "fmt ", 4) == 0 && n >= 16) {
        uint8_t f[40] = {};
        const uint32_t d = n < 40 ? n : 40;
        if (ng_.doc(o + 8, f, d) != d) break;
        uint32_t dang = le16(f);
        if (dang == 0xFFFE && n >= 40) dang = le16(f + 24);
        kenh_ = int(le16(f + 2));
        const uint32_t tan = le32(f + 4);
        if (dang != 1 || le16(f + 14) != 16) { loi = "Chỉ đọc được WAV PCM 16 bit"; return false; }
        if (kenh_ < 1 || kenh_ > 2 || tan < 4000 || tan > 192000) { loi = "WAV có số kênh hoặc tần số lạ"; return false; }
        tan_ = int(tan);
        coFmt = true;
      } else if (std::memcmp(h, "data", 4) == 0) {
        if (!coFmt) break;
        dau_ = o + 8;
        tong_ = (n == 0 || n > con ? con : n) / (uint32_t(kenh_) * 2);  // ghi dở thì độ dài là 0 hoặc quá lớn
        if (!tong_) { loi = "WAV không có tiếng"; return false; }
        return true;
      }
      if (n > con || n == 0xFFFFFFFFu) break;
      o += 8 + n + (n & 1);
    }
    loi = "Tệp WAV hỏng";
    return false;
  }
  int tanSo() override { return tan_; }
  int kenh() override { return kenh_; }
  int doc(int16_t* ra, int soKhung) override {
    if (soKhung <= 0) return 0;
    const uint32_t kh = uint32_t(kenh_) * 2, n = uint32_t(soKhung) < tong_ - o_ ? uint32_t(soKhung) : tong_ - o_;
    if (!n) return 0;
    uint32_t d = ng_.doc(dau_ + o_ * kh, ra, n * kh) / kh;  // chip và máy tính đều little-endian
    if (d > n) d = 0;
    o_ += d;
    return int(d);
  }
  bool nhay(uint32_t ms) override {
    const uint64_t t = uint64_t(ms) * uint32_t(tan_) / 1000;
    o_ = t < tong_ ? uint32_t(t) : tong_;
    return true;
  }
  uint32_t dai() override { return uint32_t(uint64_t(tong_) * 1000 / uint32_t(tan_)); }
  uint32_t cho() override { return uint32_t(uint64_t(o_) * 1000 / uint32_t(tan_)); }

 private:
  Nguon& ng_;
  int tan_ = 0, kenh_ = 0;
  uint32_t dau_ = 0, tong_ = 0, o_ = 0;
};

// ---------------------------------------------------------------- thẻ ID3

void them(std::string& s, uint32_t c) {
  if (c < 0x20 && c != 0) c = ' ';
  if (c < 0x80) { s += char(c); return; }
  if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
  if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); return; }
  if (c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); return; }
  s += char(0xF0 | (c >> 18 & 7)); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63));
}

// Một ký tự UTF-8 tại i; trả số byte, 0 khi sai.
int maUtf8(const uint8_t* p, size_t n, size_t i, uint32_t& c) {
  const uint8_t a = p[i];
  if (a < 0x80) { c = a; return 1; }
  const int k = (a & 0xE0) == 0xC0 ? 2 : (a & 0xF0) == 0xE0 ? 3 : (a & 0xF8) == 0xF0 ? 4 : 0;
  if (!k || i + size_t(k) > n) return 0;
  c = a & (0x7Fu >> k);
  for (int j = 1; j < k; ++j) {
    if ((p[i + size_t(j)] & 0xC0) != 0x80) return 0;
    c = c << 6 | (p[i + size_t(j)] & 0x3F);
  }
  if (c < (k == 2 ? 0x80u : k == 3 ? 0x800u : 0x10000u) || c > 0x10FFFF) return 0;
  return k;
}

// Chữ của thẻ theo mã ID3 (0 Latin-1, 1 UTF-16 có BOM, 2 UTF-16BE, 3 UTF-8) sang UTF-8.
std::string sangUtf8(int ma, const uint8_t* p, size_t n) {
  std::string s;
  uint32_t c;
  if (ma == 0 || ma == 3) {
    // Nhiều phần mềm ghi UTF-8 mà khai Latin-1: cả chuỗi đúng UTF-8 thì đọc theo UTF-8.
    bool u = true;
    for (size_t i = 0; i < n && u;) { const int k = maUtf8(p, n, i, c); u = k > 0 || (ma == 3 && i + 4 > n); i += k > 0 ? size_t(k) : n; }
    for (size_t i = 0; i < n;) {
      int k = u || ma == 3 ? maUtf8(p, n, i, c) : 0;
      if (!k) { if (ma == 3) { ++i; continue; } c = p[i]; k = 1; }
      them(s, c);
      i += size_t(k);
    }
  } else {
    bool be = ma == 2;
    for (size_t i = 0; i + 1 < n; i += 2) {
      c = be ? be16(p + i) : le16(p + i);
      if (c == 0xFFFE) { be = !be; continue; }
      if (c == 0xFEFF) continue;
      if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) {
        const uint32_t d = be ? be16(p + i + 2) : le16(p + i + 2);
        if (d >= 0xDC00 && d < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); i += 2; }
      }
      them(s, c);
    }
  }
  // Bỏ NUL và khoảng trắng ở cuối; NUL ở giữa ngăn các giá trị (ID3v2.4).
  while (!s.empty() && (s.back() == 0 || s.back() == ' ')) s.pop_back();
  std::string r;
  size_t dau = 0;
  while (dau < s.size() && (s[dau] == ' ' || s[dau] == 0)) ++dau;
  for (size_t i = dau; i < s.size(); ++i) {
    if (s[i]) r += s[i];
    else if (!r.empty() && r.back() != ' ') r += ", ";
  }
  return r;
}

// Đọc tuần tự trong thẻ, gỡ byte chèn (unsynchronisation) khi cần.
struct DocThe {
  Nguon& g;
  uint32_t o, het;
  bool go = false;
  uint8_t truoc = 0;
  uint8_t dem[256];
  uint32_t dO = 0, dN = 0;
  DocThe(Nguon& n, uint32_t dau, uint32_t cuoi) : g(n), o(dau), het(cuoi) {}
  int tho() {
    if (o >= het) return -1;
    if (o < dO || o >= dO + dN) {
      dO = o;
      dN = g.doc(o, dem, het - o < sizeof dem ? het - o : uint32_t(sizeof dem));
      if (!dN || dN > sizeof dem) { dN = 0; het = o; return -1; }
    }
    return dem[o++ - dO];
  }
  int mot() {
    int c = tho();
    if (go && truoc == 0xFF && c == 0) c = tho();
    truoc = c < 0 ? 0 : uint8_t(c);
    return c;
  }
  uint32_t doc(uint8_t* ra, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
      const int c = mot();
      if (c < 0) return i;
      ra[i] = uint8_t(c);
    }
    return n;
  }
  void bo(uint32_t n) {
    if (!go) { o = n < het - o ? o + n : het; truoc = 0; return; }
    while (n-- && mot() >= 0) {}
  }
};

bool laMaKhung(const uint8_t* p, int n) {
  for (int i = 0; i < n; ++i) if (!((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= '0' && p[i] <= '9'))) return false;
  return true;
}

void docId3v2(Nguon& ng, std::string* ra[3]) {
  uint8_t h[10];
  if (ng.doc(0, h, 10) != 10 || std::memcmp(h, "ID3", 3) != 0 || h[3] < 2 || h[3] > 4) return;
  const int ban = h[3];
  const uint32_t co = ng.co(), n = bay(h + 6);
  DocThe d(ng, 10, n < co - 10 ? 10 + n : co);
  const bool goThe = h[5] & 0x80;  // 2.2 và 2.3: cả thẻ bị chèn byte; 2.4: từng khung
  d.go = goThe && ban < 4;
  if (ban == 2 && (h[5] & 0x40)) return;  // thẻ nén, chưa ai dùng
  if (ban >= 3 && (h[5] & 0x40)) {
    uint8_t e[4];
    if (d.doc(e, 4) != 4) return;
    const uint32_t x = ban == 4 ? bay(e) : be32(e);
    d.bo(ban == 4 ? (x > 4 ? x - 4 : 0) : x);
  }
  static const char* const MA3[3] = {"TIT2", "TPE1", "TALB"};
  static const char* const MA2[3] = {"TT2", "TP1", "TAL"};
  const int nMa = ban == 2 ? 3 : 4;
  for (int lan = 0; lan < 512 && d.o < d.het; ++lan) {
    if (!ra[0]->empty() && !ra[1]->empty() && !ra[2]->empty()) return;
    uint32_t dai = 0;
    uint32_t cohieu = 0;
    if (d.doc(h, ban == 2 ? 6 : 10) != (ban == 2 ? 6u : 10u) || !laMaKhung(h, nMa)) return;  // vùng độn
    if (ban == 2) dai = be24(h + 3);
    else {
      dai = be32(h + 4);
      cohieu = be16(h + 8);
      if (ban == 4 && !(dai & 0x80808080u)) {
        // iTunes cũ ghi cỡ thường thay cho cỡ 7 bit: nhìn chỗ khung kế mà biết.
        const uint32_t b7 = bay(h + 4);
        uint8_t k[4];
        const bool dung7 = d.o + uint64_t(b7) + 4 > d.het || (ng.doc(d.o + b7, k, 4) == 4 && (laMaKhung(k, 4) || !k[0]));
        const bool thuong = !dung7 && d.o + uint64_t(dai) + 4 <= d.het && ng.doc(d.o + dai, k, 4) == 4 && laMaKhung(k, 4);
        if (!thuong) dai = b7;
      }
    }
    if (dai > d.het - d.o) return;
    int muc = -1;
    for (int i = 0; i < 3; ++i) if (std::memcmp(h, ban == 2 ? MA2[i] : MA3[i], size_t(nMa)) == 0) muc = i;
    const bool nen = ban == 3 ? (cohieu & 0xC0) : (cohieu & 0x0C);
    if (muc < 0 || nen || dai < 2 || !ra[muc]->empty()) { d.bo(dai); continue; }
    uint8_t b[1024];
    const uint32_t dauKh = d.o;
    uint32_t lay = dai < sizeof b ? dai : uint32_t(sizeof b);
    if (ban == 4) {
      d.go = false;
      if (cohieu & 0x01) { if (d.doc(b, 4) != 4 || dai < 6) return; lay = dai - 4 < sizeof b ? dai - 4 : uint32_t(sizeof b); }
      const uint32_t daiKh = lay;
      d.go = (cohieu & 0x02) || goThe;
      const uint32_t hetCu = d.het;
      d.het = d.o + daiKh;
      lay = d.doc(b, lay);
      d.het = hetCu;
      d.go = false;
      d.truoc = 0;
      d.o = dauKh + dai;
    } else {
      if (d.doc(b, lay) != lay) return;
      d.bo(dai - lay);
    }
    if (lay >= 2 && b[0] <= 3) *ra[muc] = sangUtf8(b[0], b + 1, lay - 1);
  }
}

}  // namespace

std::unique_ptr<NguonPcm> moMp3(Nguon* ng, std::string& loi) {
  if (!ng) { loi = "Không mở được tệp"; return nullptr; }
  std::unique_ptr<Mp3> m(new (std::nothrow) Mp3(ng));
  if (!m) { loi = "Thiếu bộ nhớ"; return nullptr; }
  if (!m->mo(loi)) return nullptr;
  return m;
}

std::unique_ptr<NguonPcm> moWav(Nguon* ng, std::string& loi) {
  if (!ng) { loi = "Không mở được tệp"; return nullptr; }
  std::unique_ptr<Wav> w(new (std::nothrow) Wav(ng));
  if (!w) { loi = "Thiếu bộ nhớ"; return nullptr; }
  if (!w->mo(loi)) return nullptr;
  return w;
}

std::unique_ptr<NguonPcm> moNhac(Nguon* ng, std::string& loi) {
  uint8_t h[4] = {};
  if (ng && ng->doc(0, h, 4) == 4 && std::memcmp(h, "RIFF", 4) == 0) return moWav(ng, loi);
  return moMp3(ng, loi);
}

bool docTheMp3(Nguon& ng, std::string& ten, std::string& tacGia, std::string& album) {
  ten.clear(); tacGia.clear(); album.clear();
  std::string* ra[3] = {&ten, &tacGia, &album};
  docId3v2(ng, ra);
  uint8_t t[128];
  const uint32_t co = ng.co();
  if ((ten.empty() || tacGia.empty() || album.empty()) && co >= 128 && ng.doc(co - 128, t, 128) == 128 && std::memcmp(t, "TAG", 3) == 0) {
    for (int i = 0; i < 3; ++i) {
      if (!ra[i]->empty()) continue;
      const uint8_t* p = t + 3 + 30 * i;
      size_t n = 0;
      while (n < 30 && p[n]) ++n;
      *ra[i] = sangUtf8(0, p, n);
    }
  }
  return !ten.empty() || !tacGia.empty() || !album.empty();
}

}  // namespace kg
