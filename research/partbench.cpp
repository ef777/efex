// partbench <prior|-> <part KiB> files... : size when each part starts from a copy of a model trained on the prior
#include "../src/cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { Bytes t = std::string(v[1]) == "-" ? Bytes{} : load(v[1]); size_t P = size_t(atoi(v[2])) << 10; size_t tot = 0;
    const int b = 20; auto base = std::make_unique<Model>(t.size() + P + 8, b, 0, 1); if (!t.empty()) model_train(*base, t.data(), t.size()); auto w = std::make_unique<Model>(*base);
    for (int i = 3; i < c; i++) { Bytes x = load(v[i]); size_t s = 0; for (size_t o = 0; o < x.size(); o += P) { size_t n = std::min(P, x.size() - o); *w = *base; s += encode_with(*w, x.data() + o, n).size() + 2; } tot += s; printf("%s %zu\n", v[i], s); }
    printf("TOPLAM %zu\n", tot); }
