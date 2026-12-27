#include "bwx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { size_t T = 0, N = 0; double te = 0, td = 0;
    for (int i = 1; i < c; i++) { Bytes x = load(v[i]); auto a = std::chrono::steady_clock::now(); Bytes y = bwx_encode(x.data(), x.size());
        auto b = std::chrono::steady_clock::now(); Bytes z = bwx_decode(y.data(), y.size(), x.size()); auto e = std::chrono::steady_clock::now();
        double ce = std::chrono::duration<double>(b - a).count(), cd = std::chrono::duration<double>(e - b).count(); te += ce; td += cd; T += y.size(); N += x.size();
        std::string n = v[i]; printf("%-26s %8zu -> %7zu  %s  sikistir %5.1f MB/s  ac %5.1f MB/s\n", n.substr(n.rfind('/') + 1).c_str(), x.size(), y.size(), z == x ? "ok" : "HATA", x.size() / 1e6 / ce, x.size() / 1e6 / cd); }
    printf("TOPLAM %zu -> %zu  sikistir %.1f MB/s  ac %.1f MB/s\n", N, T, N / 1e6 / te, N / 1e6 / td); }
