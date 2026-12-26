// Revision 1 codecs from EFEX 3.0: CM7 (id 4) and the D1/D2 numeric transform (ids 2, 3).
#pragma once
#include "cmx.hpp"
namespace efex {
// floor(log2(n^256)) without a bignum dependency: 512-byte little-endian schoolbook squaring.
inline int lg256(u32 n) { std::vector<u32> a{n};
    for (int k = 0; k < 8; k++) { std::vector<u32> r(a.size() * 2, 0);
        for (size_t i = 0; i < a.size(); i++) { u64 c = 0; for (size_t j = 0; j < a.size() || c; j++) { u64 t = r[i + j] + c + (j < a.size() ? u64(a[i]) * a[j] : 0); r[i + j] = u32(t); c = t >> 32; } }
        while (r.size() > 1 && !r.back()) r.pop_back();
        a.swap(r); }
    int b = int(a.size() - 1) * 32; for (u32 t = a.back(); t >>= 1;) b++; return b; }
struct Cm7Tables { int l[256], p[6145];
    Cm7Tables() { for (int i = 0; i < 256; i++) l[i] = lg256(2 * i + 1); std::vector<int> t(4094); for (int k = 1; k <= 4094; k++) t[k - 1] = lg256(2 * k + 1) - lg256(8191 - 2 * k);
        for (int j = -3072; j <= 3072; j++) p[j + 3072] = 1 + int(std::upper_bound(t.begin(), t.end(), j) - t.begin()); } };
template <bool enc> Bytes cm7(const u8* in, size_t len, size_t n) {
    static const Cm7Tables lut; struct Rec { u64 h = 0; u8 pre = 0, c0 = 0, c1 = 0; };
    static const int D[] = {0, 1, 2, 3, 4, 6, 8}; std::vector<Rec> tab[7]; int w[7]; for (int& x : w) x = 600;
    for (int j = 0; j < 7; j++) tab[j].resize(j == 0 ? 256 : j == 1 ? 65536 : 262144);
    Bytes out; u64 hist = 0; u32 lo = 0, hi = 0xffffffffu, x = 0; size_t pos = 0;
    auto rd = [&] { if (pos == len) throw std::runtime_error("cm7: truncated payload"); x = x << 8 | in[pos++]; };
    if constexpr (!enc) for (int k = 0; k < 4; k++) rd();
    for (size_t i = 0; i < n; i++) { u32 pre = 1;
        for (int k = 7; k >= 0; k--) { Rec* c[7]; int z[7], sum = 0;
            for (int j = 0; j < 7; j++) { u64 h = D[j] == 8 ? hist : hist & ((u64(1) << (8 * D[j])) - 1);
                u64 ix = j < 2 ? (h << 8) + pre : (h * 0x9e3779b97f4a7c15ULL + pre * 0xd6e8feb86659fd93ULL) >> 46;
                Rec& s = tab[j][size_t(ix)]; if (s.pre != pre || s.h != h) { s = Rec{}; s.h = h; s.pre = u8(pre); } c[j] = &s; z[j] = lut.l[s.c1] - lut.l[s.c0]; sum += z[j] * w[j]; }
            int q = lut.p[3072 + std::clamp(sum >> 12, -3072, 3072)]; u32 mid = lo + u32((u64(hi - lo) * u32(q)) >> 12);
            int y; if constexpr (enc) y = in[i] >> k & 1; else y = x <= mid;
            if (y) hi = mid; else lo = mid + 1;
            while ((lo >> 24) == (hi >> 24)) { if constexpr (enc) out.push_back(u8(hi >> 24)); else rd(); lo <<= 8; hi = hi << 8 | 255; }
            for (int j = 0; j < 7; j++) { int a = c[j]->c0 + !y, b = c[j]->c1 + y; if (std::max(a, b) == 256) { a = (a + 1) / 2; b = (b + 1) / 2; }
                c[j]->c0 = u8(a); c[j]->c1 = u8(b); w[j] = std::clamp(w[j] + (((y * 4096 - q) * z[j] + 8192) >> 14), -32768, 32768); }
            pre = pre << 1 | u32(y); }
        hist = hist << 8 | u8(pre); if constexpr (!enc) out.push_back(u8(pre)); }
    if constexpr (enc) for (int i = 24; i >= 0; i -= 8) out.push_back(u8(lo >> i));
    else if (x != lo || pos != len) throw std::runtime_error("cm7: bad termination");
    return out; }

inline bool digit(u8 c) { return c >= '0' && c <= '9'; }
inline Bytes num_forward(const Bytes& x, int order) {
    Bytes s, r; i64 a[64]{}, b[64]{}; int j = 0;
    for (size_t i = 0; i < x.size();) { u8 c = x[i];
        if (digit(c)) { size_t e = i; while (e < x.size() && digit(x[e])) e++;
            if (e - i > 9 || j == 64) s.insert(s.end(), x.begin() + i, x.begin() + e);
            else { s.push_back(255); s.push_back(u8(e - i)); i64 v = 0; for (size_t k = i; k < e; k++) v = v * 10 + (x[k] - '0');
                i64 d = v - b[j] - (order - 1) * (b[j] - a[j]); a[j] = b[j]; b[j] = v; j++;
                u64 u = d >= 0 ? u64(d) * 2 : u64(-d) * 2 - 1; while (u >= 128) { r.push_back(u8(128 | (u & 127))); u >>= 7; } r.push_back(u8(u)); }
            i = e; continue; }
        s.push_back(c); if (c == 255) s.push_back(0); if (c == '\n') j = 0; i++; }
    Bytes o; for (int k = 0; k < 4; k++) o.push_back(u8(s.size() >> (8 * k))); o.insert(o.end(), s.begin(), s.end()); o.insert(o.end(), r.begin(), r.end()); return o; }
inline Bytes num_inverse(const Bytes& t, int order, size_t max_out) {
    auto bad = [](const char* m) { throw std::runtime_error(m); };
    if (t.size() < 4) bad("num: short"); u64 sl = u64(t[0]) | u64(t[1]) << 8 | u64(t[2]) << 16 | u64(t[3]) << 24; if (sl > t.size() - 4) bad("num: skeleton length");
    size_t i = 4, end = size_t(4 + sl), p = end; Bytes x; i64 a[64]{}, b[64]{}; int j = 0;
    while (i < end) { if (x.size() > max_out) bad("num: output limit"); u8 c = t[i++]; if (c != 255) { x.push_back(c); if (c == '\n') j = 0; continue; }
        if (i == end) bad("num: skeleton"); int w = t[i++]; if (!w) { x.push_back(255); continue; } if (w > 9 || j == 64) bad("num: width");
        u64 u = 0; for (int k = 0;; k++) { if (k == 5 || p == t.size()) bad("num: varint"); u8 q = t[p++]; u |= u64(q & 127) << (7 * k); if (q < 128) { if (k && !q) bad("num: overlong"); break; } }
        i64 v = b[j] + (order - 1) * (b[j] - a[j]) + (i64(u >> 1) ^ -i64(u & 1)); if (v < 0 || v > 999999999) bad("num: range");
        a[j] = b[j]; b[j] = v; j++; char d[10]; for (int k = w; k--;) { d[k] = char('0' + v % 10); v /= 10; } if (v) bad("num: digits"); x.insert(x.end(), d, d + w); }
    if (p != t.size()) bad("num: trailing"); return x; }
} // namespace efex
