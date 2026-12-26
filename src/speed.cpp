// speed file... : single-thread CMX encode+decode MB/s, best of 3
#include "cmx.hpp"
#ifndef SPEED_MODEL
#define SPEED_MODEL Model
#endif
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
int main(int c, char** v) { double E = 0, D = 0; size_t N = 0, Zs = 0;
  for (int i = 1; i < c; i++) { std::ifstream f(v[i], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(f)), {}); double be = 1e9, bd = 1e9; size_t z = 0;
    for (int k = 0; k < 3; k++) { auto a = std::chrono::steady_clock::now(); Bytes y = cmx_encode_r<SPEED_MODEL>(x.data(), x.size(), 0); auto b = std::chrono::steady_clock::now(); Bytes w = cmx_decode<SPEED_MODEL>(y.data(), y.size(), x.size()); auto d = std::chrono::steady_clock::now();
      if (w != x) { puts("FAIL"); return 1; } z = y.size(); be = std::min(be, std::chrono::duration<double>(b - a).count()); bd = std::min(bd, std::chrono::duration<double>(d - b).count()); }
    E += be; D += bd; N += x.size(); Zs += z; }
  printf("%zu -> %zu  enc %.3f MB/s  dec %.3f MB/s\n", N, Zs, N / 1e6 / E, N / 1e6 / D); }
