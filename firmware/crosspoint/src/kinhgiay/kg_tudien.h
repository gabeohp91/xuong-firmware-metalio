#pragma once
#include <string>
#include <vector>
namespace kg {
struct TuTra { std::string tu, nghia, bo; };
bool traTuDien(const std::string& tu, std::vector<TuTra>& ra);   // các bộ StarDict trong /TuDien và /dict
int soTuDien();
void dongTuDien();
struct DaTra { std::string tu, nghia, noi; };
std::vector<DaTra> dsDaTra(); void luuDaTra(const DaTra& t); void boDaTra(int i);
}
