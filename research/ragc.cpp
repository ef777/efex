// ragc prior bits files... : retrieval-augmented compression. Documents arrive in the given order and go into a shared,
// content-addressed store. To code a document, the encoder retrieves the k earlier documents whose word pairs cover it best,
// names them (8-byte hash each in a real header), primes a copy of the prior model with them (least similar first) and codes
// the document. The decoder holds the same store, so it primes the same way. Compared with: independent, sequential memory.
#include "../src/cmx.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_set>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static std::unordered_set<u64> pairs(const Bytes& x) { std::unordered_set<u64> s; u64 prev = 0, cur = 1469598103934665603ull; bool in = false;
    for (u8 c : x) { const bool w = (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || c >= 0x80;
        if (w) { cur = (cur ^ c) * 1099511628211ull; in = true; } else if (in) { s.insert(prev * 31 + cur); prev = cur; cur = 1469598103934665603ull; in = false; } }
    return s; }
int main(int c, char** v) { const Bytes t = load(v[1]); const int bits = atoi(v[2]); std::vector<Bytes> d; std::vector<std::unordered_set<u64>> P; size_t all = 0;
    for (int a = 3; a < c; a++) { d.push_back(load(v[a])); P.push_back(pairs(d.back())); all += d.back().size(); }
    Model base(t.size() + 3 * all + 65536, bits, 0, 9); model_train(base, t.data(), t.size());
    const int K[3] = {1, 3, 5}; size_t I = 0, S = 0, R[3] = {0, 0, 0}, SR = 0, raw = 0; Model seq(base);
    for (size_t i = 0; i < d.size(); i++) { raw += d[i].size();
        std::vector<std::pair<double, size_t>> sc; for (size_t j = 0; j < i; j++) { size_t h = 0; for (u64 q : P[i]) h += P[j].count(q); sc.push_back({double(h) / double(P[i].size() + 1), j}); }
        std::sort(sc.rbegin(), sc.rend());
        { Model m(base); I += encode_with(m, d[i].data(), d[i].size()).size() + 2; }
        for (int r = 0; r < 3; r++) { Model m(base); const size_t k = std::min<size_t>(size_t(K[r]), sc.size());
            for (size_t q = k; q-- > 0;) model_train(m, d[sc[q].second].data(), d[sc[q].second].size());
            R[r] += encode_with(m, d[i].data(), d[i].size()).size() + 2 + 8 * k; }
        { Model m(seq); const size_t k = std::min<size_t>(3, sc.size()); for (size_t q = k; q-- > 0;) model_train(m, d[sc[q].second].data(), d[sc[q].second].size());
          SR += encode_with(m, d[i].data(), d[i].size()).size() + 2 + 8 * k; }
        { Model m(seq); S += encode_with(m, d[i].data(), d[i].size()).size() + 2; } model_train(seq, d[i].data(), d[i].size()); }
    auto pc = [&](size_t x) { return 100.0 * (double(x) - double(I)) / double(I); };
    printf("ham %zu | bagimsiz %zu | sirali hafiza %zu (%+.1f%%) | getirme k=1 %zu (%+.1f%%) k=3 %zu (%+.1f%%) k=5 %zu (%+.1f%%) | sirali+getirme k=3 %zu (%+.1f%%)\n",
        raw, I, S, pc(S), R[0], pc(R[0]), R[1], pc(R[1]), R[2], pc(R[2]), SR, pc(SR)); }
