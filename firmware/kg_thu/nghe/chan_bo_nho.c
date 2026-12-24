// Bắt đọc ghi quá khối nhớ trên máy tính: malloc từ 4 KB trở lên đặt sát một trang cấm, chạm là chương trình chết.
// Dùng kèm -Wl,--wrap=malloc,--wrap=free (gói g++ ucrt64 không có AddressSanitizer).
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>
void* __real_malloc(size_t);
void __real_free(void*);
size_t chanDangCap, chanDinh;  // byte khối lớn đang cấp và đỉnh
#define SO 256
static struct { void* p; void* goc; size_t n; } bang[SO];
void* __wrap_malloc(size_t n) {
  if (n < 4096) return __real_malloc(n);
  for (int i = 0; i < SO; i++) {
    if (bang[i].p) continue;
    size_t a = (n + 15) & ~(size_t)15, t = (a + 4095) & ~(size_t)4095;
    uint8_t* g = VirtualAlloc(NULL, t + 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD cu;
    if (!g) return NULL;
    memset(g, 0xA5, t);
    VirtualProtect(g + t, 4096, PAGE_NOACCESS, &cu);
    bang[i].goc = g; bang[i].n = n; bang[i].p = g + t - a;
    chanDangCap += n; if (chanDangCap > chanDinh) chanDinh = chanDangCap;
    return bang[i].p;
  }
  return NULL;
}
void __wrap_free(void* p) {
  if (p) for (int i = 0; i < SO; i++) if (bang[i].p == p) {
    chanDangCap -= bang[i].n; bang[i].p = NULL;
    VirtualFree(bang[i].goc, 0, MEM_RELEASE);
    return;
  }
  __real_free(p);
}
