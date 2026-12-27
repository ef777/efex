// extlab prior|- extdir files... : CMX with an external per-bit expert, optional priming with equal model bytes.
#define EFEX_EXT
#include "../src/cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { if (getenv("FLR")) Model::FLR = atoi(getenv("FLR")); Bytes pr; if (v[1][0] != '-') pr = load(v[1]); std::string dir = v[2]; size_t Z = 0;
    for (int i = 3; i < c; i++) { Bytes x = load(v[i]); if (x.size() > 262144) x.resize(262144); std::string n = std::string(v[i]).substr(std::string(v[i]).rfind('/') + 1);
        auto m = std::make_unique<Model>(pr.size() + x.size(), Model::pick_bits(pr.size() + x.size())); model_train(*m, pr.data(), pr.size());
        if (dir != "-") { Bytes e = load(dir + "/" + n + ".ext"); if (e.size() != x.size() * 16) { puts("ext size"); return 1; } m->ext.resize(e.size() / 2); memcpy(m->ext.data(), e.data(), e.size()); m->ext_off = pr.size() * 8; m->predict(); }
        size_t z = encode_with(*m, x.data(), x.size()).size(); Z += z; printf("%zu ", z); fflush(stdout); }
    printf("| %zu  [%s %s]\n", Z, v[1], v[2]); }
