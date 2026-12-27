// docchain prior bits files... : documents coded one after another from a shared model. "bagimsiz": every document starts
// from the model trained on the prior only. "ortak hafiza": after a document is coded, both ends train the shared model on it,
// so the next document starts from everything exchanged so far (the Channel idea, applied to files).
#include "../src/cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { const Bytes t = load(v[1]); const int bits = atoi(v[2]); std::vector<Bytes> d; size_t all = 0; for (int a = 3; a < c; a++) { d.push_back(load(v[a])); all += d.back().size(); }
    Model base(t.size() + all + 65536, bits, 0, 9); model_train(base, t.data(), t.size());
    size_t A = 0, B = 0, raw = 0; Model shared(base); std::vector<size_t> curveA, curveB;
    for (size_t i = 0; i < d.size(); i++) { raw += d[i].size();
        Model m(base); A += encode_with(m, d[i].data(), d[i].size()).size() + 2;
        Model w(shared); B += encode_with(w, d[i].data(), d[i].size()).size() + 2; model_train(shared, d[i].data(), d[i].size());
        if ((i + 1) % 17 == 0 || i + 1 == d.size()) printf("%3zu belge, ham %8zu: bagimsiz %8zu, ortak hafiza %8zu (%+.1f%%)\n", i + 1, raw, A, B, 100.0 * (double(B) - double(A)) / double(A)); } }
