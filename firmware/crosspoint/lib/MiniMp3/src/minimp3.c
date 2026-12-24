/* Một đơn vị dịch duy nhất chứa phần thân của minimp3 (CC0). Chỉ MP3 (lớp III), không SIMD: ESP32-S31 không có
 * SSE/NEON, và máy tính chạy cùng đường mã với máy thật khi thử. */
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"
