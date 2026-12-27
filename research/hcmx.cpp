// hcmx files... : CMX with a Huffman-shaped binary decomposition (research/hmodel.hpp) against the product CMX.
// Every file: build a length-limited (<= 8) Huffman code from its byte counts plus an escape leaf, code it, decode it,
// compare, and time both directions. The code-length table (4 bits per symbol, 129 bytes) is charged to the size.
#include "hmodel.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <queue>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Huffman lengths for weights w (index 256 = escape); moves the rarest symbols into the escape until max length <= 8.
static std::vector<int> lengths(std::vector<u64> w) {
    for (;;) {
        std::vector<int> L(257, 0); std::vector<int> ids; for (int s = 0; s < 257; s++) if (w[s]) ids.push_back(s);
        struct N { u64 w; int a, b, s; }; std::vector<N> t; using Q = std::pair<u64, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
        for (int s : ids) { t.push_back({w[s], -1, -1, s}); q.push({w[s], int(t.size()) - 1}); }
        while (q.size() > 1) { auto x = q.top(); q.pop(); auto y = q.top(); q.pop(); t.push_back({x.first + y.first, x.second, y.second, -1}); q.push({x.first + y.first, int(t.size()) - 1}); }
        int mx = 0; std::vector<std::pair<int, int>> st{{int(t.size()) - 1, 0}};
        while (!st.empty()) { auto [i, d] = st.back(); st.pop_back(); if (t[i].s >= 0) { L[t[i].s] = std::max(d, 1); mx = std::max(mx, d); } else { st.push_back({t[i].a, d + 1}); st.push_back({t[i].b, d + 1}); } }
        if (mx <= 8) return L;
        int r = -1; for (int s = 0; s < 256; s++) if (w[s] && (r < 0 || w[s] < w[r])) r = s;
        w[256] += w[r]; w[r] = 0; } }

static void set_tree(HModel& m, const std::vector<int>& L) {
    std::fill(std::begin(m.leaf), std::end(m.leaf), i16(-1)); std::fill(std::begin(m.hl), std::end(m.hl), u8(0));
    std::vector<std::pair<int, int>> o; for (int s = 0; s < 257; s++) if (L[s]) o.push_back({L[s], s}); std::sort(o.begin(), o.end());
    u32 code = 0; int prev = o.empty() ? 0 : o[0].first;
    for (size_t k = 0; k < o.size(); k++) { auto [l, s] = o[k]; if (k) { code++; code <<= (l - prev); } prev = l;
        if (s == 256) { m.escC = code; m.escL = u32(l); } else { m.hc[s] = u16(code); m.hl[s] = u8(l); } m.leaf[(1u << l) | code] = i16(s); } }

int main(int c, char** v) {
    size_t TN = 0, TB = 0, TH = 0; double te0 = 0, td0 = 0, te1 = 0, td1 = 0;
    for (int a = 1; a < c; a++) { const Bytes x = load(v[a]); const size_t n = x.size(); if (!n) continue; const int bits = Model::pick_bits(n, Model::WIDE);
        // product CMX (flags 9)
        double t = now(); Bytes y; { Model m(n + 8, bits, 0, 9); y = encode_with(m, x.data(), n); } const double e0 = now() - t;
        t = now(); Bytes z; { Model m(n + 8, bits, 0, 9); z = decode_with(m, y.data(), y.size(), n); } const double d0 = now() - t; if (z != x) { printf("CMX HATA %s\n", v[a]); return 1; }
        // Huffman decomposition
        std::vector<u64> w(257, 0); for (u8 b : x) w[b]++; w[256] = 1; const std::vector<int> L = lengths(w);
        double depth = 0; for (int s = 0; s < 256; s++) if (w[s]) depth += double(w[s]) * (L[s] ? L[s] : L[256] + 8); depth /= double(n);
        t = now(); Bytes hy; { HModel m(n + 8, bits, 0, 9); set_tree(m, L); Encoder e(hy);
            for (u8 b : x) { const u32 l = m.hl[b] ? m.hl[b] : m.escL, cd = m.hl[b] ? m.hc[b] : m.escC;
                for (int k = int(l) - 1; k >= 0; k--) { const int q = cd >> k & 1; e.bit(q, u32(m.pr)); m.update(q); }
                if (!m.hl[b]) for (int k = 7; k >= 0; k--) { const int q = b >> k & 1; e.bit(q, u32(m.pr)); m.update(q); } }
            e.finish(); } const double e1 = now() - t;
        t = now(); Bytes hz; { HModel m(n + 8, bits, 0, 9); set_tree(m, L); Decoder e(hy.data(), hy.data() + hy.size()); hz.reserve(n);
            while (hz.size() < n) { const int q = e.bit(u32(m.pr)); m.update(q); if (m.done >= 0) { hz.push_back(u8(m.done)); m.done = -1; } } } const double d1 = now() - t;
        if (hz != x) { printf("HCMX HATA %s\n", v[a]); return 1; }
        const size_t hs_ = hy.size() + 129;
        printf("%-34s n=%8zu | CMX %8zu e %.2f d %.2f MB/s | HCMX %8zu (%+.2f%%) e %.2f d %.2f MB/s | karar/bayt %.2f | acma x%.2f\n", v[a] + std::string(v[a]).rfind('/') + 1, n, y.size(), n / e0 / 1e6, n / d0 / 1e6,
            hs_, 100.0 * (double(hs_) - double(y.size())) / double(y.size()), n / e1 / 1e6, n / d1 / 1e6, depth, d0 / d1);
        TN += n; TB += y.size(); TH += hs_; te0 += e0; td0 += d0; te1 += e1; td1 += d1; }
    printf("TOPLAM n=%zu | CMX %zu d %.3f MB/s | HCMX %zu (%+.2f%%) d %.3f MB/s | acma x%.2f\n", TN, TB, TN / td0 / 1e6, TH, 100.0 * (double(TH) - double(TB)) / double(TB), TN / td1 / 1e6, td0 / td1); }
