// cover files... : fraction of bytes inside greedy earlier-match runs of length >= L (hash of 8 bytes, verified)
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <cstdint>
int main(int c, char** v) { for (int a = 1; a < c; a++) { std::ifstream f(v[a], std::ios::binary); std::vector<uint8_t> x((std::istreambuf_iterator<char>(f)), {}); size_t n = x.size();
  const int Ls[4] = {12, 16, 32, 64}; printf("%-28s", std::string(v[a]).substr(std::string(v[a]).rfind('/') + 1).c_str());
  for (int L : Ls) { std::vector<uint32_t> t(1 << 22, 0xffffffffu); size_t cov = 0, tok = 0;
    auto H = [&](size_t i) { uint64_t q; memcpy(&q, &x[i], 8); return uint32_t((q * 0x9E3779B97F4A7C15ull) >> 42); };
    for (size_t i = 0; i + 8 <= n;) { uint32_t h = H(i), p = t[h]; t[h] = uint32_t(i); size_t l = 0;
      if (p != 0xffffffffu) while (i + l < n && x[p + l] == x[i + l]) l++;
      if (l >= size_t(L)) { for (size_t k = 1; k < l && i + k + 8 <= n; k += 4) t[H(i + k)] = uint32_t(i + k); cov += l; tok++; i += l; } else i++; }
    printf(" | L>=%2d %5.1f%% (%zu jeton)", L, 100.0 * cov / n, tok); } printf("\n"); } }
