// openbench file.efx : time the stages of opening a small file made with codec 12 (cache must be warm).
#include "../src/container.hpp"
#include <chrono>
#include <fstream>
#include <iterator>
using namespace efex; using C = std::chrono::steady_clock;
static double ms(C::time_point a, C::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }
int main(int, char** v) { std::ifstream f(v[1], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(f)), {});
    auto t0 = C::now(); const Bytes& b2 = builtin_b2(); auto t1 = C::now();
    Model m(b2.size() + BMAX + 8, 19, 0, 9); auto t2 = C::now();
    const bool ok = b1_cache_load(m, 19, 9, "b1", B2_CRC); auto t3 = C::now();
    Model c(m); auto t4 = C::now();
    Bytes y = unpack(x.data(), x.size()); auto t5 = C::now();
    Bytes z = unpack(x.data(), x.size()); auto t6 = C::now();
    printf("B2 acma %.1f ms, bos model %.1f ms, onbellek yukleme %.1f ms (%s), model kopyasi %.1f ms, ilk unpack %.1f ms, ikinci unpack %.1f ms, cikti %zu\n",
        ms(t0, t1), ms(t1, t2), ms(t2, t3), ok ? "ok" : "YOK", ms(t3, t4), ms(t4, t5), ms(t5, t6), y.size()); }
