// Warm start: train CMX on a corpus, keep only the size-independent learned parts (mixers, state maps, SSE,
// match map), and start each file from them with empty context tables. warm <train files...> -- <test files...>
#include "../src/cmx.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
struct Warm { std::vector<i32> w[3], w2; std::vector<u32> sm, a1, a2, mm; u32 nbits; };
static Warm grab(const Model& m) { Warm s; for (int k = 0; k < 3; k++) s.w[k] = m.w[k]; s.w2 = m.w2; s.sm = m.sm; s.a1 = m.a1.t; s.a2 = m.a2.t; s.mm = m.mm.t; s.nbits = m.nbits; return s; }
static Warm average(const Warm& s, const Model& fresh) { Warm a = s; constexpr int NW = Model::NW;
    for (int k = 0; k < 3; k++) { std::vector<double> acc(NW, 0); size_t used = 0; const size_t rows = s.w[k].size() / NW;
        for (size_t r = 0; r < rows; r++) { bool ch = false; for (int j = 0; j < NW; j++) ch |= s.w[k][r * NW + j] != fresh.w[k][r * NW + j]; if (!ch) continue; used++; for (int j = 0; j < NW; j++) acc[j] += s.w[k][r * NW + j]; }
        for (size_t r = 0; r < rows; r++) for (int j = 0; j < NW; j++) a.w[k][r * NW + j] = used ? i32(acc[j] / used) : fresh.w[k][r * NW + j];
        fprintf(stderr, "set %d: %zu/%zu rows used\n", k, used, rows); } return a; }
static void put2(Model& m, const Warm& s, int mode) { for (int k = 0; k < 3; k++) m.w[k] = s.w[k]; if (mode == 5 || mode == 6) m.sm = s.sm; if (mode == 6) m.w2 = s.w2; m.predict(); }
static void put(Model& m, const Warm& s, int mode) { // mode 1: mixers only, 2: + maps and SSE, 3: + keep the low learning rate
    for (int k = 0; k < 3; k++) m.w[k] = s.w[k]; m.w2 = s.w2; if (mode >= 2) { m.sm = s.sm; m.a1.t = s.a1; m.a2.t = s.a2; m.mm.t = s.mm; } if (mode >= 3) m.nbits = s.nbits; m.predict(); }
int main(int c, char** v) { int i = 1; Bytes tr; for (; i < c && std::string(v[i]) != "--"; i++) { Bytes b = load(v[i]); tr.insert(tr.end(), b.begin(), b.end()); }
    auto m = std::make_unique<Model>(tr.size(), Model::pick_bits(tr.size()), 0, 1); model_train(*m, tr.data(), tr.size()); Warm s = grab(*m); auto f0 = std::make_unique<Model>(1000, 10, 0, 1); Warm av = average(s, *f0); f0.reset();
    size_t T[7] = {}; for (i++; i < c; i++) { Bytes x = load(v[i]); size_t r[7];
        for (int mode = 0; mode < 7; mode++) { auto q = std::make_unique<Model>(x.size(), Model::pick_bits(x.size()), 0, 1); if (mode >= 4) put2(*q, av, mode); else if (mode) put(*q, s, mode); r[mode] = encode_with(*q, x.data(), x.size()).size() + 2; T[mode] += r[mode]; }
        std::string n = v[i]; printf("%-30s %7zu soguk %7zu | tam %+5.1f%% | ort %+5.1f%% | ort+sm %+5.1f%% | ort+sm+w2 %+5.1f%%\n", n.substr(n.rfind('/') + 1).c_str(), x.size(), r[0], 100.0 * r[2] / r[0] - 100, 100.0 * r[4] / r[0] - 100, 100.0 * r[5] / r[0] - 100, 100.0 * r[6] / r[0] - 100); fflush(stdout); }
    printf("TOPLAM soguk %zu | tam %+.2f%% | ort %+.2f%% | ort+sm %+.2f%% | ort+sm+w2 %+.2f%%\n", T[0], 100.0 * T[2] / T[0] - 100, 100.0 * T[4] / T[0] - 100, 100.0 * T[5] / T[0] - 100, 100.0 * T[6] / T[0] - 100); }
