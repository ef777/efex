// Baseline timings with the same clock: zstd-19 and the 3.0 CM7 codec.
#include "container.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
int main(int c, char** v) { auto now = [] { return std::chrono::steady_clock::now(); }; auto s = [](auto d) { return std::chrono::duration<double>(d).count(); };
  for (int i = 1; i < c; i++) { std::ifstream f(v[i], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(f)), {}); size_t n = std::min(x.size(), PART1); x.resize(n);
    auto a = now(); Bytes z = zc(x); auto b = now(); Limits L; for (int k = 0; k < 20; k++) zd(z.data(), z.size(), n, L, true); auto d = now(); Bytes m = cm7<true>(x.data(), n, n); auto e = now(); if (cm7<false>(m.data(), m.size(), n) != x) return 1; auto g = now(); Bytes q = cmx_encode_r(x.data(), n, 0); auto h = now(); if (cmx_decode(q.data(), q.size(), n) != x) return 1; auto j = now();
    printf("%s N %zu | zstd19 %zu e %.2f d %.0f | cm7 %zu e %.3f d %.3f | cmx %zu e %.3f d %.3f MB/s\n", std::string(v[i]).substr(std::string(v[i]).rfind('/') + 1).c_str(), n, z.size(), n / 1e6 / s(b - a), 20 * n / 1e6 / s(d - b), m.size(), n / 1e6 / s(e - d), n / 1e6 / s(g - e), q.size(), n / 1e6 / s(h - g), n / 1e6 / s(j - h)); fflush(stdout); } }
