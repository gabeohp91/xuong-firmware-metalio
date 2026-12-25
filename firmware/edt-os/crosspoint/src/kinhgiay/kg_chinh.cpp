// Khởi động, vòng lặp, ngủ và tắt máy của EDT-OS.
#include <Arduino.h>
#include <BoardConfig.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <Logging.h>
#include <WiFi.h>
#ifdef SIMULATOR
#include "SimBridge.h"
#else
#include <BatteryMonitor.h>
#include <esp_heap_caps.h>
#include <esp_wifi.h>
#include <sys/time.h>
#include "platform/FirmwareGuard.h"
#endif

#include "kg_anhnho.h"
#include "kg_app.h"
#include "kg_congcu.h"
#include "kg_loa.h"
#include "kg_bt.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_truyen.h"

#ifndef SIMULATOR
#include <SDCardManager.h>
#endif

namespace kg {
const MucPin MUC_PIN[3] = {
    {"Nhanh", "Dựng sẵn cả trang sau và trang trước, gạch chân câu đang nghe, Wi-Fi luôn nối. Hao pin nhất.", 10, 120, 0, 10000, 2, true, true, 2},
    {"Cân bằng", "Dựng sẵn trang sau, gạch chân câu đang nghe, Wi-Fi nghỉ sau 2 phút. Hợp dùng hằng ngày.", 5, 15, 120, 3000, 1, true, true, 1},
    {"Bền", "Dựng sẵn trang sau, không gạch câu đang nghe, Wi-Fi nghỉ sau 30 giây, máy sớm tắt hẳn.", 2, 3, 30, 1000, 1, false, false, 0}};
int mucDung() {
  static int m = -1; static unsigned long luc = 0;
  if (m < 0 || millis() - luc > 1000) { luc = millis(); const int p = pinPt(); m = pinSac() ? 0 : p >= 0 && p <= PIN_YEU ? 2 : 3; }
  return m == 3 ? cd.mucPin : m;
}
extern const uint8_t NEN_NUI[], NEN_SONG[], NEN_TRE[];
extern const uint32_t NEN_NUI_N, NEN_SONG_N, NEN_TRE_N;

bool napHinhNen() {
  Anh a;
  bool ok = false;
  if (cd.hinhNen == 3 && !cd.anhNen.empty()) {  // ảnh rất dài hoặc rất rộng thì bản phủ kín quá nặng: giải vừa khung rồi phóng lên
    NguonTep g; std::string l;
    ok = g.mo(cd.anhNen) && (giaiAnh(g, MAN_W, MAN_H, a, true, nullptr, &l) || (l == "Thiếu bộ nhớ" && giaiAnh(g, MAN_W, MAN_H, a))) && datNen(std::move(a), true);
    if (ok) return true;
    LOG_ERR("NEN", "khong mo duoc anh nen: %s", l.c_str());
  }
  const bool cua = cd.hinhNen != 3;
  {
    const uint8_t* p[] = {NEN_NUI, NEN_SONG, NEN_TRE}; const uint32_t n[] = {NEN_NUI_N, NEN_SONG_N, NEN_TRE_N};
    const int i = cd.hinhNen < 3 ? cd.hinhNen : 0;
    NguonNho g(p[i], n[i]);
    ok = giaiAnh(g, MAN_W, MAN_H, a, true);
  }
  return ok && datNen(std::move(a)) && cua;
}
// Đặt ảnh của người dùng làm nền. Ảnh không mở được thì giữ nền cũ và trả false.
bool datAnhNen(const std::string& d) {
  const int h = cd.hinhNen; const std::string c = cd.anhNen;
  cd.hinhNen = 3; cd.anhNen = d;
  if (napHinhNen()) { cd.giay = false; hoanCaiDat(); return true; }  // Giấy trắng thì che mất ảnh vừa chọn
  cd.hinhNen = h; cd.anhNen = c; napHinhNen(); return false;
}

// Đèn theo giờ: tối ấm hơn, khuya mờ, sáng tắt. Chỉ chỉnh lúc sang khung giờ mới, người dùng vẫn đổi lại được.
static void denTheoGio() {
  static int cu = -1;
  const Ngay n = homNay();
  if (!n.co) return;
  const int k = n.gio >= 23 || n.gio < 5 ? 2 : n.gio >= 19 ? 1 : n.gio >= 7 && n.gio < 17 ? 3 : 0;
  if (cu == k) return;
  const bool dau = cu < 0; cu = k;
  if (dau) return;
  if (k == 1 && cd.denToi) cd.am = std::max(cd.am, 8);
  else if (k == 2 && cd.denKhuya) { cd.am = 10; cd.sang = std::min(cd.sang, 2); }
  else if (k == 3 && cd.denSang) cd.sang = 0;
  else return;
  hoanCaiDat();
  if (!ngu()) apDen();
}

// Dòng pin theo việc đang làm, để biết pin đi đâu mà không cần đồng hồ đo. Mỗi lần tắt máy ghi một dòng ra thẻ.
static struct { double tong = 0; uint32_t n = 0; } dong[3];
int dongPin(int i) { return dong[i].n >= 6 ? int(dong[i].tong / dong[i].n + 0.5) : 0; }
static void ghiDongPin() {
  std::string s, d;
  static const char* const T[3] = {"dùng", "màn chờ", "Wi-Fi"};
  for (int i = 0; i < 3; ++i) if (dongPin(i)) d += std::string(", ") + T[i] + " " + std::to_string(dongPin(i)) + " mA trong " + std::to_string(dong[i].n / 6) + " phút";
  if (d.empty()) return;
  const Ngay n = homNay(); char dau[48]; snprintf(dau, sizeof(dau), "%02d/%02d %02d:%02d, còn %d%%", n.d, n.m, n.gio, n.phut, pinPt());
  const char* t = "/.may/nhatky/pin.txt"; docTep(t, s, 60000); s += dau + d + "\n";
  if (s.size() > 20000) s.erase(0, s.find('\n', s.size() - 15000) + 1);
  ghiTep(t, s);
}

void ngatMay(bool pinCan) {
  HalPowerManager::Lock khoa;
  LOG_INF("KG", "tat may%s", pinCan ? " vi pin can" : "");
#ifndef SIMULATOR
  fwguard::confirmIfRunning();
#endif
  cd.moLai.clear();
  for (int i = 0; i < soMan(); ++i) if (const std::string d = manThu(i)->dangMo(); !d.empty() && !trongKhoa(d)) cd.moLai = d;
  hoanCaiDat();
  if (tren()) tren()->roi();
  nghe::tat();
  ghiDongPin();
  moKhoaTam(false);  // màn chờ không được lộ thứ đã khoá
  Frontlight.setOn(false);
  luuCaiDatNeuCan(true);
  mang::tatWifi();
  datHuong(cd.xoay == 2 ? 2 : 0); xoaNut(); boCat();
  if (pinCan) {
    to({0, 0, RONG, CAO}, TRANG);
    hinh("pin", 252, 420, 180, DEN, 1.4f);
    chu(0, 630, "Pin đã cạn", KieuNet{SS7, 56}, DEN, GIUA, RONG, 70);
    chuNhieu(60, 720, "Cắm sạc vài phút rồi giữ phím Nguồn để mở máy. Chỗ đang đọc đã lưu.", K34, 564, 46, 4, GIUA);
  } else veManCho(true);
  dayRa(SACH);
  choMan();
  halTiltSensor.deepSleep();
  display.deepSleep();
  Storage.prepareForDeepSleep();
  powerManager.startDeepSleep(gpio, false);
}

namespace {
struct ManCho : ManHinh {
  unsigned long luc = millis();
  int ngay = -1;
  bool thu = false;   // xem thử từ Cài đặt: chạm là đóng
  const char* ten() override { return "cho"; }
  Day kieu() override { return SACH; }
  void vao() override { Frontlight.setOn(false); mang::guiHen(); if (!mang::dangNhan() && !mang::conHen()) mang::tatWifi(); if (!nghe::dangPhat()) bt::ngat(); luuCaiDatNeuCan(true); ngay = homNay().d; }
  void roi() override { apDen(); danhThuc(); mang::hoanNoi(300); bt::hoanNoi(1500); }
  void ve() override { veManCho(); if (!khoaCho()) nut({0, 0, RONG, CAO}, [] { moKhoaCho(); }); }
  void nhip() override {
    if (nghe::dangPhat()) { luc = millis(); return; }
    if (cd.kieuCho == 3 && homNay().d != ngay) { ngay = homNay().d; veLai(XAM); }  // tờ lịch sang ngày mới
    if (millis() - luc > (mang::dangNhan() ? std::max(120, cd.tatSau) : cd.tatSau) * 60000ul) ngatMay(false);  // đang nhận tệp thì đừng tắt giữa chừng
  }
};
}  // namespace
bool ngu() { return tren() && !strcmp(tren()->ten(), "cho"); }
bool khoaCho() { return ngu() && cd.moCho < 2 && !static_cast<ManCho*>(tren())->thu; }
bool hoiMoCho() { ManHinh* d = manThu(soMan() - 2); return d && !strcmp(tren()->ten(), "mapin") && !strcmp(d->ten(), "cho"); }
void moKhoaCho() {
  if (!ngu()) return;
  if (cd.moCho == 1 && !static_cast<ManCho*>(tren())->thu && !biMat("pin").empty()) moBangPin("Mở máy", [] { if (ngu()) lui(); });
  else lui();
}
void xemCho() { if (ngu()) return; auto* m = new ManCho; m->thu = true; mo(m); }
void moCho(bool tatHan) { if (tatHan) ngatMay(false); else if (!ngu()) { khoaLai(); mo(new ManCho); } }

// Mở máy là dùng ngay mục lục cũ. Sau đó, lúc máy rảnh ở màn chính, soát lại thẻ một lần để thấy tệp vừa chép bằng máy tính.
static bool canSoat = false;
static void soatThe() {
  canSoat = false;
  std::vector<MucTM> goc;
  if (!lietKe("/", goc) || goc.empty()) return;  // thẻ đang lỗi thì giữ mục lục cũ
  const auto dem = [] { int n = 0; for (const auto* v : {&tv.truyen, &tv.taiLieu, &tv.nghe}) for (const Bo& b : *v) n += int(b.tap.size()); return n; };
  const auto dau = [] { std::string s; for (const Gan& g : gan) s += g.duong + "\n"; return s; };
  const int cu = dem(); const unsigned long t = millis(); const std::string g0 = dau();
  const bool doi = quetThe();
  { const unsigned long t1 = millis(); uint64_t tong = 0, dung = 0; const bool duoc = theDung(tong, dung); LOG_INF("KG", "dung luong the: %s, tong %u MB, da dung %u MB, dem %lu ms", duoc ? "doc duoc" : "HONG", unsigned(tong >> 20), unsigned(dung >> 20), millis() - t1); }
  if (dau() != g0) { layONha(); veLai(); }  // sách đang đọc đã bị xoá hay chuyển chỗ
  if (!doi) { LOG_INF("KG", "soat the: khong doi, %lu ms", millis() - t); return; }
  const int n = dem() - cu;
  LOG_INF("KG", "soat the: doi, %lu ms", millis() - t);
  layONha(); veLai(); bao(n > 0 ? "Thấy thêm " + std::to_string(n) + " tệp mới trên thẻ" : "Đã cập nhật danh sách trên thẻ");
}

void nhipNguon() {
  static unsigned long phut = 0, nho = 0;
  const unsigned long nay = millis();
#ifndef SIMULATOR
  if (!manBan()) fwguard::tick(true);  // ghi flash làm hỏng khung đang quét
  static bool bao1 = true;
  if (bao1 && nay > 3000 && !ngu() && !hoiMoCho()) { bao1 = false; if (fwguard::takeRollbackNotice()) { nhatKy("Bản mới lỗi, máy đã tự quay về bản trước"); hoiLai("Đã quay về bản trước", "Bản vừa cài gặp lỗi khi chạy nên máy tự quay về bản cũ. Truyện và chỗ đọc không mất.", "Đã rõ", nullptr, "Đóng"); } }
  if (gpio.isBatteryEmpty()) { ngatMay(true); return; }
  static unsigned long doDong = 0;
  if (nay - doDong > 10000 && !manBan() && nhanRoi() > 1000) {
    doDong = nay; int mA = 0; static const BatteryMonitor pin;
    if (!pinSac() && pin.readCurrentMa(mA) && mA < 0) { auto& d = dong[WiFi.getMode() != WIFI_OFF ? 2 : ngu() ? 1 : 0]; d.tong -= mA; ++d.n; }
  }
  static bool dungLuong = true;
  if (dungLuong) dungLuong = BatteryMonitor::loadDesignCapacity();
#endif
  if (canSoat && nay > 2500 && nhanRoi() > 1200 && tren() && !strcmp(tren()->ten(), "nha")) soatThe();
  if (nay - phut > 5000) { phut = nay; denTheoGio(); }
  luuCaiDatNeuCan();
  // Không chạm thì vào màn chờ; phát nhạc, nhận tệp hay cắm ổ USB thì chờ xong.
  if (hoiMoCho() && nhanRoi() > 20000) lui();  // bấm nhầm phím Nguồn: về lại màn chờ
  if (!ngu() && !mang::dangNhan() && !(tren() && tren()->thucLau()) && nhanRoi() > cd.ngu * 60000ul) moCho(false);
  if (nay - nho > 30000) {
    nho = nay;
#ifndef SIMULATOR
    LOG_INF("MEM", "RAM trong %u, thap nhat %u; PSRAM %u, khoi lon nhat %u", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
            unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));
#endif
  }
}

void khoiDongMay() {
  docCaiDat();
  apDen();
  taoThuMuc();
  docGan();
  mang::docTroi();
  canSoat = docMucLuc();
  napHinhNen();
  napPhongThe();
  nghe::datLoa(cd.loa);
  veNha();
  if (!cd.moLai.empty()) {  // xoá trước khi mở: cuốn nào làm máy sập thì lần sau vào thẳng màn chính
    const std::string d = cd.moLai; cd.moLai.clear(); luuCaiDat();
    if (Storage.exists(d.c_str()) && !biKhoa(d)) moTepBatKy(d);
  }
  if (cd.moCho == 1 && !biMat("pin").empty()) { mo(new ManCho); moKhoaCho(); }  // tắt rồi bật lại cũng phải qua mã PIN
  veNgay(SACH);
  donRac(false);
  saoLuuCaiDat();
  bt::hoanNoi(4000);
  if (!mucLucSan()) { dangLam("Đang đọc thẻ lần đầu…"); quetThe([](int n) { dangLam("Đang đọc thẻ, " + std::to_string(n) + " tệp…"); }); layONha(); veLaiKieuMan(); }
}
static bool coThe = false;
static void manLoiThe() {
  boCat(); to({0, 0, RONG, CAO}, TRANG);
  const char *t = "Chưa đọc được thẻ nhớ", *m = "Tắt máy, rút thẻ ra lắp lại cho khít rồi mở máy. Nếu vẫn vậy, thử thẻ trên máy tính.";
#ifndef SIMULATOR
  using L = SDCardManager::StartupError;
  switch (SDCardManager::getInstance().startupError()) {
    case L::CardNotDetected: t = "Không thấy thẻ nhớ"; m = "Tắt máy, lắp thẻ vào cho khít rồi mở máy."; break;
    case L::VolumeMountFailed: t = "Thẻ sai định dạng"; m = "Máy thấy thẻ nhưng không đọc được kiểu định dạng này. Chép dữ liệu ra máy tính, định dạng lại thẻ thành exFAT hoặc FAT32, rồi chép vào."; break;
    case L::CardCommunicationFailure: t = "Thẻ đọc bị lỗi"; m = "Máy thấy thẻ nhưng đọc giữa chừng thì lỗi. Tắt máy, lắp lại thẻ. Vẫn vậy thì chép dữ liệu ra và thay thẻ khác."; break;
    default: break;
  }
#endif
  hinh("the", 252, 340, 180, DEN, 1.4f);
  chu(0, 550, t, KieuNet{SS7, 48}, DEN, GIUA, RONG, 60);
  chuNhieu(60, 630, m, K34, 564, 46, 6, GIUA);
  dayRa(SACH);
}
bool theSan() { return coThe; }
}  // namespace kg

#ifndef SIMULATOR
SET_LOOP_TASK_STACK_SIZE(28 * 1024);
#endif

void setup() {
#ifndef SIMULATOR
  BoardConfig::holdPowerRails();
  fwguard::begin();
  if (esp_reset_reason() == ESP_RST_DEEPSLEEP && !freeink::metalioplus::powerKeyHeld()) {
    fwguard::keepTrial();
    powerManager.sleepOnExpanderKey();
  }
#endif
  // Chuỗi và mảng nhỏ của tài liệu nằm ở PSRAM, giữ RAM trong cho Wi-Fi và màn hình.
#ifndef SIMULATOR
  heap_caps_malloc_extmem_enable(128);
#endif
  Serial.begin(115200);
#if LOG_SERIAL_HAS_TX_TIMEOUT
  logSerial.setTxTimeoutMs(1);
#endif
  HalSystem::begin();
  const bool sap = HalSystem::isRebootFromPanic();
  gpio.begin();
  powerManager.begin();
#ifndef SIMULATOR
  if (BoardConfig::ACTIVE.wifiMaxTxPower != 0) {
    const auto gioiHan = [](arduino_event_id_t, arduino_event_info_t) { esp_wifi_set_max_tx_power(static_cast<int8_t>(BoardConfig::ACTIVE.wifiMaxTxPower)); };
    WiFi.onEvent(gioiHan, ARDUINO_EVENT_WIFI_STA_START);
  }
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { esp_wifi_set_ps(WIFI_PS_NONE); esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N); }, ARDUINO_EVENT_WIFI_STA_START);
  // Giữ Giảm 3 giây lúc mở máy: về bản firmware trước, không cần màn hay thẻ.
  if (gpio.isPressed(HalGPIO::BTN_DOWN)) {
    const unsigned long tu = millis();
    while (gpio.isPressed(HalGPIO::BTN_DOWN) && millis() - tu < 3000) { delay(20); gpio.update(); }
    if (gpio.isPressed(HalGPIO::BTN_DOWN) && fwguard::switchToPrevious()) { delay(50); ESP.restart(); }
  }
#endif
  halTiltSensor.begin();
  halClock.begin();
  halClock.setTimezone("ICT-7");
  LOG_INF("KG", "EDT-OS %s", CROSSPOINT_VERSION);
  kg::coThe = Storage.begin();
  if (kg::coThe) HalSystem::checkPanic();
  Frontlight.begin(20, 60, false);
  display.begin(false);
  if (!kg::moVe() || !kg::moChu()) { LOG_ERR("KG", "khong du bo nho cho khung ve"); return; }
  if (!kg::coThe) { kg::manLoiThe(); return; }
  kg::loa::giuCho();
#ifndef SIMULATOR
  // Trình điều khiển đã lấy xong phần của mình. Từ đây mọi mẩu nhỏ cũng ra PSRAM: một cuốn EPUB nhiều chương có hàng chục nghìn mẩu, để ở RAM trong thì lúc mở sách cạn còn 3 KB.
  heap_caps_malloc_extmem_enable(0);
#endif
  kg::khoiDongMay();
#ifdef KG_LOG_ROM
  // Máy ảo không có Wi-Fi: tệp này cho biết phải chiếm bớt tới khi RAM trong chỉ còn chừng đó KB, như máy thật lúc bật Wi-Fi.
  if (std::string t; kg::docTep("/.may/tam/an_ram.txt", t)) {
    constexpr uint32_t LOAI = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA; const size_t con = size_t(atoi(t.c_str())) << 10;
    while (heap_caps_get_free_size(LOAI) > con && heap_caps_malloc(1024, LOAI)) {}
    LOG_INF("BN", "da chiem, RAM trong con %u, khoi lon nhat %u", unsigned(heap_caps_get_free_size(LOAI)), unsigned(heap_caps_get_largest_free_block(LOAI)));
  }
#endif
  if (sap) { kg::nhatKy("Máy tự khởi động lại vì lỗi, xem tệp crash_report trên thẻ"); }
}

#ifndef SIMULATOR
extern "C" volatile uint32_t freeink_panel_power_failures;
// Nguồn tấm nền không lên thì màn đứng im, không vẽ được lời báo: nháy đèn ba lần, ghi nhật ký rồi thử vẽ lại.
static void xemNguonMan() {
  static uint32_t cu = 0; static int lan = 0; static unsigned long den = 0, soat = 0;  // den: lúc vẽ lại, soat: lúc coi như đã lành
  const uint32_t n = freeink_panel_power_failures; const unsigned long nay = millis();
  if (n != cu) {
    cu = n; soat = 0;
    kg::huyHoan();   // màn không có nguồn thì lượt làm mịn cũng hỏng, chỉ phí một lần tự thử lại
    if (!lan) kg::nhatKy("Nguồn màn hình không lên, hình không vẽ được");
    static const uint16_t CHO[3] = {1500, 5000, 15000};
    if (lan < 3) { for (int i = 0; i < 3; ++i) { Frontlight.setBrightness(40); Frontlight.setOn(true); delay(160); Frontlight.setOn(false); delay(160); } kg::apDen(); den = millis() + CHO[lan++]; }
    else soat = nay + 60000;   // thôi tự thử; một phút không hỏng nữa thì tính lại từ đầu
  } else if (den && nay > den) { den = 0; soat = nay + 4000; LOG_INF("KG", "ve lai sau loi nguon man, lan %d", lan); kg::veLai(kg::SACH); }
  else if (soat && nay > soat) { soat = 0; lan = 0; kg::nhatKy("Màn hình đã vẽ lại được"); kg::bao("Màn hình vừa mất nguồn, đã vẽ lại"); }
}
#endif

#ifndef SIMULATOR
// Máy ảo tìm ba số đầu trong RAM rồi xem số cuối có tăng không, để biết vòng lặp chính còn chạy.
extern "C" { volatile uint32_t edtNhip[4] = {0x45445431, 0x4E484950, 0x9A3C5EF1, 0}; }
#endif

void loop() {
#ifndef SIMULATOR
  edtNhip[3] = edtNhip[3] + 1;
#endif
  gpio.update();
  if (!kg::coThe) {
#ifndef SIMULATOR
    fwguard::tick(true);
#endif
    if (gpio.wasReleased(HalGPIO::BTN_POWER)) { display.deepSleep(); powerManager.startDeepSleep(gpio, false); }
    delay(20);
    return;
  }
#ifdef SIMULATOR
  // Xưởng firmware bảo mở một công cụ vừa chép vào thẻ; đang mở thì đóng rồi nạp lại.
  if (std::string t; sim_bridge::takeToolToOpen(t)) {
    kg::veNha();
    bool co = false; for (const auto& c : kg::dsCongCu()) if (kg::tenCuoi(c.tep) == kg::tenCuoi(t)) { kg::moCongCuThem(c); co = true; break; }
    if (!co) LOG_ERR("LUA", "khong thay %s", t.c_str());
  }
#endif
  kg::vongLap();
  kg::nghe::nhip();
  kg::mang::nhip();
  kg::bt::nhip();
  halClock.tick();
  kg::nhipNguon();
#ifndef SIMULATOR
  xemNguonMan();
#endif
  const bool usb = kg::tren() && !strcmp(kg::tren()->ten(), "ousb");  // chép tệp qua cáp: giữ xung cao
  const bool ranh = !usb && kg::nhanRoi() > kg::MUC_PIN[kg::mucDung()].ranh && !kg::dangQuet() && !kg::nhoBan() && !kg::nghe::dangPhat() && !kg::mang::dangNoi();
  powerManager.setPowerSaving(ranh);
  if (kg::nhanRoi() > 400) display.controllerIdle();
#if defined(KG_LOG_ROM) && !defined(SIMULATOR)
  static unsigned long lucSo = 0;
  if (millis() - lucSo > 3000) { lucSo = millis(); LOG_INF("BN", "trong %u it nhat %u, ngoai %u, ngan xep con %u", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), unsigned(uxTaskGetStackHighWaterMark(nullptr))); }
#endif
  delay(ranh ? 20 : 4);
}
