#include "kg_the.h"

#include <ArduinoJson.h>
#include <HalClock.h>
#include <Logging.h>
#include <Preferences.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>

#include "kg_chu.h"
#include "kg_truyen.h"

namespace kg {
const char *TRUYEN = "/Truyen", *TAILIEU = "/TaiLieu", *NGHE = "/Nghe", *THENHANH = "/TheNhanh", *ANH_ = "/Anh", *CAITHEM = "/CaiThem", *PHONG_ = "/CaiThem/Phong",
           *TUDIEN = "/CaiThem/TuDien", *MAY_ = "/.may";
CaiDat cd;
ThuVien tv;
std::vector<Gan> gan;
static std::vector<Gan> ganDu;                     // cả những mục đang giấu; gan là phần được thấy

// ---------------------------------------------------------------- khoá truyện
static const char* TEP_KHOA = "/.may/khoa/truyen.json";
static std::vector<std::string> kh; static bool khDoc = false, khMo = false;
static ThuVien tvAn;                               // phần đang giấu, tách khỏi tv
static void napKhoa() {
  if (khDoc) return;
  std::string s; JsonDocument j; khDoc = true;
  if (docTep(TEP_KHOA, s) && !deserializeJson(j, s)) for (JsonVariant o : j.as<JsonArray>()) { const std::string d = o | ""; if (d.size() > 1 && d[0] == '/') kh.push_back(d); }
}
static bool luuKhoa() { JsonDocument j; JsonArray a = j.to<JsonArray>(); for (const auto& d : kh) a.add(d); std::string s; serializeJson(j, s); Storage.mkdir("/.may/khoa"); return ghiTep(TEP_KHOA, s); }
static bool duoi_(const std::string& d, const std::string& cha) { return d.size() >= cha.size() && !d.compare(0, cha.size(), cha) && (d.size() == cha.size() || d[cha.size()] == '/'); }
bool trongKhoa(const std::string& d) { napKhoa(); return std::any_of(kh.begin(), kh.end(), [&](const std::string& k) { return duoi_(d, k); }); }
bool biKhoa(const std::string& d) { return !khMo && trongKhoa(d); }
bool chuaKhoa(const std::string& d) { napKhoa(); return !khMo && std::any_of(kh.begin(), kh.end(), [&](const std::string& k) { return duoi_(k, d == "/" ? "" : d); }); }
bool coKhoa() { napKhoa(); return !kh.empty(); }
bool dangMoKhoa() { return khMo; }
std::vector<std::string> dsKhoaTruyen() { napKhoa(); return kh; }
static void gopTv() {
  std::vector<Bo>* a[] = {&tv.truyen, &tv.taiLieu, &tv.nghe}; std::vector<Bo>* b[] = {&tvAn.truyen, &tvAn.taiLieu, &tvAn.nghe};
  for (int g = 0; g < 3; ++g) {
    if (b[g]->empty()) continue;
    for (Bo& x : *b[g]) {
      const auto i = std::find_if(a[g]->begin(), a[g]->end(), [&](const Bo& y) { return y.duong == x.duong; });
      if (i == a[g]->end()) { a[g]->push_back(std::move(x)); continue; }
      for (Tep& t : x.tap) i->tap.push_back(std::move(t));
      std::sort(i->tap.begin(), i->tap.end(), [](const Tep& p, const Tep& q) { return xepTuNhien(p.duong, q.duong); });
    }
    b[g]->clear(); std::sort(a[g]->begin(), a[g]->end(), xepBo);
  }
}
static void tachTv() {
  if (khMo || !coKhoa()) return;
  std::vector<Bo>* a[] = {&tv.truyen, &tv.taiLieu, &tv.nghe}; std::vector<Bo>* b[] = {&tvAn.truyen, &tvAn.taiLieu, &tvAn.nghe};
  for (int g = 0; g < 3; ++g) {
    std::vector<Bo> con;
    for (Bo& x : *a[g]) {
      if (biKhoa(x.duong)) { b[g]->push_back(std::move(x)); continue; }
      Bo an{x.ten, x.duong, {}, x.truyen}; std::vector<Tep> hien;
      for (Tep& t : x.tap) (biKhoa(t.duong) ? an.tap : hien).push_back(std::move(t));
      x.tap = std::move(hien);
      if (!an.tap.empty()) b[g]->push_back(std::move(an));
      if (!x.tap.empty()) con.push_back(std::move(x));
    }
    *a[g] = std::move(con);
  }
}
static void locGan() { gan.clear(); for (const Gan& g : ganDu) if (!g.mat && !biKhoa(g.duong)) gan.push_back(g); }
static void locLai() { gopTv(); tachTv(); locGan(); }
void moKhoaTam(bool m) { if (khMo == m) return; khMo = m; locLai(); }
bool themKhoa(const std::string& d) {
  napKhoa(); if (d.size() < 2) return false;
  if (trongKhoa(d)) return true;
  const auto cu = kh; kh.erase(std::remove_if(kh.begin(), kh.end(), [&](const std::string& k) { return duoi_(k, d); }), kh.end()); kh.push_back(d);
  if (!luuKhoa()) { kh = cu; return false; }
  locLai(); return true;
}
bool boKhoa(const std::string& d) {
  napKhoa(); const auto cu = kh; kh.erase(std::remove(kh.begin(), kh.end(), d), kh.end());
  if (!luuKhoa()) { kh = cu; return false; }
  locLai(); return true;
}

namespace {
bool sanMucLuc = false, canLuu = false;
unsigned long lucDoi = 0;
std::map<int, uint32_t> tk;  // ngày Julius -> giây đọc
bool tkDoc = false;

std::string duongMa(const char* nhom, uint32_t ma, const char* duoi) {
  char b[64];
  snprintf(b, sizeof(b), "%s/%s/%02x", MAY_, nhom, unsigned(ma >> 24));
  Storage.mkdir(b);
  snprintf(b, sizeof(b), "%s/%s/%02x/%06x%s", MAY_, nhom, unsigned(ma >> 24), unsigned(ma & 0xFFFFFF), duoi);
  return b;
}
bool coSo(char c) { return c >= '0' && c <= '9'; }
}  // namespace

bool ghiTep(const std::string& d, const std::string& nd) {
  const std::string t = d + ".tam";
  HalFile f;
  if (!Storage.openFileForWrite("KG", t, f)) return false;
  const bool ok = f.write(nd.data(), nd.size()) == nd.size();
  f.close();
  if (!ok) { Storage.remove(t.c_str()); return false; }
  return Storage.replaceFile(t.c_str(), d.c_str());
}
bool docTep(const std::string& d, std::string& nd, size_t toiDa) {
  HalFile f;
  if (!Storage.exists(d.c_str()) || !Storage.openFileForRead("KG", d, f) || f.isDirectory()) return false;
  const size_t n = f.size();
  if (n > toiDa) return false;
  nd.resize(n);
  const bool ok = n == 0 || f.read(&nd[0], n) == int(n);
  f.close();
  return ok;
}

const NoiDe NOI_DE[] = {
    {"Truyen", "/Truyen", "Truyện tranh", "Mỗi bộ một thư mục", "cbz zip", true},
    {"TaiLieu", "/TaiLieu", "Tài liệu, sách chữ", "Chia nhóm bằng thư mục con", "epub pdf docx txt md", true},
    {"Nhac", "/Nghe/Nhac", "Nhạc", "Mỗi album một thư mục", "mp3 wav", true},
    {"SachNoi", "/Nghe/SachNoi", "Sách nói", "Mỗi cuốn một thư mục", "mp3 wav", true},
    {"Phim", "/Nghe/Phim", "Phim", "Đổi bằng Xưởng firmware trước", "avi", true},
    {"Anh", "/Anh", "Ảnh", "Xem trong Tệp", "jpg jpeg png", true},
    {"HinhNen", "/Anh/HinhNen", "Hình nền", "Nền màn chính", "jpg jpeg png", false},
    {"ManCho", "/Anh/ManCho", "Ảnh màn chờ", "Hiện khi máy nghỉ", "jpg jpeg png", false},
    {"TheNhanh", "/TheNhanh", "Thẻ nhanh", "Mã QR, danh thiếp, ảnh", "txt vcf jpg jpeg png", false},
    {"RiengTu", "/TheNhanh/RiengTu", "Thẻ riêng tư", "Khoá bằng mã PIN", "jpg jpeg png", false},
    {"CongCu", "/CaiThem/CongCu", "Công cụ, trò chơi", "Tệp .lua", "lua", false},
    {"Phong", "/CaiThem/Phong", "Phông chữ", "Để đọc sách", "ttf otf", false},
    {"TuDien", "/CaiThem/TuDien", "Từ điển", "Bộ StarDict, gửi đủ các tệp", "ifo idx dz dict syn", false},
    {"Giong", "/.may/giong", "Giọng đọc", "Đọc sách thành tiếng", "vtts vlex", false},
    {"CapNhat", "/.may/capnhat", "Bản cập nhật máy", "Tệp .bin", "bin", false}};
const int SO_NOI_DE = int(sizeof(NOI_DE) / sizeof(NOI_DE[0]));
const NoiDe* noiDe(const std::string& ma) { for (const NoiDe& n : NOI_DE) if (ma == n.ma) return &n; return nullptr; }
bool nhanDuoi(const NoiDe& n, const std::string& ten) {
  const size_t c = ten.rfind('.'); if (c == std::string::npos) return false;
  return (std::string(" ") + n.duoi + " ").find(" " + boDau(ten.substr(c + 1)) + " ") != std::string::npos;
}
const NoiDe* noiChoTep(const std::string& ten, bool coBo) {
  const NoiDe *nhac = noiDe("Nhac"), *sach = noiDe("SachNoi");
  for (const NoiDe& n : NOI_DE) if (nhanDuoi(n, ten)) return &n == nhac && coBo ? sach : &n;   // nhiều bài có tên cuốn: sách nói
  return nullptr;
}
bool laKhoLe(const std::string& tm) { return tm.empty() || tm == "/" || tm == TRUYEN || tm == TAILIEU || tm == NGHE || tm == "/Nghe/Nhac" || tm == "/Nghe/SachNoi" || tm == "/Nghe/Phim"; }
std::string tenNoi(const std::string& duong) {
  static const struct { const char *d, *t; } T[] = {{"/Truyen", "Truyện"}, {"/TaiLieu", "Tài liệu"}, {"/Nghe", "Nghe"}, {"/Nghe/Nhac", "Nhạc"}, {"/Nghe/SachNoi", "Sách nói"}, {"/Nghe/Phim", "Phim"}, {"/Anh", "Ảnh"}, {"/Anh/HinhNen", "Hình nền"}, {"/Anh/ManCho", "Màn chờ"},
      {"/TheNhanh", "Thẻ nhanh"}, {"/TheNhanh/RiengTu", "Riêng tư"}, {"/CaiThem", "Cài thêm"}, {"/CaiThem/CongCu", "Công cụ"}, {"/CaiThem/Phong", "Phông chữ"}, {"/CaiThem/TuDien", "Từ điển"}, {"/.may/giong", "Giọng đọc"}};
  std::string r; if (duong.compare(0, 5, "/.may") == 0) { for (const auto& x : T) if (duong == x.d) return x.t; return "Phần của máy"; }
  for (size_t i = 1; i < duong.size();) {
    size_t e = duong.find('/', i); if (e == std::string::npos) e = duong.size();
    std::string t = duong.substr(i, e - i); const std::string d = duong.substr(0, e); for (const auto& x : T) if (d == x.d) t = x.t;
    r += (r.empty() ? "" : " / ") + t; i = e + 1;
  }
  return r;
}
// Tới bản 1.6, công cụ, phông và từ điển nằm ở gốc thẻ. Chuyển vào CaiThem một lần; chép nhầm chỗ cũ thì lần mở máy sau lại dọn.
static void donChoCu() {
  static const char* const T[3] = {"/CongCu", "/Phong", "/TuDien"};
  for (const char* cu : T) {
    if (!Storage.exists(cu)) continue;
    const std::string moi = std::string(CAITHEM) + cu; if (!Storage.exists(CAITHEM)) Storage.mkdir(CAITHEM);
    if (!Storage.exists(moi.c_str())) { if (Storage.rename(cu, moi.c_str())) { LOG_INF("THE", "chuyen %s vao CaiThem", cu); continue; } Storage.mkdir(moi.c_str()); }
    std::vector<MucTM> v; if (!lietKe(cu, v)) continue; int con = 0;
    for (const auto& m : v) { const std::string a = std::string(cu) + "/" + m.ten, b = moi + "/" + m.ten; if (Storage.exists(b.c_str()) && !vaoThung(b)) { ++con; continue; } if (!Storage.rename(a.c_str(), b.c_str())) ++con; }  // trùng tên: bản vừa chép vào thay, bản cũ sang Thùng rác
    if (!con) Storage.rmdir(cu); LOG_INF("THE", "don %s vao CaiThem, con lai %d", cu, con);
  }
  if (cd.phongThe.compare(0, 7, "/Phong/") == 0 && !Storage.exists(cd.phongThe.c_str()) && Storage.exists((CAITHEM + cd.phongThe).c_str())) { cd.phongThe = CAITHEM + cd.phongThe; hoanCaiDat(); }
}
void taoThuMuc() {
  donChoCu();
  for (const char* d : {TRUYEN, TAILIEU, NGHE, "/Nghe/Nhac", "/Nghe/SachNoi", "/Nghe/Phim", THENHANH, "/TheNhanh/RiengTu", ANH_, "/Anh/HinhNen", "/Anh/ManCho", CAITHEM, "/CaiThem/CongCu", PHONG_, TUDIEN, MAY_, "/.may/mucluc", "/.may/bia", "/.may/doc",
                        "/.may/khoa", "/.may/thungrac", "/.may/nhatky", "/.may/giong", "/.may/tam"})
    if (!Storage.exists(d)) Storage.mkdir(d);
}

// ---------------------------------------------------------------- cài đặt
#define MOI_SO(X) X(hinhNen, 0, 3) X(kieuCho, 0, 3) X(choTin, 0, 63) X(phong, 0, 5) X(co, 30, 64) X(net, 1, 5) X(dong, 12, 20) X(le, 1, 6) X(kieuTranh, 0, 2) \
  X(damTranh, 1, 9) X(sang, 0, 10) X(am, 0, 10) X(loa, 0, 10) X(ngu, 1, 30) X(tatSau, 3, 240) X(mucPin, 0, 2) X(moCho, 0, 2) X(mucTieu, 5, 240) X(ai, 0, 1) X(docTab, 0, 2) X(sachMoi, 0, 20) X(rung, 0, 3) X(tocDo, 0, 1) X(tuSach, 0, 120) X(xoay, 0, 3)
#define MOI_BAT(X) X(giay) X(trai) X(choNgay) X(choDoc) X(choNhan) X(catLe) X(phaiTrai) X(tranhNhanh) X(denToi) X(denKhuya) X(denSang) X(wifi) X(sync) X(nhay) X(homeLui) X(ngheHang) X(bt) X(deu) X(luoiAnh)
#define MOI_CHU(X) X(moLai) X(anhNen) X(anhCho) X(qrCho) X(qrCho2) X(menuO) X(menuGiu) X(oNhanh) X(ghimCho) X(doiDv) X(oNha) X(giong) X(loiNhan) X(phongThe) X(thanhPho) X(opds) X(syncMay) X(syncTen)
bool docCaiDat() {
  std::string s;
  if (!docTep("/.may/caidat.json", s) && !docTep("/.may/caidat_saoluu.json", s)) return false;
  JsonDocument j;
  if (deserializeJson(j, s)) {
    if (!docTep("/.may/caidat_saoluu.json", s) || deserializeJson(j, s)) return false;
  }
#define X(t, a, b) if (j[#t].is<int>()) cd.t = std::min(b, std::max(a, j[#t].as<int>()));
  MOI_SO(X)
#undef X
#define X(t) if (j[#t].is<bool>()) cd.t = j[#t].as<bool>();
  MOI_BAT(X)
#undef X
#define X(t) if (j[#t].is<const char*>()) cd.t = j[#t].as<const char*>();
  MOI_CHU(X)
#undef X
  if (j["viDo"].is<float>()) cd.viDo = j["viDo"];
  if (j["kinhDo"].is<float>()) cd.kinhDo = j["kinhDo"];
  return true;
}
static std::string caiDatChu() {
  JsonDocument j;
#define X(t, a, b) j[#t] = cd.t;
  MOI_SO(X)
#undef X
#define X(t) j[#t] = cd.t;
  MOI_BAT(X) MOI_CHU(X)
#undef X
  j["viDo"] = cd.viDo; j["kinhDo"] = cd.kinhDo;
  std::string s;
  serializeJsonPretty(j, s);
  return s;
}
bool luuCaiDat() { canLuu = false; return ghiTep("/.may/caidat.json", caiDatChu()); }
void hoanCaiDat() { canLuu = true; lucDoi = millis(); }
void luuCaiDatNeuCan(bool ngay) { if (canLuu && (ngay || millis() - lucDoi > 1500)) luuCaiDat(); }
void saoLuuCaiDat() {
  const Ngay n = homNay();
  if (!n.co) return;
  const std::string dau = "/.may/caidat_ngay.txt", nay = std::to_string(soNgay(n.d, n.m, n.y));
  std::string cu;
  docTep(dau, cu);
  if (cu != nay && ghiTep("/.may/caidat_saoluu.json", caiDatChu())) ghiTep(dau, nay);
}

// ---------------------------------------------------------------- bí mật
#ifdef SIMULATOR
static std::string tepBiMat() { return "/.may/sim_bimat.json"; }
std::string biMat(const char* t) {
  std::string s; JsonDocument j;
  if (!docTep(tepBiMat(), s) || deserializeJson(j, s) || !j[t].is<const char*>()) return "";
  return j[t].as<const char*>();
}
void datBiMat(const char* t, const std::string& g) {
  std::string s; JsonDocument j;
  if (docTep(tepBiMat(), s)) deserializeJson(j, s);
  j[t] = g; s.clear(); serializeJson(j, s); ghiTep(tepBiMat(), s);
}
#else
std::string biMat(const char* t) {
  Preferences p;
  if (!p.begin("kinhgiay", true)) return "";
  const String s = p.isKey(t) ? p.getString(t, "") : String();
  p.end();
  return s.c_str();
}
void datBiMat(const char* t, const std::string& g) {
  Preferences p;
  if (!p.begin("kinhgiay", false)) return;
  if (g.empty()) p.remove(t); else p.putString(t, g.c_str());
  p.end();
}
#endif

// ---------------------------------------------------------------- tên, loại
std::string thuMucCha(const std::string& d) { const size_t i = d.rfind('/'); return i == std::string::npos || i == 0 ? "/" : d.substr(0, i); }
std::string tenCuoi(const std::string& d) { const size_t i = d.rfind('/'); return i == std::string::npos ? d : d.substr(i + 1); }
std::string tenDep(const std::string& d) { std::string t = tenCuoi(d); const size_t i = t.rfind('.'); if (i != std::string::npos && i > 0 && t.size() - i <= 5) t.resize(i); return dungSan(t); }
std::string tenHien(const std::string& t0) {
  const std::string t = dungSan(t0);
  size_t i = 0;
  while (i < t.size() && coSo(t[i])) ++i;
  if (i && i < 4) { size_t k = i; if (k < t.size() && (t[k] == '.' || t[k] == '-' || t[k] == '_')) ++k; while (k < t.size() && t[k] == ' ') ++k; if (k > i && k < t.size()) return t.substr(k); }
  return t;
}
Loai loaiTep(const std::string& t) {
  const size_t i = t.rfind('.');
  if (i == std::string::npos || tenCuoi(t)[0] == '.') return L_KHAC;
  std::string e = t.substr(i + 1);
  for (char& c : e) c = char(std::tolower(uint8_t(c)));
  if (e == "cbz" || e == "zip") return L_CBZ;
  if (e == "epub") return L_EPUB;
  if (e == "pdf") return L_PDF;
  if (e == "docx") return L_DOCX;
  if (e == "txt" || e == "md") return L_TXT;
  if (e == "mp3") return L_MP3;
  if (e == "wav") return L_WAV;
  if (e == "avi") return L_PHIM;
  if (e == "jpg" || e == "jpeg" || e == "png" || e == "webp") return L_ANH;
  if (e == "ttf" || e == "otf") return L_PHONG;
  return L_KHAC;
}
const char* tenLoai(Loai l) { static const char* T[] = {"TỆP", "CBZ", "EPUB", "PDF", "DOCX", "TXT", "MP3", "WAV", "ẢNH", "PHÔNG", "PHIM"}; return T[l]; }

bool xepTuNhien(const std::string& a0, const std::string& b0) {
  const std::string a = boDau(a0), b = boDau(b0);
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (coSo(a[i]) && coSo(b[j])) {
      while (i < a.size() && a[i] == '0') ++i;
      while (j < b.size() && b[j] == '0') ++j;
      size_t x = i, y = j;
      while (x < a.size() && coSo(a[x])) ++x;
      while (y < b.size() && coSo(b[y])) ++y;
      if (x - i != y - j) return x - i < y - j;
      const int c = a.compare(i, x - i, b, j, y - j);
      if (c) return c < 0;
      i = x; j = y;
    } else {
      if (a[i] != b[j]) return uint8_t(a[i]) < uint8_t(b[j]);
      ++i; ++j;
    }
  }
  if ((a.size() - i) != (b.size() - j)) return a.size() - i < b.size() - j;
  return a0 < b0;
}
bool xepBo(const Bo& a, const Bo& b) { return xepTuNhien(a.ten, b.ten); }

std::string soVN(uint64_t n) { std::string s = std::to_string(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(i, "."); return s; }
std::string coVN(uint64_t b) {
  char t[32];
  if (b >= 1ull << 30) snprintf(t, sizeof(t), "%.1f GB", b / 1073741824.0);
  else if (b >= 10u << 20) snprintf(t, sizeof(t), "%d MB", int(b >> 20));
  else if (b >= 100u << 10) snprintf(t, sizeof(t), "%.1f MB", b / 1048576.0);
  else snprintf(t, sizeof(t), "%d KB", int((b + 1023) >> 10));
  for (char* p = t; *p; ++p) if (*p == '.') *p = ',';
  return t;
}

// ---------------------------------------------------------------- liệt kê, mục lục
bool lietKe(const std::string& d, std::vector<MucTM>& ra, int toiDa) {
  ra.clear();
  HalFile t = Storage.open(d.c_str());
  if (!t || !t.isDirectory()) return false;
  char ten[512];
  while (int(ra.size()) < toiDa) {
    HalFile f = t.openNextFile();
    if (!f) break;
    if (!f.getName(ten, sizeof(ten)) || ten[0] == '.' || !ten[0]) continue;
    if (!std::strcmp(ten, "System Volume Information")) continue;
    ra.push_back({ten, f.isDirectory() ? 0u : uint32_t(f.size()), f.isDirectory()});
  }
  std::sort(ra.begin(), ra.end(), [](const MucTM& a, const MucTM& b) { return a.thuMuc != b.thuMuc ? a.thuMuc : xepTuNhien(a.ten, b.ten); });
  return true;
}
uint32_t maTep(Nguon& ng) {
  uint32_t h = 2166136261u;
  const auto them = [&](const uint8_t* p, uint32_t n) { for (uint32_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u; };
  const uint32_t n = ng.co();
  them(reinterpret_cast<const uint8_t*>(&n), 4);
  uint8_t b[512];
  for (uint32_t i = 0; i < 4096 && i < n; i += 512) them(b, ng.doc(i, b, 512));
  if (n > 4096) for (uint32_t i = n > 8192 ? n - 4096 : 4096; i < n; i += 512) them(b, ng.doc(i, b, 512));
  return h ? h : 1;
}

static const char* TEP_ML = "/.may/mucluc/muc.idx";
static bool ghiMucLuc() {  // gọi lúc tv đang đủ cả phần giấu
  std::string s = "KG1\n";
  const std::vector<Bo>* nhom[] = {&tv.truyen, &tv.taiLieu, &tv.nghe};
  for (int g = 0; g < 3; ++g) for (const Bo& b : *nhom[g]) {
    s += "B\t" + std::to_string(g) + "\t" + b.ten + "\t" + b.duong + "\n";
    for (const Tep& t : b.tap) s += "T\t" + std::to_string(t.co) + "\t" + std::to_string(t.ma) + "\t" + std::to_string(t.loai) + "\t" + t.duong + "\n";
  }
  return ghiTep(TEP_ML, s);
}
bool docMucLuc() {
  std::string s;
  tv = ThuVien(); tvAn = ThuVien();
  if (!docTep(TEP_ML, s, 8 << 20) || s.compare(0, 4, "KG1\n")) return false;
  std::vector<Bo>* nhom[] = {&tv.truyen, &tv.taiLieu, &tv.nghe};
  Bo* b = nullptr;
  for (size_t i = 4; i < s.size();) {
    size_t e = s.find('\n', i);
    if (e == std::string::npos) return false;
    std::vector<std::string> o;
    for (size_t k = i; k <= e;) { size_t t = s.find('\t', k); if (t == std::string::npos || t > e) t = e; o.push_back(s.substr(k, t - k)); k = t + 1; }
    i = e + 1;
    if (o.size() == 4 && o[0] == "B") { const int g = atoi(o[1].c_str()); if (g < 0 || g > 2) return false; nhom[g]->push_back({o[2], o[3], {}, g == 0}); b = &nhom[g]->back(); }
    else if (o.size() == 5 && o[0] == "T" && b) b->tap.push_back({o[4], uint32_t(strtoul(o[1].c_str(), nullptr, 10)), uint32_t(strtoul(o[2].c_str(), nullptr, 10)), Loai(atoi(o[3].c_str()) % SO_LOAI)});
    else return false;
  }
  tachTv();
  return sanMucLuc = true;
}
bool mucLucSan() { return sanMucLuc; }

static void luuGan();
// Tệp bị xoá hay đổi chỗ bằng máy tính thì danh sách gần đây không hay. Đổi chỗ: trỏ sang chỗ mới. Mất hẳn: gỡ ra. Gọi lúc tv đang đủ cả phần giấu.
static void soatGan() {
  std::map<uint32_t, const Tep*> theoMa; std::map<std::string, bool> co;
  for (auto* n : {&tv.truyen, &tv.taiLieu, &tv.nghe}) for (const Bo& b : *n) for (const Tep& t : b.tap) { co[t.duong] = true; if (t.ma) theoMa[t.ma] = &t; }
  bool doi = false; std::vector<Gan> r;
  for (Gan& g : ganDu) {
    const bool cu = g.mat;
    if (co.count(g.duong) || Storage.exists(g.duong.c_str())) g.mat = false;
    else if (const auto i = theoMa.find(g.ma); g.ma && i != theoMa.end()) { g.duong = i->second->duong; g.mat = false; doi = true; }
    else { doi = true; continue; }
    doi |= cu != g.mat; r.push_back(std::move(g));
  }
  ganDu = std::move(r);
  if (doi) { LOG_INF("KG", "gan day: con %u muc", unsigned(ganDu.size())); luuGan(); locGan(); }
}
bool quetThe(void (*bao)(int)) {
  gopTv();
  std::map<std::string, Tep> cu;
  for (auto* n : {&tv.truyen, &tv.taiLieu, &tv.nghe}) for (Bo& b : *n) for (Tep& t : b.tap) cu[t.duong] = t;
  ThuVien moi;
  int dem = 0;
  bool doi = false;
  size_t giong = 0;
  const auto lay = [&](const std::string& d, uint32_t co, Loai l) {
    Tep t{d, co, 0, l};
    const auto i = cu.find(d);
    if (i != cu.end() && i->second.co == co) { t.ma = i->second.ma; ++giong; }
    else { NguonTep g; if (g.mo(d)) t.ma = maTep(g); doi = true; }
    if (bao && ++dem % 20 == 0) bao(dem);
    return t;
  };
  struct Goc { const char* d; int nhom; };
  // Tệp được xếp theo dạng đóng gói, nằm ở thư mục nào cũng vậy: CBZ là truyện tranh; EPUB, PDF, DOCX, TXT là chữ; MP3, WAV, AVI để nghe và xem.
  // Riêng ZIP chỉ tính là truyện khi nằm trong Truyen hoặc books. TXT dưới 4 KB ngoài TaiLieu và books thường là ghi chú kèm theo nên bỏ qua.
  // Thư mục lạ ở gốc thẻ (nhóm 4) cũng được đọc, trừ những thư mục đã có việc riêng.
  std::vector<Goc> goc{{TRUYEN, 0}, {TAILIEU, 1}, {NGHE, 2}, {"/books", 3}, {"", 4}};
  std::vector<std::string> la;
  bool coThe = false;
  { std::vector<MucTM> m; coThe = lietKe("/", m) && !m.empty(); for (const MucTM& x : m) { if (!x.thuMuc) continue; const std::string t = boDau(x.ten); bool bo = false; for (const char* k : {"truyen", "tailieu", "nghe", "books", "anh", "thenhanh", "caithem", "congcu", "phong", "tudien", "pictures", "fonts", "lockscreen", "dict", "dictionaries", "dcim", "metalio", "pinkos", "apps", "voices", "android", "lost.dir", "$recycle.bin", "system volume information"}) bo |= t == k; if (!bo) la.push_back("/" + x.ten); } }
  for (const std::string& d : la) goc.push_back({d.c_str(), 5});
  for (const Goc& g : goc) {
    // duyệt theo tầng, không đệ quy; sâu tối đa 5
    std::vector<std::pair<std::string, int>> hang{{g.d, 0}};
    while (!hang.empty()) {
      const auto [d, sau] = hang.back(); hang.pop_back();
      std::vector<MucTM> m;
      if (!lietKe(d.empty() ? "/" : d, m)) continue;
      const bool le = (sau == 0 || laKhoLe(d)) && g.nhom != 5;  // tệp nằm ngay thư mục gốc của nhóm: mỗi tệp là một cuốn
      Bo bo{dungSan(tenCuoi(d)), d, {}, true}, nghe{dungSan(tenCuoi(d)), d, {}, false};
      for (const MucTM& x : m) {
        const std::string p = d + "/" + x.ten;
        if (x.thuMuc) { if (sau < 5 && g.nhom != 4) hang.push_back({p, sau + 1}); continue; }
        const Loai l = loaiTep(x.ten);
        if (l == L_CBZ) {
          if (g.nhom != 0 && g.nhom != 3 && boDau(x.ten.substr(x.ten.size() - 4)) == ".zip") continue;
          if (le) moi.truyen.push_back({tenDep(x.ten), p, {lay(p, x.co, l)}, true});
          else bo.tap.push_back(lay(p, x.co, l));
        } else if ((l == L_EPUB || l == L_PDF || l == L_DOCX || l == L_TXT)) {
          if (l == L_TXT && g.nhom != 1 && g.nhom != 3 && x.co < 4096) continue;
          moi.taiLieu.push_back({tenDep(x.ten), p, {lay(p, x.co, l)}, false});
        } else if (l == L_MP3 || l == L_WAV || l == L_PHIM) {
          if (le) moi.nghe.push_back({tenDep(x.ten), p, {lay(p, x.co, l)}, false});
          else nghe.tap.push_back(lay(p, x.co, l));
        }
      }
      if (!bo.tap.empty()) moi.truyen.push_back(std::move(bo));
      if (!nghe.tap.empty()) moi.nghe.push_back(std::move(nghe));
    }
  }
  for (auto* n : {&moi.truyen, &moi.taiLieu, &moi.nghe}) std::sort(n->begin(), n->end(), xepBo);
  doi = doi || giong != cu.size() || !sanMucLuc;
  tv = std::move(moi);
  sanMucLuc = true;
  if (doi) ghiMucLuc();
  if (coThe) soatGan();
  tachTv();
  return doi;
}

// ---------------------------------------------------------------- chỗ đang đọc
bool docCho(uint32_t ma, ChoDoc& c) {
  c = ChoDoc(); c.ma = ma;
  std::string s; JsonDocument j;
  if (!docTep(duongMa("doc", ma, ".json"), s) || deserializeJson(j, s)) return false;
  c.cho = j["cho"] | 0u; c.le = j["le"] | 0u; c.giay = j["giay"] | 0u; c.batDau = j["dau"] | 0u; c.gan = j["gan"] | 0u; c.trang = j["trang"] | 0u; c.tong = j["tong"] | 0u;
  c.xong = j["xong"] | false; c.thich = j["thich"] | false;
  for (JsonObject o : j["mui"].as<JsonArray>()) c.mui.push_back({o["c"] | "", o["g"] | "", o["p"] | 0u, o["l"] | 0u, uint8_t(o["k"] | 0), o["e"] | 0u});
  return true;
}
bool luuCho(const ChoDoc& c) {
  JsonDocument j;
  j["cho"] = c.cho; j["le"] = c.le; j["giay"] = c.giay; j["dau"] = c.batDau; j["gan"] = c.gan; j["trang"] = c.trang; j["tong"] = c.tong; j["xong"] = c.xong; j["thich"] = c.thich;
  JsonArray a = j["mui"].to<JsonArray>();
  for (const Mui& m : c.mui) { JsonObject o = a.add<JsonObject>(); o["c"] = m.chu; o["g"] = m.ghi; o["p"] = m.cho; o["l"] = m.luc; o["k"] = m.kieu; o["e"] = m.le; }
  std::string s; serializeJson(j, s);
  return ghiTep(duongMa("doc", c.ma, ".json"), s);
}

static void luuGan() {
  JsonDocument j; JsonArray a = j.to<JsonArray>();
  for (const Gan& g : ganDu) { JsonObject o = a.add<JsonObject>(); o["m"] = g.ma; o["d"] = g.duong; o["t"] = g.ten; o["l"] = int(g.loai); o["p"] = g.trang; o["n"] = g.tong; if (!g.trich.empty()) o["x"] = g.trich; }
  std::string s; serializeJson(j, s);
  ghiTep("/.may/ganday.json", s);
}
void docGan() {
  ganDu.clear(); gan.clear();
  std::string s; JsonDocument j;
  if (!docTep("/.may/ganday.json", s) || deserializeJson(j, s)) return;
  for (JsonObject o : j.as<JsonArray>()) ganDu.push_back({o["m"] | 0u, o["d"] | "", o["t"] | "", Loai((o["l"] | 0) % SO_LOAI), o["p"] | 0u, o["n"] | 0u, o["x"] | ""});
  // Mở máy phải nhanh nên chỉ hỏi thẻ tới khi gặp cuốn sách và bài nghe còn đó: đủ để màn chính và màn chờ không trỏ vào tệp đã xoá. Phần còn lại soát lúc máy rảnh.
  bool chu_ = false, nghe_ = false;
  for (Gan& g : ganDu) { bool& x = g.loai < L_MP3 ? chu_ : nghe_; if (x) continue; if (!Storage.exists(g.duong.c_str())) g.mat = true; else if (!biKhoa(g.duong)) x = true; }
  locGan();
}
bool conTep(const Gan& g0) {
  const Gan g = g0; if (Storage.exists(g.duong.c_str())) return true;
  boGan(g.duong); nhatKy("Không còn trên thẻ: " + g.duong); return false;
}
void ghiGan(const Gan& g) {
  ganDu.erase(std::remove_if(ganDu.begin(), ganDu.end(), [&](const Gan& x) { return x.duong == g.duong || x.ma == g.ma; }), ganDu.end());
  ganDu.insert(ganDu.begin(), g);
  if (ganDu.size() > 40) ganDu.resize(40);
  luuGan(); locGan();
}
void boGan(const std::string& d) {
  const size_t n = ganDu.size();
  ganDu.erase(std::remove_if(ganDu.begin(), ganDu.end(), [&](const Gan& x) { return duoi_(x.duong, d); }), ganDu.end());
  if (ganDu.size() != n) { luuGan(); locGan(); }
}
const Gan* ganNhat(bool truyen) { for (const Gan& g : gan) if ((g.loai == L_CBZ) == truyen && g.loai < L_MP3) return &g; return nullptr; }

// ---------------------------------------------------------------- giờ, lịch
Ngay homNay() {
  struct tm t{};
  Ngay n{24, 12, 2026, 4, 0, 0, false};
  if (halClock.localTime(t) && t.tm_year > 120) n = {t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_wday, t.tm_hour, t.tm_min, true};
  return n;
}
int soNgay(int d, int m, int y) { const int a = (14 - m) / 12, Y = y + 4800 - a, M = m + 12 * a - 3; return d + (153 * M + 2) / 5 + 365 * Y + Y / 4 - Y / 100 + Y / 400 - 32045; }
void tuSoNgay(int j, int& d, int& m, int& y) {
  const int a = j + 32044, b = (4 * a + 3) / 146097, c = a - 146097 * b / 4, e = (4 * c + 3) / 1461, f = c - 1461 * e / 4, g = (5 * f + 2) / 153;
  d = f - (153 * g + 2) / 5 + 1; m = g + 3 - 12 * (g / 10); y = 100 * b + e - 4800 + g / 10;
}
uint32_t bayGio() { const Ngay n = homNay(); return n.co ? uint32_t(soNgay(n.d, n.m, n.y) - 2440588) * 86400u + n.gio * 3600u + n.phut * 60u : 0; }

// Lịch âm Việt Nam, múi giờ 7, thuật toán Hồ Ngọc Đức.
static int soc(int k) {
  const double T = k / 1236.85, T2 = T * T, T3 = T2 * T, D = M_PI / 180;
  const double J = 2415020.75933 + 29.53058868 * k + .0001178 * T2 - .000000155 * T3 + .00033 * sin((166.56 + 132.87 * T - .009173 * T2) * D);
  const double M = (359.2242 + 29.10535608 * k - .0000333 * T2 - .00000347 * T3) * D, N = (306.0253 + 385.81691806 * k + .0107306 * T2 + .00001236 * T3) * D,
               F = (21.2964 + 390.67050646 * k - .0016528 * T2 - .00000239 * T3) * D;
  const double C = (.1734 - .000393 * T) * sin(M) + .0021 * sin(2 * M) - .4068 * sin(N) + .0161 * sin(2 * N) - .0004 * sin(3 * N) + .0104 * sin(2 * F) - .0051 * sin(M + N) -
                   .0074 * sin(M - N) + .0004 * sin(2 * F + M) - .0004 * sin(2 * F - M) - .0006 * sin(2 * F + N) + .001 * sin(2 * F - N) + .0005 * sin(2 * N + M);
  const double dt = T < -11 ? .001 + .000839 * T + .0002261 * T2 - .00000845 * T3 - .000000081 * T * T3 : -.000278 + .000265 * T + .000262 * T2;
  return int(floor(J + C - dt + .5 + 7 / 24.0));
}
static int trungKhi(int j) {
  const double T = (j - .5 - 7 / 24.0 - 2451545) / 36525, D = M_PI / 180, M = (357.5291 + 35999.0503 * T - .0001559 * T * T - .00000048 * T * T * T) * D;
  double L = 280.46645 + 36000.76983 * T + .0003032 * T * T + (1.9146 - .004817 * T - .000014 * T * T) * sin(M) + (.019993 - .000101 * T) * sin(2 * M) + .00029 * sin(3 * M);
  L *= D; L -= 2 * M_PI * floor(L / (2 * M_PI));
  return int(L / M_PI * 6);
}
static int thang11(int y) { const int k = int(floor((soNgay(31, 12, y) - 2415021) / 29.530588853)), n = soc(k); return trungKhi(n) >= 9 ? soc(k - 1) : n; }
void amLich(int d, int m, int y, int& ad, int& am) {
  const int j = soNgay(d, m, y), k = int(floor((j - 2415021.076998695) / 29.530588853));
  int n = soc(k + 1);
  if (n > j) n = soc(k);
  int a = thang11(y), b = a;
  if (a >= n) a = thang11(y - 1); else b = thang11(y + 1);
  ad = j - n + 1;
  const int df = (n - a) / 29;
  int t = df + 11;
  if (b - a > 365) {
    const int kk = int(floor(.5 + (a - 2415021.076998695) / 29.530588853));
    int i = 1, c = trungKhi(soc(kk + 1)), q;
    do { q = c; ++i; c = trungKhi(soc(kk + i)); } while (c != q && i < 14);
    if (df >= i - 1) t = df + 10;
  }
  am = t > 12 ? t - 12 : t;
}

// ---------------------------------------------------------------- thống kê
static void docTk() {
  if (tkDoc) return;
  tkDoc = true;
  std::string s; JsonDocument j;
  if (docTep("/.may/thongke.json", s) && !deserializeJson(j, s)) for (JsonPair p : j.as<JsonObject>()) tk[atoi(p.key().c_str())] = p.value().as<uint32_t>();
}
static int nayJ() { const Ngay n = homNay(); return soNgay(n.d, n.m, n.y); }
void ghiDoc(uint32_t giay) {
  docTk();
  tk[nayJ()] += giay;
  while (tk.size() > 400) tk.erase(tk.begin());
  JsonDocument j;
  for (const auto& [k, v] : tk) j[std::to_string(k)] = v;
  std::string s; serializeJson(j, s);
  ghiTep("/.may/thongke.json", s);
}
int phutDoc(int truoc) { docTk(); const auto i = tk.find(nayJ() - truoc); return i == tk.end() ? 0 : int((i->second + 30) / 60); }

// ---------------------------------------------------------------- tệp, Thùng rác
bool doiTen(const std::string& tu, const std::string& den) {
  if (Storage.exists(den.c_str()) || !Storage.rename(tu.c_str(), den.c_str())) return false;
  napKhoa(); bool doi = false; for (auto& k : kh) if (duoi_(k, tu)) { k = den + k.substr(tu.size()); doi = true; }  // khoá đi theo thư mục
  if (doi) luuKhoa();
  for (std::string* k : {&cd.anhNen, &cd.anhCho}) if (!k->empty() && duoi_(*k, tu)) { *k = den + k->substr(tu.size()); hoanCaiDat(); }  // hình nền, ảnh màn chờ đi theo tệp
  return true;
}
bool chepTep(const std::string& tu, const std::string& den, bool (*tiep)(int)) {
  if (Storage.exists(den.c_str())) return false;
  HalFile a, b;
  Khoi k(65536);
  if (!k || !Storage.openFileForRead("KG", tu, a) || !Storage.openFileForWrite("KG", den + ".tam", b)) return false;
  const uint64_t n = a.fileSize64();
  uint64_t x = 0;
  bool ok = true;
  while (x < n) {
    const int r = a.read(k.p, k.n);
    if (r <= 0 || b.write(k.p, r) != size_t(r) || (tiep && !tiep(int(x * 100 / n)))) { ok = false; break; }
    x += r;
  }
  a.close(); b.close();
  if (ok) ok = Storage.rename((den + ".tam").c_str(), den.c_str());
  if (!ok) Storage.remove((den + ".tam").c_str());
  return ok;
}
// ---------------------------------------------------------------- dọn dữ liệu máy tự tạo
static void xoaTrong(const std::string& d, int sau = 0) {
  std::vector<MucTM> v; lietKe(d, v, 20000);
  for (const MucTM& m : v) { const std::string p = d + "/" + m.ten; if (!m.thuMuc) Storage.remove(p.c_str()); else if (sau < 4) { xoaTrong(p, sau + 1); Storage.rmdir(p.c_str()); } }
}
static void maTrong(const std::string& d, std::map<uint32_t, bool>& con, int sau = 0) {  // mã của mọi tệp sách nằm trong Thùng rác
  std::vector<MucTM> v; lietKe(d, v);
  for (const MucTM& m : v) { const std::string p = d + "/" + m.ten; if (m.thuMuc) { if (sau < 5) maTrong(p, con, sau + 1); } else if (loaiTep(m.ten) != L_KHAC) { NguonTep g; if (g.mo(p)) con[maTep(g)] = true; } }
}
static void maAnh(const std::string& d, std::map<uint32_t, bool>& con, int sau = 0) {  // mã của mọi ảnh còn trên thẻ, để biết ảnh nhỏ nào thừa
  std::vector<MucTM> v; lietKe(d, v);
  for (const MucTM& m : v) { const std::string p = (d == "/" ? "" : d) + "/" + m.ten; if (m.ten.empty() || m.ten[0] == '.') continue; if (m.thuMuc) { if (sau < 5) maAnh(p, con, sau + 1); } else if (loaiTep(m.ten) == L_ANH) { NguonTep g; if (g.mo(p)) con[maTep(g)] = true; } }
}
Thua donThua(bool xoa) {
  Thua r; std::vector<MucTM> goc; if (!lietKe("/", goc) || goc.empty()) return r;
  std::map<uint32_t, bool> con;
  for (const ThuVien* t : {&tv, &tvAn}) for (const auto* n : {&t->truyen, &t->taiLieu, &t->nghe}) for (const Bo& b : *n) for (const Tep& x : b.tap) con[x.ma] = true;
  for (const Gan& g : ganDu) if (!g.mat) con[g.ma] = true;
  maTrong("/.may/thungrac", con); maAnh("/", con);
  for (const char* nhom : {"bia", "doc", "anhnho"}) {
    const std::string d = std::string("/.may/") + nhom; std::vector<MucTM> hai; lietKe(d, hai);
    for (const MucTM& h : hai) {
      if (!h.thuMuc || h.ten.size() != 2) continue;
      std::vector<MucTM> v; lietKe(d + "/" + h.ten, v); std::map<uint32_t, bool> quy;
      for (const MucTM& m : v) {
        if (m.thuMuc || m.ten.size() < 7 || m.ten[6] != '.') continue;
        const uint32_t ma = uint32_t(strtoul((h.ten + m.ten.substr(0, 6)).c_str(), nullptr, 16));
        if (con.count(ma)) continue;
        if (nhom[0] == 'd') {  // chỗ đọc có công người dùng gõ vào thì giữ
          if (!quy.count(ma)) { ChoDoc c; docCho(ma, c); quy[ma] = !c.mui.empty() || c.thich; r.giu += quy[ma]; }
          if (quy[ma]) continue;
        }
        if (xoa && !Storage.remove((d + "/" + h.ten + "/" + m.ten).c_str())) continue;
        ++r.tep; r.co += m.co;
      }
      if (xoa) Storage.rmdir((d + "/" + h.ten).c_str());  // chỉ xoá được khi đã trống
    }
  }
  return r;
}
void dungLaiMucLuc(void (*bao)(int)) { xoaTrong("/.may/bia"); xoaTrong("/.may/anhnho"); xoaDemBia(); Storage.remove(TEP_ML); tv = ThuVien(); tvAn = ThuVien(); sanMucLuc = false; quetThe(bao); }
void xoaGan() { ganDu.clear(); luuGan(); locGan(); }
void xoaChoDoc() { xoaTrong("/.may/doc"); Storage.remove("/.may/thongke.json"); tk.clear(); tkDoc = true; xoaGan(); }
void nhuMayMoi() {
  xoaChoDoc();
  for (const char* d : {"/.may/bia", "/.may/anhnho", "/.may/congcu", "/.may/tam"}) xoaTrong(d);
  xoaDemBia();
  for (const char* t : {"/.may/mucluc/muc.idx", "/.may/ganday.json", "/.may/datra.json", "/.may/thoitiet.json", "/.may/caidat.json", "/.may/caidat_saoluu.json", "/.may/caidat_ngay.txt"}) if (Storage.exists(t)) Storage.remove(t);
  cd = CaiDat(); luuCaiDat();
}
static const char* TEP_RAC = "/.may/thungrac/ds.json";
static std::vector<Rac> racDs() {
  std::vector<Rac> r; std::string s; JsonDocument j;
  if (docTep(TEP_RAC, s) && !deserializeJson(j, s)) for (JsonObject o : j.as<JsonArray>()) r.push_back({o["t"] | "", o["g"] | "", o["n"] | 0, o["c"] | 0u});
  return r;
}
static void ghiRac(const std::vector<Rac>& r) {
  JsonDocument j; JsonArray a = j.to<JsonArray>();
  for (const Rac& x : r) { JsonObject o = a.add<JsonObject>(); o["t"] = x.tep; o["g"] = x.goc; o["n"] = x.ngay; o["c"] = x.co; }
  std::string s; serializeJson(j, s); ghiTep(TEP_RAC, s);
}
std::vector<Rac> dsRac() { auto r = racDs(); r.erase(std::remove_if(r.begin(), r.end(), [](const Rac& x) { return biKhoa(x.goc); }), r.end()); return r; }
bool vaoThung(const std::string& d) {
  auto r = racDs();
  HalFile f = Storage.open(d.c_str());
  if (!f) return false;
  const uint32_t co = f.isDirectory() ? 0 : uint32_t(f.size());
  f.close();
  std::string t;
  for (int i = int(r.size());; ++i) { t = "/.may/thungrac/" + std::to_string(i) + "_" + tenCuoi(d); if (!Storage.exists(t.c_str())) break; }
  if (!Storage.rename(d.c_str(), t.c_str())) return false;
  r.push_back({t, d, nayJ(), co});
  ghiRac(r); boGan(d);
  return true;
}
bool traRac(const Rac& x) {
  auto r = racDs();
  const std::string cha = thuMucCha(x.goc);
  if (cha != "/" && !Storage.exists(cha.c_str())) Storage.mkdir(cha.c_str());
  if (Storage.exists(x.goc.c_str()) || !Storage.rename(x.tep.c_str(), x.goc.c_str())) return false;
  r.erase(std::remove_if(r.begin(), r.end(), [&](const Rac& q) { return q.tep == x.tep; }), r.end());
  ghiRac(r);
  return true;
}
void donRac(bool het) {
  auto r = racDs(); std::vector<Rac> con;
  if (!het && !homNay().co) return;  // đồng hồ chưa đúng thì không tự xoá
  const int n = nayJ();
  for (const Rac& x : r) {
    if ((!het && n - x.ngay <= 30) || (het && biKhoa(x.goc))) { con.push_back(x); continue; }  // mục đang giấu không hiện trong danh sách thì không xoá lây
    HalFile f = Storage.open(x.tep.c_str());
    const bool tm = f && f.isDirectory();
    f.close();
    if (!(tm ? Storage.removeDir(x.tep.c_str()) : Storage.remove(x.tep.c_str())) && Storage.exists(x.tep.c_str())) con.push_back(x);
  }
  if (con.size() != r.size()) ghiRac(con);
}
void nhatKy(const std::string& s) {
  std::string cu;
  docTep("/.may/nhatky/may.txt", cu, 200000);
  const Ngay n = homNay();
  char b[40];
  snprintf(b, sizeof(b), "%02d/%02d/%d %02d:%02d  ", n.d, n.m, n.y, n.gio, n.phut);
  cu += b + s + "\n";
  if (cu.size() > 100000) cu.erase(0, cu.size() - 60000);
  ghiTep("/.may/nhatky/may.txt", cu);
}

}  // namespace kg
