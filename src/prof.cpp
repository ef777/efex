// Per-stage cycle counts (x86 only).
#include <x86intrin.h>
static unsigned long long tk[8], last_; 
#define EFEX_TICK(k) { auto q_ = __rdtsc(); tk[k] += q_ - last_; last_ = q_; }
#include "cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
int main(int, char** v) { std::ifstream s(v[1], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(s)), {}); x.resize(x.size() / 2);
  auto m = std::make_unique<Model>(x.size(), 20); auto a = last_ = __rdtsc(); model_train(*m, x.data(), x.size()); double n = x.size() * 8.0;
  printf("total %.0f | mixer-update %.0f ctx-update %.0f byte-end %.0f lookup %.0f inputs %.0f mix %.0f (sse+rest in mixer-update)\n", (__rdtsc() - a) / n, tk[1] / n, tk[2] / n, tk[3] / n, tk[4] / n, tk[5] / n, tk[6] / n); }
