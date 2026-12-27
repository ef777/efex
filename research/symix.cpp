// symix files... : feasibility of byte-level geometric mixing (SYMIX), ideal code length only (no entropy coder yet).
//
// Model. Context i (orders 1,2,3,4,6, word) keeps a bucket with up to 14 (symbol, count) pairs. For a byte position,
//   S(s) = ln p0(s) + D(s),  D(s) = sum_i w[i][k_i] * ln(1 + c_i(s)/a)  (+ w_m[len] if s is the match prediction)
// where p0 is an adaptive order-0 distribution and k_i a confidence class of context i. p(s) = exp S(s) / Z.
// D(s) = 0 for every symbol no context has seen, so
//   Z = sum_{s in C} p0(s) e^{D(s)} + (1 - sum_{s in C} p0(s)),
// a sum over the candidate set C only (a few dozen symbols), not over 256: the cost per byte is O(|C|), and there is
// one coding step per byte instead of eight binary ones. Weights learn by the exact log-loss gradient
//   d ln p(y) / d w = F(y) - sum_{s in C} p(s) F(s).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t;
static std::vector<u8> load(const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<u8>((std::istreambuf_iterator<char>(f)), {}); }

constexpr int NE = 14, NCX = 6, NK = 64 * 8, NF = 2 * NCX + 1; static float W0 = 0.35f;
struct Bucket { u16 chk; u8 n; u8 tot; u8 sym[NE]; u8 cnt[NE]; };  // 32 bytes
static_assert(sizeof(Bucket) == 32);

struct Symix {
    std::vector<Bucket> t; u32 mask; std::vector<u8> hist; u32 pos = 0;
    float w[2 * NCX][NK]; float wm[32]; float c0[256]; float T0 = 0; float lnf[256];
    u32 word = 0; std::vector<u32> mt; u32 mptr = 0, mlen = 0;
    float eta, alpha; float lnt[256]; float lna;
    Symix(size_t n, int bits, float eta_, float alpha_) : t(size_t(1) << bits), mask((1u << bits) - 1), hist(n + 8), mt(1 << 20), eta(eta_), alpha(alpha_) {
        for (auto& r : w) for (float& x : r) x = W0; for (float& x : wm) x = 0.5f; for (float& x : c0) x = 0.5f; T0 = 128;
        for (int c = 0; c < 256; c++) { lnf[c] = std::log(float(c) + alpha); lnt[c] = std::log(float(c) + 1.0f); } lna = std::log(alpha); }
    static u32 hs(u32 a, u32 b) { u32 h = (a ^ (b * 0x9E3779B1u)) * 0x85EBCA77u; return h ^ (h >> 15); }
    Bucket* cur[NCX]; int cls[NCX];
    void ctx() {
        const u32 c4 = pos >= 4 ? u32(hist[pos - 1]) | u32(hist[pos - 2]) << 8 | u32(hist[pos - 3]) << 16 | u32(hist[pos - 4]) << 24 : 0;
        const u32 c6 = pos >= 6 ? u32(hist[pos - 5]) | u32(hist[pos - 6]) << 8 : 0;
        const u32 H[NCX] = {hs(c4 & 0xff, 1), hs(c4 & 0xffff, 2), hs(c4 & 0xffffff, 3), hs(c4, 4), hs(c4 ^ hs(c6, 9), 6), hs(word, 7 + ((c4 & 0xff) << 8))};
        for (int i = 0; i < NCX; i++) { const u32 h = H[i] * 0x2545F491u; Bucket* b = &t[(h >> 8) & mask]; const u16 ck = u16(h >> 16) | 1;
            if (b->chk != ck) { memset(b, 0, sizeof *b); b->chk = ck; } cur[i] = b;
            const int T = b->tot, n = b->n; const int qt = T == 0 ? 0 : T < 2 ? 1 : T < 4 ? 2 : T < 8 ? 3 : T < 16 ? 4 : T < 32 ? 5 : T < 64 ? 6 : 7;
            const u8 c1 = pos ? hist[pos - 1] : 0; const int g = c1 >= 'a' && c1 <= 'z' ? 0 : c1 >= 'A' && c1 <= 'Z' ? 1 : c1 >= '0' && c1 <= '9' ? 2 : c1 == ' ' ? 3 : c1 == '\n' ? 4 : c1 >= 0x80 ? 5 : c1 < 32 ? 6 : 7;
            cls[i] = (qt * 8 + std::min(n, 7)) * 8 + g; } }
    // returns ln p(y), learns
    float code(u8 y) {
        ctx();
        static thread_local int mark[256]; static thread_local bool init = false; if (!init) { std::fill(mark, mark + 256, -1); init = true; }
        u8 cs[NE * NCX + 1]; float D[NE * NCX + 1]; float F[NE * NCX + 1][NF]; int nc = 0;
        auto add = [&](u8 s) { if (mark[s] < 0) { mark[s] = nc; cs[nc] = s; D[nc] = 0; for (int j = 0; j < NF; j++) F[nc][j] = 0; nc++; } return mark[s]; };
        // F_i(s) = ln((c+a)/(T+1)) for a seen context; every symbol absent from it gets F_i = ln(a/(T+1)) = Fa[i].
        float Fa[NF]{}; float A = 0;
        for (int i = 0; i < NCX; i++) { const Bucket* b = cur[i]; if (!b->tot) continue; const float wi = w[i][cls[i]]; Fa[i] = lna - lnt[b->tot]; A += wi * Fa[i]; }
        for (int i = 0; i < NCX; i++) { const Bucket* b = cur[i]; if (!b->tot) continue; const float wi = w[i][cls[i]];
            int best = 0; for (int e = 0; e < b->n; e++) { const int k = add(b->sym[e]); F[k][i] = lnf[b->cnt[e]]; if (b->cnt[e] > b->cnt[best]) best = e; }
            if (b->n) F[mark[b->sym[best]]][NCX + i] = 1; }
        for (int k = 0; k < nc; k++) { float d = 0; for (int i = 0; i < NCX; i++) { if (F[k][i] == 0) F[k][i] = Fa[i]; else F[k][i] = F[k][i] - lnt[cur[i]->tot]; d += w[i][cls[i]] * F[k][i] + w[NCX + i][cls[i]] * F[k][NCX + i]; } D[k] = d; }
        int mq = -1; if (mlen) { mq = std::min<u32>(mlen, 31); const int k = add(hist[mptr]); F[k][2 * NCX] = 1; D[k] += wm[mq]; }
        float zc = 0, p0c = 0; float E[NE * NCX + 1];
        for (int k = 0; k < nc; k++) { const float p0 = c0[cs[k]] / T0; E[k] = p0 * std::exp(D[k]); zc += E[k]; p0c += p0; }
        const float rest = std::max(1e-6f, 1.0f - p0c) * std::exp(A); const float Z = zc + rest;
        const int ky = mark[y]; const float py = ky >= 0 ? E[ky] / Z : (c0[y] / T0) * std::exp(A) / Z;
        // gradient
        for (int j = 0; j < NF; j++) { float ex = rest * Fa[j]; for (int k = 0; k < nc; k++) ex += E[k] * F[k][j]; ex /= Z;
            const float g = (ky >= 0 ? F[ky][j] : Fa[j]) - ex; if (j < 2 * NCX) w[j][cls[j % NCX]] += eta * g; else if (mq >= 0) wm[mq] += eta * g; }
        for (int k = 0; k < nc; k++) mark[cs[k]] = -1;
        // update counts
        for (int i = 0; i < NCX; i++) { Bucket* b = cur[i]; int e = 0; for (; e < b->n; e++) if (b->sym[e] == y) break;
            if (e == b->n) { if (b->n < NE) b->n++; else { int m = 0; for (int q = 1; q < NE; q++) if (b->cnt[q] < b->cnt[m]) m = q; e = m; } b->sym[e] = y; b->cnt[e] = 0; }
            if (b->cnt[e] == 255 || b->tot == 255) { for (int q = 0; q < b->n; q++) b->cnt[q] = u8((b->cnt[q] + 1) >> 1); b->tot = u8((b->tot + 1) >> 1); }
            b->cnt[e]++; b->tot++; }
        c0[y] += 1; T0 += 1; if (T0 > 60000) { T0 = 0; for (float& x : c0) { x = x * 0.5f + 0.25f; T0 += x; } }
        // history, word, match
        hist[pos++] = y; const bool L = (y >= 'a' && y <= 'z') || (y >= 'A' && y <= 'Z') || y >= 0x80; word = L ? hs(word, y | 32) : 0;
        if (mlen && hist[mptr] == y) { mlen++; mptr++; } else mlen = 0;
        if (pos >= 6) { u32 h = hs(u32(hist[pos - 1]) | u32(hist[pos - 2]) << 8 | u32(hist[pos - 3]) << 16 | u32(hist[pos - 4]) << 24, u32(hist[pos - 5]) | u32(hist[pos - 6]) << 8) & 0xfffff;
            if (!mlen && mt[h]) { u32 c = mt[h], l = 0; while (l < 32 && c > l && hist[c - 1 - l] == hist[pos - 1 - l]) l++; if (l >= 6) { mlen = l; mptr = c; } } mt[h] = pos; }
        return std::log(py); }
};

int main(int c, char** v) { const float eta = float(atof(v[1])), alpha = float(atof(v[2])); if (getenv("W0")) W0 = float(atof(getenv("W0"))); double TB = 0, TT = 0; size_t TN = 0;
    for (int a = 3; a < c; a++) { const auto x = load(v[a]); const size_t n = x.size(); Symix m(n, 21, eta, alpha); double bits = 0;
        auto t0 = std::chrono::steady_clock::now(); for (size_t i = 0; i < n; i++) bits -= m.code(x[i]) / std::log(2.0);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("%-26s n=%8zu ideal %9.0f bayt  %.3f bpb  %.2f MB/s\n", std::string(v[a]).substr(std::string(v[a]).rfind('/') + 1).c_str(), n, bits / 8, bits / n, n / s / 1e6);
        TB += bits / 8; TT += s; TN += n; }
    printf("TOPLAM %.0f bayt %.2f MB/s\n", TB, TN / TT / 1e6); }
