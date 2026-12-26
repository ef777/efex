// Share of bytes that start inside a match of at least T bytes (CMX match model).
#include "cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
int main(int c, char** v) { for (int f = 1; f < c; f++) { std::ifstream s(v[f], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(s)), {}); auto m = std::make_unique<ModelFast>(x.size(), 18);
  size_t k8 = 0, k16 = 0, k32 = 0, hit32 = 0; for (size_t i = 0; i < x.size(); i++) { u32 l = m->mlen; bool ok = l && m->hist[m->mptr] == x[i]; k8 += l >= 8; k16 += l >= 16; k32 += l >= 32; hit32 += l >= 32 && ok; for (int b = 7; b >= 0; b--) m->update(x[i] >> b & 1); }
  printf("%-34s >=8 %5.1f%%  >=16 %5.1f%%  >=32 %5.1f%% (dogru tahmin %5.1f%%)\n", v[f], 100.0 * k8 / x.size(), 100.0 * k16 / x.size(), 100.0 * k32 / x.size(), k32 ? 100.0 * hit32 / k32 : 0); } }
