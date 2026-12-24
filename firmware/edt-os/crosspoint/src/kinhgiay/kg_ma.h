#pragma once
// Băm và mã hoá nhỏ gọn, không phụ thuộc thư viện: MD5 (đồng bộ KOReader), SHA-256, ChaCha20 (thẻ riêng tư).
#include <cstddef>
#include <cstdint>
#include <string>
namespace kg {
struct Md5 { uint32_t h[4]; uint64_t n = 0; uint8_t b[64]; Md5(); void them(const void* p, size_t c); std::string xong(); private: void khoi(const uint8_t* p); };
struct Sha256 { uint32_t h[8]; uint64_t n = 0; uint8_t b[64]; Sha256(); void them(const void* p, size_t c); void xong(uint8_t ra[32]); private: void khoi(const uint8_t* p); };
void hmacSha256(const void* khoa, size_t kn, const void* d, size_t n, uint8_t ra[32]);
// Dẫn khoá từ PIN: nhiều vòng HMAC để dò chậm.
void danKhoa(const std::string& pin, const uint8_t* muoi, size_t mn, int vong, uint8_t ra[32]);
struct ChaCha20 { uint32_t s[16]; uint8_t k[64]; uint32_t dem; uint64_t cho = ~0ull;
  ChaCha20(const uint8_t khoa[32], const uint8_t so[12]); void xor_(uint64_t viTri, uint8_t* p, size_t n); private: void khoi(uint32_t i); };
std::string hex(const uint8_t* p, size_t n);
std::string base64(const uint8_t* p, size_t n);
}  // namespace kg
