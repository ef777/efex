// forkbench <part KiB> <mode> files... : parallel-decodable splitting where part i starts from the end state of a parent part.
// mode cold: every part cold | star: every part from part 0 | tree: parent(i) = (i-1)/2 | chain: solid (parent i-1, sequential)
#include "../src/cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { size_t P = size_t(atoi(v[1])) << 10; std::string mode = v[2]; size_t tot = 0;
    for (int i = 3; i < c; i++) { Bytes x = load(v[i]); const size_t k = (x.size() + P - 1) / P; std::vector<std::unique_ptr<Model>> end(k); size_t s = 0; int depth = 0; std::vector<int> d(k, 0);
        const size_t T = mode.rfind("spine", 0) == 0 ? size_t(atoi(mode.c_str() + 5)) : 0;
        auto spine = [&](size_t q) { return q == 0 || (q - 1) % T == 0; };
        for (size_t j = 0; j < k; j++) { const size_t T = mode.rfind("spine", 0) == 0 ? size_t(atoi(mode.c_str() + 5)) : 0;
            auto spine = [&](size_t q) { return q == 0 || (q - 1) % T == 0; };
            long par = mode == "cold" || j == 0 ? -1 : mode == "star" ? 0 : mode == "tree" ? long((j - 1) / 2) : mode == "chain" ? long(j - 1) : -2;
            if (par == -2) { long q = long(j) - 1; while (!spine(size_t(q))) q--; par = q; }
            auto m = par < 0 ? std::make_unique<Model>(x.size() + 8, Model::pick_bits(x.size()), 0, 1) : std::make_unique<Model>(*end[par]);
            const size_t o = j * P, n = std::min(P, x.size() - o);
            if (par < 0) { s += encode_with(*m, x.data() + o, n).size(); } else { s += encode_with(*m, x.data() + o, n).size(); d[j] = d[par] + 1; }
            depth = std::max(depth, d[j]); end[j] = std::move(m);
            if (mode == "star" && j > 0) end[j].reset(); if (mode == "chain" && j > 0) end[j - 1].reset(); if (T && !spine(j)) end[j].reset(); }
        if (T) { size_t sp = 0; for (size_t j = 0; j < k; j++) sp += spine(j); printf("[omurga %zu parca, ideal hiz %.1fx] ", sp, double(k) / std::max<double>(sp, double(k) / T)); }
        s += 2 * k; tot += s; printf("%s %zu parca %zu derinlik %d\n", v[i], s, k, depth); }
    printf("TOPLAM %zu\n", tot); }
