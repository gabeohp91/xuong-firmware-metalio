// Thử cách firmware giữ giờ với chip giờ giả. Dựng và chạy: python thu_gio.py
#include "HalClock.h"
#include <ctime>
unsigned long gMs = 0; static double sys_ = 0, chip_ = 0; static bool co = true, vl = false, stop = false, dung = false, hongSau = false; static int tuChoi = 0, loiDoc = 0;
static void troi(double s) { gMs += (unsigned long)(s * 1000); sys_ += s; if (!stop && !dung && !vl) chip_ += s; }
void delay(unsigned long ms) { troi(ms / 1000.0); }
time_t sysNow() { return (time_t)sys_; }
void sysSet(time_t t) { sys_ = (double)t; }
extern "C" int setenv(const char* k, const char* v, int) { return _putenv_s(k, v); }
static bool wasStop = false;
bool Rtc::begin() { wasStop = stop; stop = false; return co; }
bool Rtc::wasStopped() const { return wasStop; }
bool Rtc::now(DateTime& o) { if (loiDoc > 0) { --loiDoc; return false; } if (vl) return false; time_t t = (time_t)chip_; tm x = *gmtime(&t); o = {uint16_t(x.tm_year + 1900), uint8_t(x.tm_mon + 1), uint8_t(x.tm_mday), uint8_t(x.tm_hour), uint8_t(x.tm_min), uint8_t(x.tm_sec), 0}; return true; }
bool Rtc::set(const DateTime& d) { if (tuChoi > 0) { --tuChoi; return false; } tm x{}; x.tm_year = d.year - 1900; x.tm_mon = d.month - 1; x.tm_mday = d.day; x.tm_hour = d.hour; x.tm_min = d.minute; x.tm_sec = d.second; chip_ = (double)_mkgmtime(&x); vl = false; return true; }
static const double T = 1798118400;  // 2026-12-24 20:00 giờ Việt Nam là 13:00 UTC
static int loi = 0;
static void xem(const char* ten, bool ok) { printf("  %s %s\n", ok ? "ĐẠT " : "LỖI ", ten); loi += !ok; }
static HalClock* C; static double that = 0;
static void moMay(const char* ten, double sys, double chip) { printf("%s\n", ten); delete C; C = new HalClock; gMs = 100; sys_ = sys; chip_ = chip; vl = dung = false; tuChoi = loiDoc = 0; co = true; }
static void chay(double s) { for (double i = 0; i < s; i += 1) { troi(1); that += 1; C->tick(); } }
static double lech(double muon) { time_t t; return C->utcNow(t) ? (double)t - muon : 1e9; }
int main() {
  moMay("1. Tắt nguồn rồi mở, chip chạy tốt", 0, T); C->begin(); chay(90); xem("giờ lấy từ chip, chạy tiếp", lech(T + 90) > -3 && lech(T + 90) < 3);
  moMay("2. Chip bị dừng (STOP) ở 18:15, có giờ mạng", 0, T - 6300); stop = true; C->begin(); { time_t t; xem("không hiện giờ cũ", !C->utcNow(t)); }
  chay(8); C->setUtc((time_t)T); { double lon = 0; for (int i = 0; i < 400; ++i) { chay(1); double l = lech(T + i + 1); if (l < 0) l = -l; if (l > lon) lon = l; } xem("sau khi lấy giờ mạng, 400 giây không lần nào nhảy lùi", lon <= 2); } xem("chip đã giữ giờ mới", chip_ > T + 390);
  moMay("3. Chip đứng yên mà không báo cờ, vừa có điện", 0, T - 6300); dung = true; C->begin(); chay(8); { time_t t; xem("phát hiện chip đứng, bỏ giờ cũ", !C->utcNow(t)); }
  C->setUtc((time_t)T); chay(300); xem("giờ mạng không bị chip kéo lùi", lech(T + 300) > -3 && lech(T + 300) < 3);
  moMay("4. Mở lại máy (không mất điện), chip giữ giờ cũ", T, T - 6300); C->begin(); xem("dùng giờ đang chạy", lech(T) > -2 && lech(T) < 2); chay(30); xem("chip được ghi lại", chip_ > T);
  moMay("5. Đứng yên trong khoảng 10 phút, mở lại máy", T, T - 300); dung = true; C->begin(); chay(10); xem("trả về giờ hệ thống", lech(T + 10) > -3 && lech(T + 10) < 3);
  moMay("6. Bus bận, ghi chip hỏng 7 lần", T, T); C->begin(); chay(8); tuChoi = 7; C->setUtc((time_t)T + 5000); xem("giờ đúng ngay cả khi chưa ghi được", lech(T + 5000) < 2); chay(40); xem("tự ghi lại được", chip_ > T + 5000);
  moMay("7. Chip mất điện (VL), chưa có giờ", 0, 0); vl = true; C->begin(); chay(20); { time_t t; xem("không bịa giờ", !C->utcNow(t)); } C->setUtc((time_t)T); chay(100); xem("đặt xong thì chạy", lech(T + 100) > -3 && lech(T + 100) < 3);
  moMay("8. Lỗi đọc chập chờn", 0, T); C->begin(); { double lon = 0; for (int i = 0; i < 600; ++i) { loiDoc = i % 4; chay(1); double l = lech(T + i + 1); if (l < 0) l = -l; if (l > lon) lon = l; } xem("giờ không nhảy, không mất số", lon <= 2); }
  moMay("9. Ngủ sâu 8 giờ, giờ hệ thống trôi 4 phút", T - 240, T); C->begin(); chay(10); xem("tin chip", lech(T + 10) > -3 && lech(T + 10) < 3);
  moMay("10. Không có chip", 0, 0); co = false; C->begin(); chay(70); C->setUtc((time_t)T); chay(100); xem("vẫn chạy bằng giờ mạng", lech(T + 100) > -3 && lech(T + 100) < 3);
  printf(loi ? "HỎNG %d\n" : "ĐẠT TẤT CẢ\n", loi); return loi != 0;
}
