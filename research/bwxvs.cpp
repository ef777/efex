#include "bwx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
template <class F> static double best(F f) { double b = 1e9; for (int r = 0; r < 2; r++) { auto a = std::chrono::steady_clock::now(); f(); b = std::min(b, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count()); } return b; }
int main(int c, char** v) { for (int i = 1; i < c; i++) { Bytes x = load(v[i]); Bytes y, z, q;
    double tb = best([&] { y = bwx_encode(x.data(), x.size()); }), tbd = best([&] { z = bwx_decode(y.data(), y.size(), x.size()); });
    double tc = best([&] { q = cmx_encode<ModelFast>(x); }); Bytes q2; double tf = best([&] { q2 = cmx_encode<Model>(x); });
    std::string n = v[i]; printf("%-24s BWX %7zu (sik %.2f MB/s, ac %.2f MB/s %s) | CMX-hizli %7zu (%.2f MB/s) | CMX %7zu (%.2f MB/s)\n", n.substr(n.rfind('/') + 1).c_str(), y.size(), x.size() / 1e6 / tb, x.size() / 1e6 / tbd, z == x ? "ok" : "HATA", q.size(), x.size() / 1e6 / tc, q2.size(), x.size() / 1e6 / tf); fflush(stdout); } }
