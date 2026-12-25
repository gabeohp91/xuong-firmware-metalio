// Màn chính.
#include <Arduino.h>
#include <HalFrontlight.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_qr.h"
#include "kg_tinthe.h"
#include "kg_truyen.h"

namespace kg {
bool napHinhNen();

std::string dongCho(const Gan& g) {
  if (g.loai == L_CBZ || g.loai == L_PDF) return g.tong ? "Trang " + std::to_string(g.trang + 1) + " / " + std::to_string(g.tong) : "Chưa đọc";
  return g.tong ? "Đọc " + std::to_string(std::min<uint32_t>(100, (g.trang + 1) * 100 / g.tong)) + "%" : "Chưa đọc";
}

namespace {
struct ManNha : ManHinh {
  uint32_t phut = 0;
  const char* ten() override { return "nha"; }
  Day kieu() override { return cd.giay ? NHANH : XAM; }
  void vao() override { mang::coTroiMoi(); phut = bayGio(); layONha(); }
  void nhip() override { const uint32_t p = bayGio(); if (mang::coTroiMoi() || p != phut) { phut = p; layONha(); veLai(kieu()); } }
  bool phim(Phim p, bool giu) override { if (p == Phim::SAU) { chayMuc("doctiep"); return true; } if (p == Phim::TRUOC) { moDoc(); return true; } return false; }
  bool vuot(int h) override { if (h == 0) moDoc(); else if (h == 2) moMenuPhim(); else if (h == 3) moNhanh(); return true; }
  void ve() override {
    const Ngay n = homNay();
    if (cd.giay) to({0, 0, RONG, CAO}, TRANG); else veNen();
    const int mau = cd.giay ? DEN : mauNen(); tt(nullptr, false, mau);
    if (n.co) {
      chu(40, 84, gioChu(), KieuNet{SS3, 250}, mau, GIUA, 604, 250);
      nut({40, 84, 604, 250}, [] { moCho(false); });
    } else {  // chip đồng hồ mất điện nên mất giờ
      hinh("hen", 292, 104, 100, mau);
      chu(40, 210, "Đặt giờ", K64, mau, GIUA, 604, 66);
      chu(40, 278, mang::daLuu().empty() ? "Lấy từ Wi-Fi hoặc gõ tay" : "Đang tự lấy giờ qua Wi-Fi, hoặc bấm để gõ", K30, mau, GIUA, 604, 40);
      nut({40, 84, 604, 250}, [] { moNgayGio(); });
    }

    const O a{40, 362, 294, 252}, b{350, 362, 294, 252};
    kinh(a, 36, cd.giay); kinh(b, 36, cd.giay);
    using mang::troi;
    if (troi.co) {
      hinh(mang::hinhTroi(troi.ma), a.x + 24, a.y + 18, 112, DEN, 1.7f);
      chu(a.x, a.y + 18, std::to_string(troi.nhiet) + "°", KieuNet{SS3, 112}, DEN, PHAI, a.w - 24, 112);
      chu(a.x + 26, a.y + 150, catVua(troi.noi, K34B, 242), K34B, DEN, TRAI, 0, 42);
      std::string d = mang::chuTroi(troi.ma);
      const int j = soNgay(n.d, n.m, n.y);
      for (const auto& q : troi.ngay) if (q.j == j) d += ", " + std::to_string(q.thap) + " – " + std::to_string(q.cao) + "°";
      chu(a.x + 26, a.y + 192, catVua(d, K30, 250), K30, DEN, TRAI, 0, 36);
    } else {
      hinh("maynang", a.x + 91, a.y + 24, 112, DEN, 1.7f);
      chu(a.x, a.y + 146, "Thời tiết", K34B, DEN, GIUA, a.w, 42);
      chu(a.x, a.y + 188, "Bấm để lấy", K30, DEN, GIUA, a.w, 36);
    }
    nut(a, [] { moThoiTiet(); });

    tron({b.x, b.y, b.w, 64}, 34, DEN, 0, DEN, 3);
    chu(b.x, b.y, n.co ? thuTen(n.thu) : "Lịch", K34B, TRANG, GIUA, b.w, 62);
    if (n.co) {
      int ad, am; amLich(n.d, n.m, n.y, ad, am);
      chu(b.x, b.y + 66, std::to_string(n.d), KieuNet{SS7, 124}, DEN, GIUA, b.w, 120);
      chu(b.x, b.y + 192, "Tháng " + std::to_string(n.m) + ", âm " + std::to_string(ad) + "/" + std::to_string(am), K30, DEN, GIUA, b.w, 36);
    } else { hinh("lich", b.x + 101, b.y + 80, 92); chu(b.x, b.y + 192, "Nối Wi-Fi để lấy ngày", K30, DEN, GIUA, b.w, 36); }
    nut(b, [] { moLich(); });

    veONha();
    kinh({24, CAO - 22 - 202, 636, 202}, 48, cd.giay);
    const int y = CAO - 22 - 202 + 23;
    ap(24 + 79, y, 112, "sach", "Đọc", [] { moDoc(); }, true);
    ap(24 + 79 + 159, y, 112, "nghe", "Nghe", [] { moNgheMan(); }, true);
    ap(24 + 79 + 318, y, 112, "congcu", "Công cụ", [] { moCongCu(); }, true);
    ap(24 + 79 + 477, y, 112, "caidat", "Cài đặt", [] { moCaiDat(); }, true);
  }
};

}  // namespace
void moNha() { mo(new ManNha); }
void veNhaThu() { ManNha m; boCat(); m.ve(); xoaNut(); }  // vẽ vào khung để thu nhỏ, không đẩy ra màn

}  // namespace kg
