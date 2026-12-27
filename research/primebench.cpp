// primebench <prior> <bits> <flags> files... : train CMX once on the prior, then code each file from a copy.
#include "../src/cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { Bytes t = load(v[1]); int b = atoi(v[2]); u32 fl = atoi(v[3]); size_t mx = 0; for (int i = 4; i < c; i++) mx = std::max(mx, load(v[i]).size());
    auto t0 = std::chrono::steady_clock::now(); auto base = std::make_unique<Model>(t.size() + mx, b, 0, fl); model_train(*base, t.data(), t.size());
    double tt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); auto w = std::make_unique<Model>(*base);
    for (int i = 4; i < c; i++) { Bytes x = load(v[i]); *w = *base; printf("%s %zu %zu\n", v[i], x.size(), encode_with(*w, x.data(), x.size()).size() + 2); }
    fprintf(stderr, "prior %zu bytes, bits %d, train %.3fs\n", t.size(), b, tt); }
