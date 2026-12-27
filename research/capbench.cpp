// capbench files... : round trip of the capital transform, then CMX size of each file without and with it.
#include "../src/cmx.hpp"
#include "../src/captx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
using namespace efex;
static Bytes load(const char* p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { const bool W = getenv("W") != nullptr;
    std::mt19937 r(7); const char* al[] = {"A", "b", "Z", "\xC3\x87", "\xC3\xA7", "\xC4\x9E", "\xC4\x9F", "\xC5\x9E", "\xC5\x9F", "\xC4\xB0", "\xC4\xB1", "\x01", "\x02", "\x03", " ", "\xC3", "\xC4", "q", "Q", "\xC3\x97", "\xC3\x9E"};
    for (int t = 0; t < 1000000; t++) { Bytes x; const int L = int(r() % 24); for (int i = 0; i < L; i++) { const char* s = al[r() % 21]; while (*s) x.push_back(u8(*s++)); }
        if (r() % 4 == 0 && !x.empty()) x[r() % x.size()] = u8(r());
        Bytes y = captx::forward(x.data(), x.size(), W); if (captx::inverse(y.data(), y.size(), x.size(), W) != x) { printf("ROUND TRIP FAIL at %d\n", t); return 1; }
        captx::Count k; for (size_t i = 0; i < y.size(); i++) { if (k.done(x.size())) { printf("EARLY STOP at %d\n", t); return 1; } k.feed(y[i]); } if (!k.done(x.size())) { printf("NO STOP at %d\n", t); return 1; }
        Bytes z = y; if (!z.empty()) { z[r() % z.size()] = u8(r()); try { if (captx::inverse(z.data(), z.size(), x.size(), W) == x && z != y) {} } catch (const std::exception&) {} } }
    puts("round trip and length counter 1000000 ok");
    size_t A = 0, B = 0;
    for (int a = 1; a < c; a++) { Bytes x = load(v[a]); Bytes y = captx::forward(x.data(), x.size(), W); if (captx::inverse(y.data(), y.size(), x.size(), W) != x) { printf("FAIL %s\n", v[a]); return 1; }
        const size_t p = cmx_encode(x).size(), q = cmx_encode(y).size() + 3; A += p; B += q; printf("%-40s %8zu %8zu %+.2f%%\n", v[a], p, q, 100.0 * (double(q) - double(p)) / double(p)); }
    printf("TOTAL %zu %zu %+.2f%%\n", A, B, 100.0 * (double(B) - double(A)) / double(A)); }
