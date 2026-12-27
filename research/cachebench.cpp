#include "../src/container.hpp"
#include <chrono>
#include <cstdio>
using namespace efex; using C = std::chrono::steady_clock; static double ms(C::time_point a) { return std::chrono::duration<double, std::milli>(C::now() - a).count(); }
int main() { auto t = C::now(); const Bytes& b = builtin_b1(); printf("gomulu metin acildi %.1f ms\n", ms(t));
    t = C::now(); Model m(b.size() + BMAX + 8, 17, 0, 1); printf("model kuruldu %.1f ms\n", ms(t));
    t = C::now(); bool ok = b1_cache_load(m, 17, 1); printf("onbellek okundu (%d) %.1f ms\n", ok, ms(t));
    t = C::now(); Model c(m); printf("kopya %.1f ms\n", ms(t));
    t = C::now(); Model fresh(b.size() + BMAX + 8, 17, 0, 1); model_train(fresh, b.data(), b.size()); printf("egitim %.1f ms\n", ms(t)); }
