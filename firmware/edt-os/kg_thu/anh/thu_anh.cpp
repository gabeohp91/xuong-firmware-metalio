// thu_anh vao.jpg ra.pgm W H phu: giải ảnh bằng đúng kg_anh.cpp của firmware
#include <cstdio>
#include "kg_chung.h"
int main(int c, char** v) {
  FILE* f = fopen(v[1], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); kg::Khoi k(n); fread(k.p, 1, n, f); fclose(f);
  kg::NguonNho g(k.p, n); kg::Anh a; std::string l; const bool ok = kg::giaiAnh(g, atoi(v[3]), atoi(v[4]), a, atoi(v[5]), nullptr, &l);
  printf("%d %dx%d %s\n", ok, a.w, a.h, l.c_str()); if (!ok) return 1; f = fopen(v[2], "wb"); fprintf(f, "P5\n%d %d\n255\n", a.w, a.h); fwrite(a.d.p, 1, a.d.n, f); fclose(f);
}
