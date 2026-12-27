#include "amodel.hpp"
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
template <class M> static void go(int c, char** v) { std::ifstream f(v[1], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(f)), {}); x.resize(std::min<size_t>(x.size(), 524288)); const int bits = atoi(v[2]);
  for (int a = 3; a < c; a++) { ABL = atoi(v[a]); double best = 1e9; for (int r = 0; r < 2; r++) { M m(x.size() + 8, bits, 0, 9); auto t = std::chrono::steady_clock::now(); model_train(m, x.data(), x.size());
      best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count()); } printf("ABL=%2d  %.3f s  %.2f MB/s  %.0f ns/bit\n", ABL, best, x.size() / best / 1e6, best * 1e9 / (x.size() * 8.0)); } }
int main(int c, char** v) { if (getenv("FAST")) go<AModelF>(c, v); else go<AModel>(c, v); }
