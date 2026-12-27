// gate thresholds -- files : CMX with error-gated mixer training; sizes, decode time, round trip.
#include "gmodel.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int c, char** v) { std::vector<int> G; int a = 1; for (; a < c && std::string(v[a]) != "--"; a++) G.push_back(atoi(v[a])); a++;
    std::vector<size_t> S(G.size()); std::vector<double> T(G.size()); size_t N = 0;
    for (; a < c; a++) { const Bytes x = load(v[a]); const size_t n = x.size(); N += n; const int bits = Model::pick_bits(n, Model::WIDE); printf("%-26s", std::string(v[a]).substr(std::string(v[a]).rfind('/') + 1).c_str());
        for (size_t g = 0; g < G.size(); g++) { GATE = G[g]; Bytes y; { GModel m(n + 8, bits, 0, 9); y = encode_with(m, x.data(), n); }
            double t = now(); Bytes z; { GModel m(n + 8, bits, 0, 9); z = decode_with(m, y.data(), y.size(), n); } const double d = now() - t; if (z != x) { printf("HATA\n"); return 1; }
            S[g] += y.size(); T[g] += d; printf(" | g%-5d %8zu %.2fMB/s", G[g], y.size(), n / d / 1e6); } printf("\n"); }
    for (size_t g = 0; g < G.size(); g++) printf("TOPLAM g=%d: %zu (%+.2f%%) %.3f MB/s (x%.2f)\n", G[g], S[g], 100.0 * (double(S[g]) - double(S[0])) / double(S[0]), N / T[g] / 1e6, T[0] / T[g]); }
