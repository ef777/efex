// frontier files... : size and single-thread decode speed of CMX (codec 5 model) and CMXF (codec 9 model) per file.
#include "../src/cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
template <class M> static void run(const Bytes& x, const char* nm) { const size_t n = x.size(); const int b = M::pick_bits(n, M::WIDE); Bytes y; { M m(n + 8, b, 0, 9); y = encode_with(m, x.data(), n); }
    double t = now(); Bytes z; { M m(n + 8, b, 0, 9); z = decode_with(m, y.data(), y.size(), n); } const double d = now() - t; if (z != x) { printf("HATA\n"); exit(1); } printf(" %s %zu %.3f", nm, y.size(), n / d / 1e6); }
int main(int c, char** v) { for (int a = 1; a < c; a++) { const Bytes x = load(v[a]); printf("%s %zu", v[a], x.size()); run<Model>(x, "cmx"); run<ModelFast>(x, "cmxf"); printf("\n"); } }
