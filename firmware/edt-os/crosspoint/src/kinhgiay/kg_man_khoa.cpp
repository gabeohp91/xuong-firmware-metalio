// Khoá truyện: chọn thư mục hay tệp để giấu sau mã PIN. Danh sách và phần lọc nằm trong kg_the.cpp.
#include <Arduino.h>

#include <algorithm>

#include "kg_app.h"
#include "kg_truyen.h"

namespace kg {
void khoaLai() { if (coKhoa() && dangMoKhoa()) { veNha(); moKhoaTam(false); } }  // đóng hết màn đang mở rồi mới giấu
void quaKhoa(Viec lam) {
  moBangPin("Mở phần đã khoá", [lam] { moKhoaTam(true); if (tren()) tren()->vao(); if (lam) lam(); else veLai(); });
}
void khoaMuc(const std::string& d, Viec xong) {
  const auto lam = [d, xong] {
    moBangPin("Khoá bằng mã PIN", [d, xong] {
      if (!themKhoa(d)) { bao("Không ghi được lên thẻ, chưa khoá"); return; }
      if (cd.anhCho == d || cd.anhCho.compare(0, d.size() + 1, d + "/") == 0) { cd.anhCho.clear(); cd.kieuCho = 0; hoanCaiDat(); }
      if (tren()) tren()->vao();
      if (xong) xong(); else veLai();
    });
  };
  if (biMat("pin").empty()) hoiLai("Đặt mã PIN trước", "Mã này mở cả truyện đã khoá và Thẻ riêng tư. Quên mã thì không mở lại trên máy được, nên nhớ kỹ.", "Đặt mã PIN", lam);
  else lam();
}
namespace {
const char* hinhTep(const std::string& t) { switch (loaiTep(t)) { case L_CBZ: return "khung"; case L_MP3: case L_WAV: return "nghe"; case L_PHIM: return "video"; default: return "chu"; } }
bool docDuoc(const std::string& t) { const Loai l = loaiTep(t); return l == L_CBZ || l == L_EPUB || l == L_PDF || l == L_DOCX || l == L_TXT || l == L_MP3 || l == L_WAV || l == L_PHIM; }
std::string noi_(const std::string& d) { std::string r = "Thẻ nhớ"; for (size_t i = 1; i < d.size();) { size_t e = d.find('/', i); if (e == std::string::npos) e = d.size(); r += " / " + d.substr(i, e - i); i = e + 1; } return r; }

// Đi trong thẻ, chạm tệp là khoá tệp đó, nút dưới khoá cả thư mục đang mở.
struct ManChonKhoa : ManHinh {
  std::string d = "/"; std::vector<MucTM> v; int trang = 0; static constexpr int N = 5;
  const char* ten() override { return "chonkhoa"; }
  int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  std::string du(const std::string& t) const { return (d == "/" ? "" : d) + "/" + t; }
  void vao() override {
    std::vector<MucTM> x; v.clear(); lietKe(d, x);
    for (const auto& m : x) { if (biKhoa(du(m.ten)) || (!m.thuMuc && !docDuoc(m.ten))) continue; const std::string t = boDau(m.ten); if (d == "/" && (t == "thenhanh" || t == "congcu" || t == "phong" || t == "tudien" || t == "fonts")) continue; v.push_back(m); }
    trang = std::min(trang, tong() - 1);
  }
  void toi(const std::string& x) { d = x; trang = 0; vao(); veLai(); }
  void lat(int k) { sangTrang(trang, tong(), k); } bool sang(int k) override { lat(k); return true; }

  void khoa(const std::string& x) { const std::string t = tenCuoi(x); khoaMuc(x, [t] { lui(); bao("Đã khoá " + t); }); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Chọn thứ cần khoá", nullptr, nullptr, [this] { if (d != "/") toi(thuMucCha(d)); else lui(); });
    const std::string tr = tong() > 1 ? std::to_string(trang + 1) + " / " + std::to_string(tong()) : "";
    chu(40, 212, catVua(noi_(d), K30B, tr.empty() ? 604 : 490), K30B, DEN, TRAI, 0, 44); chu(40, 212, tr, K30B, DEN, PHAI, 604, 44);
    if (v.empty()) trong_(460, "thumuc", "Không có gì để khoá", "Chỉ khoá được truyện, tài liệu, bài nghe và phim.");
    for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) {
      const MucTM m = v[trang * N + k]; const std::string x = du(m.ten); const bool da = trongKhoa(x);
      hang(270 + k * 124, 124, m.thuMuc ? "thumuc" : hinhTep(m.ten), m.ten, da ? "Đã khoá" : m.thuMuc ? "Chạm để mở, giữ để khoá" : "Chạm để khoá, " + coVN(m.co), "",
           [this, x, m, da] { if (m.thuMuc) toi(x); else if (da) bao("Mục này khoá rồi"); else khoa(x); }, [this, x, da] { if (da) bao("Mục này khoá rồi"); else khoa(x); }, da ? "khoa" : m.thuMuc ? "toi" : nullptr);
    }
    nutTrang(CAO - 300, trang, tong(), [this](int t) { trang = t; veLai(); });
    if (d != "/") nutTo({40, CAO - 152, 604, 112}, trongKhoa(d) ? "Thư mục này khoá rồi" : "Khoá cả thư mục này", true, [this] { if (trongKhoa(d)) bao("Mục này khoá rồi"); else khoa(d); }, "khoa");
    else chuNhieu(40, CAO - 140, "Mở vào một thư mục để khoá cả thư mục đó.", K30, 604, 38, 2, GIUA);
  }
};
struct ManKhoa : ManHinh {
  int trang = 0; static constexpr int N = 5; const char* ten() override { return "khoatruyen"; }
  int tong() const { return std::max(1, (int(dsKhoaTruyen().size()) + N - 1) / N); }
  void vao() override { trang = std::min(trang, tong() - 1); }
  bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Khoá truyện"); const auto v = dsKhoaTruyen();
    if (v.empty()) {
      hinh("khoa", 282, 300, 120, DEN, 1.6f); chu(40, 450, "Chưa khoá gì", K44, DEN, GIUA, 604, 60);
      chuNhieu(70, 524, "Thư mục hay tệp đã khoá biến khỏi mục Đọc, Nghe, tìm kiếm, Đọc tiếp, màn chờ và mục Tệp, tới khi bạn nhập mã PIN. Tắt màn là khoá lại.", K34, 544, 46, 6, GIUA);
    } else if (!dangMoKhoa()) { trong_(420, "khoa", "Đang khoá " + std::to_string(v.size()) + " mục", "Nhập mã PIN để xem và sửa danh sách."); nutTo({40, CAO - 152, 604, 112}, "Nhập mã PIN", true, [] { quaKhoa(nullptr); }, "khoa"); return; }
    else {
      chu(40, 212, "Tắt màn là khoá lại. Chạm một mục để bỏ khoá.", K30, DEN, TRAI, 0, 40);
      for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) {
        const std::string x = v[trang * N + k]; const bool tep = docDuoc(x);
        hang(262 + k * 124, 124, tep ? hinhTep(x) : "thumuc", tenCuoi(x), noi_(thuMucCha(x)), "", [x] { hoiLai("Bỏ khoá mục này?", tenCuoi(x) + " sẽ hiện lại như bình thường, không cần mã PIN.", "Bỏ khoá", [x] { if (boKhoa(x)) { if (tren()) tren()->vao(); bao("Đã bỏ khoá"); } else bao("Không ghi được lên thẻ"); }); }, nullptr, "khoa");
      }
      nutTrang(CAO - 300, trang, tong(), [this](int t) { trang = t; veLai(); });
      nutTo({40, CAO - 152, 294, 112}, "Khoá lại ngay", false, [] { khoaLai(); bao("Đã khoá lại"); }, nullptr, 32); nutTo({350, CAO - 152, 294, 112}, "Khoá thêm", true, [] { mo(new ManChonKhoa); }, "cong"); return;
    }
    chuNhieu(40, 838, "Khoá này chặn người cầm máy. Ai rút thẻ nhớ cắm vào máy tính thì vẫn đọc được tệp.", K30, 604, 40, 3, GIUA);
    nutTo({40, CAO - 152, 604, 112}, "Chọn thứ cần khoá", true, [] { mo(new ManChonKhoa); }, "khoa");
  }
};
}  // namespace
void moKhoaTruyen() { mo(new ManKhoa); }
// Nút ổ khoá ở màn Đọc: chưa khoá gì thì vào chỗ đặt khoá, đang giấu thì hỏi mã, đang mở thì cho khoá lại hoặc sửa.
void bamOKhoa() {
  if (!coKhoa()) { moKhoaTruyen(); return; }
  if (!dangMoKhoa()) { quaKhoa(nullptr); return; }
  std::vector<MucChon> c(2); c[0].ten = "Khoá lại ngay"; c[0].hinh = "khoa"; c[1].ten = "Sửa danh sách khoá"; c[1].hinh = "sua";
  chonMot("Phần đã khoá đang mở", c, -1, [](int i) { if (i) moKhoaTruyen(); else { khoaLai(); bao("Đã khoá lại"); } });
}
}  // namespace kg
