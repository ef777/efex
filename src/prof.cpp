// Per-stage cycle counts (x86 only).
#include <x86intrin.h>
static unsigned long long tk[8], last_; 
#define EFEX_TICK(k) { auto q_ = __rdtsc(); tk[k] += q_ - last_; last_ = q_; }
#include "cmx.hpp"
#ifndef PROF_MODEL
#define PROF_MODEL Model
#endif
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
int main(int, char** v) { std::ifstream s(v[1], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(s)), {}); x.resize(x.size() / 2);
  auto m = std::make_unique<PROF_MODEL>(x.size(), 20); auto a = last_ = __rdtsc(); model_train(*m, x.data(), x.size()); double n = x.size() * 8.0;
  printf("ticks/bit total %.0f | sse+apm+mm %.0f | mixer-train %.0f | slot-update %.0f | byte-end %.0f | lookup %.0f | inputs %.0f | mix %.0f\n", (__rdtsc() - a) / n, tk[0] / n, tk[1] / n, tk[2] / n, tk[7] / n, tk[4] / n, tk[5] / n, tk[6] / n); }
