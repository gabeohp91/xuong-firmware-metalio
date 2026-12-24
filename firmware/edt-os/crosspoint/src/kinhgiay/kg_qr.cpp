#include "kg_qr.h"

#include <qrcode.h>

#include <algorithm>

namespace kg {
bool veQr(const O& o, const std::string& t) {
  if (t.empty()) return false;
  // sức chứa kiểu byte, mức sửa lỗi M rồi L, theo từng phiên bản
  static const uint16_t M[41] = {0, 14, 26, 42, 62, 84, 106, 122, 152, 180, 213, 251, 287, 331, 362, 412, 450, 504, 560, 624, 666, 711, 779, 857, 911, 997, 1059, 1125, 1190, 1264, 1370, 1452, 1538, 1628, 1722, 1809, 1911, 1989, 2099, 2213, 2331};
  static const uint16_t L[41] = {0, 17, 32, 53, 78, 106, 134, 154, 192, 230, 271, 321, 367, 425, 458, 520, 586, 644, 718, 792, 858, 929, 1003, 1091, 1171, 1273, 1367, 1465, 1528, 1628, 1732, 1840, 1952, 2068, 2188, 2303, 2431, 2563, 2699, 2809, 2953};
  int v = 0, ecc = ECC_MEDIUM;
  for (int i = 1; i <= 20 && !v; ++i) if (t.size() <= M[i]) v = i;
  if (!v) { ecc = ECC_LOW; for (int i = 1; i <= 40 && !v; ++i) if (t.size() <= L[i]) v = i; }
  if (!v) return false;
  // mã đặt chỗ hẹp: bớt sửa lỗi để ô vuông to hơn, máy quét dễ bắt hơn
  if (ecc == ECC_MEDIUM) { const int w = std::min(o.w, o.h); int l = v; for (int i = 1; i < v; ++i) if (t.size() <= L[i]) { l = i; break; } if (w / (4 * v + 25) < 6 && w / (4 * l + 25) > w / (4 * v + 25)) { v = l; ecc = ECC_LOW; } }
  std::vector<uint8_t> b(qrcode_getBufferSize(v));
  QRCode q;
  if (qrcode_initBytes(&q, b.data(), v, ecc, reinterpret_cast<uint8_t*>(const_cast<char*>(t.data())), uint16_t(t.size())) != 0) return false;
  const int T = q.size + 8, px = std::min(o.w, o.h) / T;
  if (px < 2) return false;
  to(o, TRANG);
  const int x0 = o.x + (o.w - q.size * px) / 2, y0 = o.y + (o.h - q.size * px) / 2;
  for (int y = 0; y < q.size; ++y) for (int x = 0; x < q.size; ++x) if (qrcode_getModule(&q, x, y)) to({x0 + x * px, y0 + y * px, px, px}, DEN);
  return true;
}
bool veVach128(const O& o, const std::string& t) {
  static const char* C[107] = {"212222","222122","222221","121223","121322","131222","122213","122312","132212","221213","221312","231212","112232","122132","122231","113222","123122","123221","223211","221132","221231","213212","223112","312131","311222","321122","321221","312212","322112","322211","212123","212321","232121","111323","131123","131321","112313","132113","132311","211313","231113","231311","112133","112331","132131","113123","113321","133121","313121","211331","231131","213113","213311","213131","311123","311321","331121","312113","312311","332111","314111","221411","431111","111224","111422","121124","121421","141122","141221","112214","112412","122114","122411","142112","142211","241211","221114","413111","241112","134111","111242","121142","121241","114212","124112","124211","411212","421112","421211","212141","214121","412121","111143","111341","131141","114113","114311","411113","411311","113141","114131","311141","411131","211412","211214","211232","2331112"};
  std::vector<int> m;
  const bool so = t.size() >= 4 && t.size() % 2 == 0 && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; });
  if (so) { m.push_back(105); for (size_t i = 0; i < t.size(); i += 2) m.push_back((t[i] - '0') * 10 + t[i + 1] - '0'); }
  else { m.push_back(104); for (uint8_t c : t) { if (c < 32 || c > 126) return false; m.push_back(c - 32); } }
  if (m.size() < 2) return false;
  int s = m[0]; for (size_t i = 1; i < m.size(); ++i) s += int(i) * m[i];
  m.push_back(s % 103); m.push_back(106);
  const int n = int(m.size() - 1) * 11 + 13, px = o.w / (n + 20);
  if (px < 2) return false;
  to(o, TRANG);
  int x = o.x + (o.w - n * px) / 2;
  for (int k : m) { bool d = true; for (const char* p = C[k]; *p; ++p, d = !d) { const int w = (*p - '0') * px; if (d) to({x, o.y, w, o.h}, DEN); x += w; } }
  return true;
}
}  // namespace kg
