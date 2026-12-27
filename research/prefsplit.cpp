// prefsplit file P f1 f2 ... : parallel decoding without cold parts.
// Today a large file is cut into P parts that decode in parallel, but each part starts from an empty model, so it cannot
// use what the other parts contain. Here the head (fraction f) of every part is moved into a shared prefix D. D is
// coded first, serially; then every remaining part starts from a copy of the model that has just coded D, so each part
// has seen a sample of the whole file, and all parts decode in parallel. Critical path: |D| + the largest part.
// Prints sizes and the measured wall time of the parallel stage (threads), against solid and plain split coding.
#include "../src/cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int c, char** v) {
    const Bytes x = load(v[1]); const size_t n = x.size(); const int P = atoi(v[2]); const u32 FL = 9;
    auto bits_for = [](size_t m) { return Model::pick_bits(m, Model::WIDE); };
    double t0 = now(); size_t solid; { Model m(n + 8, bits_for(n), 0, FL); solid = encode_with(m, x.data(), n).size(); } const double ts = now() - t0;
    std::vector<size_t> cut(P + 1); for (int i = 0; i <= P; i++) cut[i] = n * size_t(i) / size_t(P);
    // plain split: P cold parts in parallel
    std::vector<size_t> ps(P); t0 = now();
    { std::vector<std::thread> th; for (int i = 0; i < P; i++) th.emplace_back([&, i] { const size_t a = cut[i], b = cut[i + 1];
          Model m(b - a + 8, bits_for(b - a), 0, FL); ps[i] = encode_with(m, x.data() + a, b - a).size(); }); for (auto& t : th) t.join(); }
    const double tp = now() - t0; size_t split = 0; for (auto s : ps) split += s;
    printf("%s n=%zu P=%d | solid %zu (%.2fs) | split %zu %+.2f%% (%.2fs, x%.2f)\n", v[1], n, P, solid, ts, split, 100.0 * (double(split) - double(solid)) / double(solid), tp, ts / tp);
    for (int a = 3; a < c; a++) { const double f = atof(v[a]);
        Bytes D; std::vector<std::pair<size_t, size_t>> rest;
        for (int i = 0; i < P; i++) { const size_t A = cut[i], B = cut[i + 1], L = size_t(double(B - A) * f); D.insert(D.end(), x.begin() + A, x.begin() + A + L); rest.push_back({A + L, B}); }
        size_t big = 0; for (auto& [A, B] : rest) big = std::max(big, B - A);
        t0 = now(); const int bt = bits_for(D.size() + big); Model base(D.size() + big + 16, bt, 0, FL); const size_t dz = encode_with(base, D.data(), D.size()).size(); const double td = now() - t0;
        std::vector<size_t> rs(P); t0 = now();
        { std::vector<std::thread> th; for (int i = 0; i < P; i++) th.emplace_back([&, i] { Model m(base); rs[i] = encode_with(m, x.data() + rest[i].first, rest[i].second - rest[i].first).size(); }); for (auto& t : th) t.join(); }
        const double tr = now() - t0; size_t tot = dz + P * 4; for (auto s : rs) tot += s;
        printf("  f=%.3f D=%zu -> %zu | total %zu %+.2f%% vs solid, %+.2f%% vs split | time D %.2fs + parts %.2fs = %.2fs (x%.2f vs solid)\n",
            f, D.size(), dz, tot, 100.0 * (double(tot) - double(solid)) / double(solid), 100.0 * (double(tot) - double(split)) / double(split), td, tr, td + tr, ts / (td + tr)); }
}
