// Bộ chạy công cụ cài thêm (Lua 5.4). Công cụ chỉ vẽ, nhận bấm và cất dữ liệu của riêng nó: không đọc được thẻ, mạng hay cài đặt máy.
#include "kg_congcu.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_qr.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace kg {
namespace {
constexpr const char* CONGCU[] = {"/CongCu", "/CaiThem/CongCu"}; constexpr const char* DULIEU = "/.may/congcu";
constexpr size_t RAM_TOI_DA = 3u << 20;      // một công cụ được dùng tối đa 3 MB PSRAM
constexpr unsigned long CHAY_TOI_DA = 4000;  // ms cho một lần gọi

struct ManLua : ManHinh {
  CongCu app; lua_State* L = nullptr; std::string loi, nho; JsonDocument luu; std::vector<int> nutRef; size_t ram = 0; unsigned long batDau = 0, henLuc = 0; int henRef = LUA_NOREF; bool toanMan = false, veDo = false;
  const char* ten() override { return "lua"; }
  void menu(MenuMan& m) override {
    m.ten = app.ten; const std::string t = tenDep(app.tep); if (luu["ghim"].is<const char*>() || luu["viec"].is<const char*>()) m.muc.push_back(mucGhim("lua:" + t));
    if (luu.size()) m.them("lsu", app.tro ? "Ván mới tinh" : "Xoá dữ liệu", [this, t] { hoiLai("Xoá dữ liệu của " + app.ten + "?", app.tro ? "Bỏ ván đang chơi và các con số đã lưu." : "Mọi thứ đã ghi trong công cụ này mất hẳn.", "Xoá", [this, t] { nho.clear(); luu.clear(); Storage.remove((std::string(DULIEU) + "/" + t + ".json").c_str()); const CongCu c = app; lui(); moCongCuThem(c); }); });
    m.them("rac", app.tro ? "Bỏ trò này" : "Bỏ công cụ", [this] { boCongCu(app, [] { lui(); }); });
  }
  static ManLua* cua(lua_State* l) { return *static_cast<ManLua**>(lua_getextraspace(l)); }
  static void* cap(void* ud, void* p, size_t cu, size_t moi) {
    auto* m = static_cast<ManLua*>(ud); if (!p) cu = 0;
    if (!moi) { m->ram -= cu; traLon(p); return nullptr; }
    if (m->ram - cu + moi > RAM_TOI_DA) return nullptr;
    void* q = capLon(moi); if (!q) return nullptr;
    if (p) { memcpy(q, p, std::min(cu, moi)); traLon(p); }
    m->ram += moi - cu; return q;
  }
  static void canhGio(lua_State* l, lua_Debug*) { if (millis() - cua(l)->batDau > CHAY_TOI_DA) luaL_error(l, "chạy quá lâu"); }

  // ---- các hàm của bảng `may`
  static int so(lua_State* l, int i) { return int(luaL_checknumber(l, i)); }
  static lua_Number truong(lua_State* l, int t, const char* k, lua_Number md) { if (lua_type(l, t) != LUA_TTABLE) return md; lua_getfield(l, t, k); const lua_Number r = lua_type(l, -1) == LUA_TNUMBER ? lua_tonumber(l, -1) : lua_type(l, -1) == LUA_TBOOLEAN ? lua_toboolean(l, -1) : md; lua_pop(l, 1); return r; }
  static KieuNet net(lua_State* l, int t) { const int c = std::max(20, std::min(250, int(truong(l, t, "co", 34)))); return KieuNet{truong(l, t, "dam", 0) != 0 ? SS7 : SS5, uint8_t(c)}; }
  static Canh canh(lua_State* l, int t) { if (lua_type(l, t) != LUA_TTABLE) return TRAI; lua_getfield(l, t, "canh"); const char* s = lua_type(l, -1) == LUA_TSTRING ? lua_tostring(l, -1) : ""; const Canh c = !strcmp(s, "giua") ? GIUA : !strcmp(s, "phai") ? PHAI : TRAI; lua_pop(l, 1); return c; }
  static int mau(lua_Number v) { return std::max(-1, std::min(255, int(v))); }
  static int fChu(lua_State* l) { const int x = so(l, 1), y = so(l, 2); size_t n; const char* s = luaL_tolstring(l, 3, &n); const KieuNet k = net(l, 4); const std::string t(s, n); const int r = int(truong(l, 4, "rong", 0)); const int w = chu(x, y, r ? catVua(t, k, r) : t, k, mau(truong(l, 4, "mau", DEN)), canh(l, 4), r, int(truong(l, 4, "dong", 0))); lua_pushinteger(l, w); return 1; }
  static int fNhieu(lua_State* l) { const int x = so(l, 1), y = so(l, 2); size_t n; const char* s = luaL_tolstring(l, 3, &n); const KieuNet k = net(l, 4); lua_pushinteger(l, chuNhieu(x, y, std::string(s, n), k, int(truong(l, 4, "rong", 604)), int(truong(l, 4, "dong", k.co * 1.3f)), int(truong(l, 4, "toida", 20)), canh(l, 4), mau(truong(l, 4, "mau", DEN)))); return 1; }
  static int fRong(lua_State* l) { size_t n; const char* s = luaL_tolstring(l, 1, &n); lua_pushinteger(l, doRong(std::string(s, n), net(l, 2))); return 1; }
  static int fO(lua_State* l) { const O o{so(l, 1), so(l, 2), so(l, 3), so(l, 4)}; if (o.w > 0 && o.h > 0) tron(o, int(truong(l, 5, "bo", 0)), mau(truong(l, 5, "nen", KHONG)), int(truong(l, 5, "vien", 0)), mau(truong(l, 5, "mauvien", DEN))); return 0; }
  static int fDoan(lua_State* l) { doan(float(luaL_checknumber(l, 1)), float(luaL_checknumber(l, 2)), float(luaL_checknumber(l, 3)), float(luaL_checknumber(l, 4)), float(luaL_optnumber(l, 5, 3)), mau(luaL_optnumber(l, 6, DEN))); return 0; }
  static int fTron(lua_State* l) { hinhTron(float(luaL_checknumber(l, 1)), float(luaL_checknumber(l, 2)), float(luaL_checknumber(l, 3)), mau(truong(l, 4, "nen", KHONG)), float(truong(l, 4, "vien", 0)), mau(truong(l, 4, "mauvien", DEN))); return 0; }
  static int fHinh(lua_State* l) { hinh(luaL_checkstring(l, 1), so(l, 2), so(l, 3), so(l, 4), mau(luaL_optnumber(l, 5, DEN))); return 0; }
  static int fQr(lua_State* l) { const O o{so(l, 1), so(l, 2), so(l, 3), so(l, 3)}; size_t n; const char* s = luaL_checklstring(l, 4, &n); lua_pushboolean(l, n < 2900 && veQr(o, std::string(s, n))); return 1; }
  // may.nut(x, y, w, h, ham [, {chu=, hinh=, den=, giu=ham}])  không có chu thì chỉ là vùng bấm
  static int fNut(lua_State* l) {
    auto* m = cua(l); const O o{so(l, 1), so(l, 2), so(l, 3), so(l, 4)}; luaL_checktype(l, 5, LUA_TFUNCTION); if (!m->veDo) return luaL_error(l, "may.nut chỉ gọi trong hàm ve");
    if (m->nutRef.size() > 600) return luaL_error(l, "quá nhiều nút");
    lua_pushvalue(l, 5); const int r = luaL_ref(l, LUA_REGISTRYINDEX); m->nutRef.push_back(r); int g = LUA_NOREF;
    if (lua_type(l, 6) == LUA_TTABLE) { lua_getfield(l, 6, "giu"); if (lua_isfunction(l, -1)) { g = luaL_ref(l, LUA_REGISTRYINDEX); m->nutRef.push_back(g); } else lua_pop(l, 1); }
    Viec giu; if (g != LUA_NOREF) giu = [m, g] { m->goi(g); };
    if (lua_type(l, 6) == LUA_TTABLE) {
      lua_getfield(l, 6, "chu"); lua_getfield(l, 6, "hinh");
      if (lua_isstring(l, -2) || lua_isstring(l, -1)) nutTo(o, lua_isstring(l, -2) ? lua_tostring(l, -2) : "", truong(l, 6, "den", 0) != 0, nullptr, lua_isstring(l, -1) ? lua_tostring(l, -1) : nullptr, int(truong(l, 6, "co", 34)));
      lua_pop(l, 2);
    }
    nut(o, [m, r] { m->goi(r); }, std::move(giu)); return 0;
  }
  static int fVeLai(lua_State* l) { auto* m = cua(l); veLai(lua_toboolean(l, 1) ? SACH : NHANH); (void)m; return 0; }
  static int fBao(lua_State* l) { size_t n; const char* s = luaL_checklstring(l, 1, &n); bao(std::string(s, std::min<size_t>(n, 200))); return 0; }
  static int fLui(lua_State*) { lui(); return 0; }
  static int fGo(lua_State* l) { auto* m = cua(l); const char *t = luaL_checkstring(l, 1), *d = luaL_optstring(l, 2, ""); luaL_checktype(l, 3, LUA_TFUNCTION); lua_pushvalue(l, 3); const int r = luaL_ref(l, LUA_REGISTRYINDEX); goChu(t, d, [m, r](const std::string& s) { m->goi(r, [&](lua_State* q) { lua_pushlstring(q, s.data(), s.size()); return 1; }); luaL_unref(m->L, LUA_REGISTRYINDEX, r); }); return 0; }
  static int fChon(lua_State* l) {
    auto* m = cua(l); const char* t = luaL_checkstring(l, 1); luaL_checktype(l, 2, LUA_TTABLE); luaL_checktype(l, 3, LUA_TFUNCTION); const int x = int(luaL_optinteger(l, 4, 0)) - 1;
    std::vector<MucChon> v; const int n = std::min<int>(200, int(lua_rawlen(l, 2))); for (int i = 1; i <= n; ++i) { lua_rawgeti(l, 2, i); MucChon c; if (lua_isstring(l, -1)) c.ten = lua_tostring(l, -1); lua_pop(l, 1); v.push_back(c); }
    lua_pushvalue(l, 3); const int r = luaL_ref(l, LUA_REGISTRYINDEX); chonMot(t, v, x, [m, r](int i) { m->goi(r, [&](lua_State* q) { lua_pushinteger(q, i + 1); return 1; }); }); return 0;
  }
  static int fHoi(lua_State* l) { auto* m = cua(l); const char *t = luaL_checkstring(l, 1), *n = luaL_checkstring(l, 2), *c = luaL_checkstring(l, 3); if (!lua_isfunction(l, 4)) { hoiLai(t, n, c, nullptr); return 0; } lua_pushvalue(l, 4); const int r = luaL_ref(l, LUA_REGISTRYINDEX); hoiLai(t, n, c, [m, r] { m->goi(r); }); return 0; }
  static int fLuu(lua_State* l) {
    auto* m = cua(l); const char* k = luaL_checkstring(l, 1);
    switch (lua_type(l, 2)) { case LUA_TNIL: case LUA_TNONE: m->luu.remove(k); break; case LUA_TBOOLEAN: m->luu[k] = bool(lua_toboolean(l, 2)); break; case LUA_TNUMBER: if (lua_isinteger(l, 2)) m->luu[k] = (long long)lua_tointeger(l, 2); else m->luu[k] = double(lua_tonumber(l, 2)); break; case LUA_TSTRING: m->luu[k] = std::string(lua_tostring(l, 2)); break; default: return luaL_error(l, "may.luu chỉ cất số, chữ, đúng sai"); }
    if (measureJson(m->luu) > 65536) { m->luu.remove(k); return luaL_error(l, "dữ liệu quá 64 KB"); }
    m->nho.clear(); serializeJson(m->luu, m->nho); return 0;
  }
  static int fGhim(lua_State* l) { luaL_checkstring(l, 1); lua_settop(l, 1); lua_pushliteral(l, "ghim"); lua_insert(l, 1); return fLuu(l); }  // chữ để ghim lên màn chờ, mỗi dòng một ý
  static int fDoc(lua_State* l) { auto* m = cua(l); const JsonVariant v = m->luu[luaL_checkstring(l, 1)]; if (v.is<bool>()) lua_pushboolean(l, v.as<bool>()); else if (v.is<long long>()) lua_pushinteger(l, v.as<long long>()); else if (v.is<double>()) lua_pushnumber(l, v.as<double>()); else if (v.is<const char*>()) lua_pushstring(l, v.as<const char*>()); else lua_pushvalue(l, 2); return 1; }
  static int fNgay(lua_State* l) { const Ngay n = homNay(); if (!n.co) { lua_pushnil(l); return 1; } lua_createtable(l, 0, 6); const auto d = [&](const char* k, int v) { lua_pushinteger(l, v); lua_setfield(l, -2, k); }; d("ngay", n.d); d("thang", n.m); d("nam", n.y); d("gio", n.gio); d("phut", n.phut); d("thu", n.thu); return 1; }
  static int fAm(lua_State* l) { int d, t; amLich(so(l, 1), so(l, 2), so(l, 3), d, t); lua_pushinteger(l, d); lua_pushinteger(l, t); return 2; }
  static int fTich(lua_State* l) { lua_pushinteger(l, lua_Integer(millis())); return 1; }
  static int fHen(lua_State* l) { auto* m = cua(l); const int ms = std::max(200, so(l, 1)); luaL_checktype(l, 2, LUA_TFUNCTION); luaL_unref(l, LUA_REGISTRYINDEX, m->henRef); lua_pushvalue(l, 2); m->henRef = luaL_ref(l, LUA_REGISTRYINDEX); m->henLuc = millis() + ms; return 0; }
  static int fIn(lua_State* l) { size_t n; const char* s = luaL_tolstring(l, 1, &n); LOG_INF("LUA", "%.200s", s); return 0; }

  // ---- gọi mã của công cụ; lỗi thì hiện ra màn, không làm sập máy
  bool chay(int soBien, int tra) {
    batDau = millis();
    if (lua_pcall(L, soBien, tra, 0) == LUA_OK) return true;
    const char* s = lua_tostring(L, -1); loi = s ? s : "không rõ"; lua_pop(L, 1); const size_t p = loi.find("]:"); if (p != std::string::npos) loi = "Dòng " + loi.substr(p + 2);
    LOG_ERR("LUA", "%s: %s", app.ten.c_str(), loi.c_str()); return false;
  }
  void goi(int ref, const std::function<int(lua_State*)>& dua = nullptr) { if (!L || !loi.empty()) return; lua_rawgeti(L, LUA_REGISTRYINDEX, ref); chay(dua ? dua(L) : 0, 0); if (tren() == this) veLai(); else canLai = true; }
  bool canLai = false;
  bool goiTen(const char* f, const std::function<int(lua_State*)>& dua, bool& kq) { if (!L || !loi.empty()) return false; if (lua_getglobal(L, f) != LUA_TFUNCTION) { lua_pop(L, 1); return false; } kq = false; if (chay(dua ? dua(L) : 0, 1)) { kq = lua_isnil(L, -1) || lua_toboolean(L, -1); lua_pop(L, 1); } else kq = true; return true; }

  void nap() {
    std::string ma, s; if (!docTep(app.tep, ma, 512 << 10)) { loi = "Không đọc được tệp"; return; }
    if (docTep(std::string(DULIEU) + "/" + tenDep(app.tep) + ".json", s)) { if (deserializeJson(luu, s)) luu.clear(); }
    if (!luu.is<JsonObject>()) luu.to<JsonObject>();
    L = lua_newstate(cap, this); if (!L) { loi = "Không đủ bộ nhớ"; return; }
    *static_cast<ManLua**>(lua_getextraspace(L)) = this;
    for (const luaL_Reg& r : {luaL_Reg{"_G", luaopen_base}, luaL_Reg{"string", luaopen_string}, luaL_Reg{"table", luaopen_table}, luaL_Reg{"math", luaopen_math}, luaL_Reg{"utf8", luaopen_utf8}}) { luaL_requiref(L, r.name, r.func, 1); lua_pop(L, 1); }
    for (const char* k : {"dofile", "loadfile", "load", "collectgarbage"}) { lua_pushnil(L); lua_setglobal(L, k); }
    static const luaL_Reg H[] = {{"chu", fChu}, {"chunhieu", fNhieu}, {"rongchu", fRong}, {"o", fO}, {"doan", fDoan}, {"tron", fTron}, {"hinh", fHinh}, {"qr", fQr}, {"nut", fNut}, {"velai", fVeLai}, {"bao", fBao}, {"lui", fLui}, {"go", fGo}, {"chon", fChon}, {"hoi", fHoi}, {"luu", fLuu}, {"doc", fDoc}, {"ghim", fGhim}, {"ngay", fNgay}, {"amlich", fAm}, {"tich", fTich}, {"hen", fHen}, {nullptr, nullptr}};
    lua_createtable(L, 0, 24); luaL_setfuncs(L, H, 0); lua_pushinteger(L, RONG); lua_setfield(L, -2, "rong"); lua_pushinteger(L, CAO); lua_setfield(L, -2, "cao"); lua_pushboolean(L, cd.trai); lua_setfield(L, -2, "taytrai"); lua_setglobal(L, "may");
    lua_pushcfunction(L, fIn); lua_setglobal(L, "print");
    lua_sethook(L, canhGio, LUA_MASKCOUNT, 20000);
    if (luaL_loadbufferx(L, ma.data(), ma.size(), ("=[" + app.ten + "]").c_str(), "t") != LUA_OK) { const char* e = lua_tostring(L, -1); loi = e ? e : "lỗi cú pháp"; lua_pop(L, 1); const size_t p = loi.find("]:"); if (p != std::string::npos) loi = "Dòng " + loi.substr(p + 2); LOG_ERR("LUA", "%s: %s", app.ten.c_str(), loi.c_str()); return; }
    if (chay(0, 0)) { lua_getglobal(L, "toanman"); toanMan = lua_toboolean(L, -1); lua_pop(L, 1); }
  }
  void ghiLai() { if (nho.empty()) return; if (!Storage.exists(DULIEU)) Storage.mkdir(DULIEU); ghiTep(std::string(DULIEU) + "/" + tenDep(app.tep) + ".json", nho); nho.clear(); }
  void vao() override { if (!L && loi.empty()) nap(); }
  void roi() override { ghiLai(); }
  ~ManLua() override { if (L) lua_close(L); }
  void nhip() override { if (henLuc && int32_t(millis() - henLuc) >= 0) { henLuc = 0; const int r = henRef; henRef = LUA_NOREF; goi(r); if (L) luaL_unref(L, LUA_REGISTRYINDEX, r); } }
  bool phim(Phim p, bool giu) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; bool kq; if (goiTen("phim", [&](lua_State* l) { lua_pushstring(l, p == Phim::SAU ? "sau" : "truoc"); lua_pushboolean(l, giu); return 2; }, kq)) { if (kq) veLai(); return true; } return false; }
  bool vuot(int h) override { static const char* T[] = {"trai", "phai", "len", "xuong"}; bool kq; if (goiTen("vuot", [&](lua_State* l) { lua_pushstring(l, T[h & 3]); return 1; }, kq) && kq) veLai(); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG);
    if (!toanMan || !loi.empty()) { tt(); dauNho(app.ten); }
    if (L && loi.empty()) {
      for (int r : nutRef) luaL_unref(L, LUA_REGISTRYINDEX, r); nutRef.clear();
      if (lua_getglobal(L, "ve") == LUA_TFUNCTION) { veDo = true; chay(0, 0); veDo = false; boCat(); } else { lua_pop(L, 1); loi = "Tệp không có hàm ve"; }
    }
    if (!loi.empty()) { xoaNut(); to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(app.ten); trong_(380, "thao", "Công cụ này gặp lỗi", loi); }
  }
};

struct ManTroChoi : ManHinh {
  std::vector<CongCu> v; int trang = 0; const char* ten() override { return "trochoi"; } void menu(MenuMan& m) override { m.ten = "Trò chơi"; m.phu = "Giữ tay vào một trò để bỏ"; m.them("cong", "Thêm trò", themCongCu); m.them("tai", "Nhận tệp", moNhanTep); } int tong() const { return std::max(1, (int(v.size()) + 7) / 8); }
  void vao() override { v.clear(); for (auto& c : dsCongCu()) if (c.tro) v.push_back(c); trang = std::min(trang, tong() - 1); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Trò chơi", "cong", [] { themCongCu(); });
    if (v.empty()) { trong_(400, "trochoi", "Chưa có trò chơi nào", "Chép tệp .lua vào thư mục CongCu trên thẻ, hoặc bấm dấu cộng."); return; }
    const int moi = tong() > 1 ? 8 : 10;
    for (int i = 0; i < moi && trang * 8 + i < int(v.size()); ++i) {
      const CongCu c = v[trang * 8 + i]; const O o{40 + (i % 2) * 310, 212 + (i / 2) * 196, 294, 180}; tron(o, 32, TRANG, 3); hinh(c.hinh.c_str(), o.x + 24, o.y + 20, 68, DEN, 1.9f);
      chu(o.x + 24, o.y + 92, catVua(c.ten, K34B, 250), K34B, DEN, TRAI, 0, 40); chu(o.x + 24, o.y + 130, catVua(c.phu, K30, 256), K30, DEN, TRAI, 0, 36); nut(o, [c] { moCongCuThem(c); }, [this, c] { boCongCu(c, [this] { vao(); veLai(); }); });
    }
    nutTrang(CAO - 145, trang, tong(), [this](int t) { trang = t; veLai(); });
  }
};
}  // namespace

std::vector<CongCu> dsCongCu() {
  std::vector<CongCu> r; std::vector<std::pair<std::string, std::string>> v;   // tên tệp, đường dẫn; chỗ cũ ở gốc thẻ vẫn đọc, trùng tên thì lấy bản ở đó vì mới chép vào
  for (const char* g : CONGCU) { std::vector<MucTM> x; lietKe(g, x, 200); for (const auto& m : x) if (!m.thuMuc && std::none_of(v.begin(), v.end(), [&](const auto& y) { return y.first == m.ten; })) v.push_back({m.ten, std::string(g) + "/" + m.ten}); }
  std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return xepTuNhien(a.first, b.first); });
  for (const auto& tepLua : v) {
    struct { const std::string& ten; } m{tepLua.first};
    if (m.ten.empty() || m.ten[0] == '.' || m.ten.size() < 5 || m.ten.substr(m.ten.size() - 4) != ".lua") continue;
    if (tenDep(m.ten) == "Đổi đơn vị") continue;  // từ 1.3.0 nằm trong Máy tính, thẻ cũ còn tệp thì không hiện trùng
    CongCu c; c.tep = tepLua.second; c.ten = tenHien(tenDep(m.ten)); c.hinh = "congcu"; std::string s(600, 0); { HalFile f; int n = 0; if (Storage.openFileForRead("LUA", c.tep, f)) { n = f.read(&s[0], s.size()); f.close(); } s.resize(n > 0 ? n : 0); }
    for (size_t i = 0; i < s.size() && !s.compare(i, 2, "--");) {  // khai báo: các dòng "-- khoá: giá trị" ở đầu tệp
      size_t e = s.find('\n', i); if (e == std::string::npos) break; std::string d = s.substr(i + 2, e - i - 2); i = e + 1; while (!d.empty() && uint8_t(d.back()) <= 32) d.pop_back(); while (!d.empty() && d[0] == ' ') d.erase(0, 1);
      const size_t h = d.find(':'); if (h == std::string::npos) continue; const std::string k = d.substr(0, h); std::string g = d.substr(h + 1); while (!g.empty() && g[0] == ' ') g.erase(0, 1);
      if (k == "ten") c.ten = g; else if (k == "phu") c.phu = g; else if (k == "hinh") c.hinh = g; else if (k == "nhom") c.tro = g == "tro choi";
    }
    r.push_back(c);
  }
  return r;
}
void moCongCuThem(const CongCu& c) { auto* m = new ManLua; m->app = c; mo(m); }
void moTroChoi() { mo(new ManTroChoi); }
void themCongCu() { hoiLai("Thêm công cụ, trò chơi", "Mỗi công cụ là một tệp .lua. Chép vào CaiThem/CongCu trên thẻ nhớ, hoặc gửi từ điện thoại qua Nhận tệp. Giữ vào ô của công cụ để bỏ.", "Mở Nhận tệp", [] { moNhanTep(); }); }
void boCongCu(const CongCu& c, std::function<void()> xong) { hoiLai("Bỏ " + c.ten + "?", "Tệp chuyển vào Thùng rác, giữ 30 ngày. Dữ liệu của công cụ vẫn còn, cài lại là dùng tiếp.", "Bỏ", [c, xong] { vaoThung(c.tep); if (xong) xong(); }); }
}  // namespace kg
