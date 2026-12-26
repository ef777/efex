// EFX3 container. Revision 1 is byte compatible with EFEX 3.0; revision 2 adds codecs 5..7 and 16 MiB parts.
#pragma once
#include "legacy.hpp"
#include <atomic>
#include <cstdio>
#include <string>
#include <functional>
#include <mutex>
#include <thread>
#define ZSTD_STATIC_LINKING_ONLY
#include <zstd.h>
namespace efex {
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
inline u32 crc32(const u8* p, size_t n) { static const auto t = [] { std::vector<u32> v(256); for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; v[i] = c; } return v; }();
    u32 c = 0xffffffffu; for (size_t i = 0; i < n; i++) c = t[(c ^ p[i]) & 255] ^ (c >> 8); return ~c; }
inline u32 crc32(const Bytes& b) { return crc32(b.data(), b.size()); }
struct Limits { u64 max_output = u64(1) << 30; u64 max_index = 1 << 20; u64 max_window = 8 << 20; unsigned threads = 4; const Bytes* prior = nullptr; };
enum Codec : u8 { RAW, ZSTD, D1Z, D2Z, CM7, CMX, D1X, D2X, CMXP, CMXF, NCODEC };
constexpr size_t GRID = 65536, PART1 = size_t(1) << 20, PART2 = size_t(1) << 24;

inline Bytes zc(const Bytes& x, int level = 19) { Bytes y(ZSTD_compressBound(x.size())); size_t n = ZSTD_compress(y.data(), y.size(), x.data(), x.size(), level); if (ZSTD_isError(n)) throw Error("zstd encode"); y.resize(n); return y; }
inline Bytes zd(const u8* d, size_t len, u64 cap, const Limits& L, bool exact) {
    ZSTD_FrameHeader h; if (ZSTD_getFrameHeader(&h, d, len) != 0 || h.frameType != ZSTD_frame) throw Error("zstd: frame header");
    if (h.frameContentSize == ZSTD_CONTENTSIZE_UNKNOWN || h.frameContentSize > cap || (exact && h.frameContentSize != cap)) throw Error("zstd: content size");
    if (h.dictID || h.windowSize > std::max<u64>(L.max_window, h.frameContentSize)) throw Error("zstd: window or dictionary");
    size_t f = ZSTD_findFrameCompressedSize(d, len); if (ZSTD_isError(f) || f != len) throw Error("zstd: frame length");
    Bytes x(size_t(h.frameContentSize)); size_t n = ZSTD_decompress(x.data(), x.size(), d, len); if (ZSTD_isError(n) || n != x.size()) throw Error("zstd: decode"); return x; }

// Codec 8: CMX primed with an installed, immutable text. Payload: u32le CRC-32 of that text, then the coded bytes.
constexpr size_t PRIOR_MAX = size_t(4) << 20;
inline Bytes prior_encode(const Bytes& t, const Bytes& x) { auto m = std::make_unique<Model>(t.size() + x.size(), Model::pick_bits(t.size() + x.size())); model_train(*m, t.data(), t.size());
    Bytes o; for (int k = 0; k < 4; k++) o.push_back(u8(crc32(t) >> (8 * k))); Bytes y = encode_with(*m, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); return o; }
inline Bytes prior_decode(const Bytes* t, const u8* d, size_t len, size_t n) { if (len < 4) throw Error("prior: short"); const u32 id = u32(d[0]) | u32(d[1]) << 8 | u32(d[2]) << 16 | u32(d[3]) << 24;
    if (!t || crc32(*t) != id) { char b[64]; snprintf(b, sizeof b, "prior: this file needs model %08x (-m)", id); throw Error(b); }
    auto m = std::make_unique<Model>(t->size() + n, Model::pick_bits(t->size() + n)); model_train(*m, t->data(), t->size()); return decode_with(*m, d + 4, len - 4, n); }
inline Bytes encode_part(Codec c, const Bytes& x) { switch (c) {
    case RAW: return x; case ZSTD: return zc(x); case D1Z: return zc(num_forward(x, 1)); case D2Z: return zc(num_forward(x, 2));
    case CM7: return cm7<true>(x.data(), x.size(), x.size()); case CMX: return cmx_encode(x); case CMXF: return cmx_encode<ModelFast>(x);
    default: { Bytes t = num_forward(x, c == D1X ? 1 : 2), o; for (int k = 0; k < 4; k++) o.push_back(u8(t.size() >> (8 * k))); Bytes y = cmx_encode(t); o.insert(o.end(), y.begin(), y.end()); return o; } } }
inline Bytes decode_part(u8 c, const u8* d, size_t len, size_t n, const Limits& L) { const u64 mid = 4 + 7 * u64(n); switch (c) {
    case RAW: if (len != n) throw Error("raw: length"); return Bytes(d, d + len);
    case ZSTD: return zd(d, len, n, L, true); case D1Z: case D2Z: return num_inverse(zd(d, len, mid, L, false), c - 1, n);
    case CM7: return cm7<false>(d, len, n); case CMX: return cmx_decode(d, len, n); case CMXF: return cmx_decode<ModelFast>(d, len, n);
    case D1X: case D2X: { if (len < 4) throw Error("dx: short"); u64 t = u64(d[0]) | u64(d[1]) << 8 | u64(d[2]) << 16 | u64(d[3]) << 24; if (t > mid) throw Error("dx: length"); return num_inverse(cmx_decode(d + 4, len - 4, size_t(t)), c == D1X ? 1 : 2, n); }
    case CMXP: return prior_decode(L.prior, d, len, n);
    default: throw Error("unknown codec"); } }

inline void put(Bytes& o, u64 v, int n) { for (int i = 0; i < n; i++) o.push_back(u8(v >> (8 * i))); }
inline u64 get(const u8* p, int n) { u64 v = 0; for (int i = n; i--;) v = v << 8 | p[i]; return v; }
struct Row { u64 off, poff; u32 crc; u8 codec; };
inline Bytes header(int rev, int kind, const Bytes& x, const Bytes& idx) { Bytes h{'E', 'F', 'X', '3', u8(rev), u8(kind), 0, 0}; put(h, x.size(), 8); put(h, idx.size() / 24, 4); put(h, crc32(x), 4); put(h, crc32(idx), 4); put(h, crc32(h), 4); return h; }

inline void parallel(size_t n, unsigned th, const std::function<void(size_t)>& f) { std::atomic<size_t> nx{0}; std::exception_ptr err; std::mutex mu;
    auto w = [&] { for (size_t i; (i = nx++) < n;) try { f(i); } catch (...) { std::lock_guard g(mu); if (!err) err = std::current_exception(); nx = n; } };
    std::vector<std::thread> t; for (unsigned i = 1; i < std::min<size_t>(th, n); i++) t.emplace_back(w); w(); for (auto& x : t) x.join(); if (err) std::rethrow_exception(err); }

struct Parsed { int rev, kind; u64 raw; std::vector<Row> rows; const u8* data; size_t len; u32 crc; };
inline Parsed parse(const u8* p, size_t n, const Limits& L) {
    if (n < 32) throw Error("header: short"); if (memcmp(p, "EFX3", 4)) throw Error("header: magic"); if (get(p + 28, 4) != crc32(p, 28)) throw Error("header: crc");
    Parsed r{p[4], p[5], get(p + 8, 8), {}, p + 32, n - 32, u32(get(p + 20, 4))}; u64 cnt = get(p + 16, 4);
    if (r.rev < 1 || r.rev > 2 || r.kind > 2 || p[6] || p[7]) throw Error("header: unsupported"); if (r.raw > L.max_output) throw Error("header: output limit");
    if (r.kind < 2) { if (cnt || get(p + 24, 4) || (!r.raw && r.kind) || (r.kind == 0 && r.len != r.raw)) throw Error("header: fields"); return r; }
    const u64 maxp = r.rev == 1 ? PART1 : PART2;
    if (!cnt || cnt > (r.raw + GRID - 1) / GRID || cnt * 24 > L.max_index || cnt * 24 > r.len) throw Error("index: count"); if (crc32(p + 32, size_t(cnt * 24)) != get(p + 24, 4)) throw Error("index: crc");
    r.data += cnt * 24; r.len -= size_t(cnt * 24);
    for (u64 i = 0; i < cnt; i++) { const u8* q = p + 32 + 24 * i; Row w{get(q, 8), get(q + 8, 8), u32(get(q + 16, 4)), q[20]};
        if (q[21] | q[22] | q[23] || w.codec >= (r.rev == 1 ? CMX : NCODEC)) throw Error("index: codec"); if (w.off % GRID || w.off >= r.raw || w.poff >= r.len) throw Error("index: range");
        if (i ? (w.off <= r.rows.back().off || w.poff <= r.rows.back().poff) : (w.off || w.poff)) throw Error("index: order"); 
        if (i && w.off - r.rows.back().off > maxp) throw Error("index: part size"); r.rows.push_back(w); }
    if (r.raw - r.rows.back().off > maxp) throw Error("index: part size"); return r; }
inline Bytes unpack_part(const Parsed& f, size_t i, const Limits& L) { const Row& w = f.rows.at(i); bool l = i + 1 == f.rows.size(); size_t n = size_t((l ? f.raw : f.rows[i + 1].off) - w.off), len = size_t((l ? f.len : f.rows[i + 1].poff) - w.poff);
    Bytes x = decode_part(w.codec, f.data + w.poff, len, n, L); if (x.size() != n || crc32(x) != w.crc) throw Error("part: length or crc"); return x; }
inline Bytes unpack(const u8* p, size_t n, const Limits& L = {}) { Parsed f = parse(p, n, L); Bytes x;
    if (f.kind == 0) x.assign(f.data, f.data + f.len); else if (f.kind == 1) x = zd(f.data, f.len, f.raw, L, true);
    else { std::vector<Bytes> o(f.rows.size()); parallel(o.size(), L.threads, [&](size_t i) { o[i] = unpack_part(f, i, L); }); x.reserve(size_t(f.raw)); for (auto& b : o) x.insert(x.end(), b.begin(), b.end()); }
    if (x.size() != f.raw || crc32(x) != f.crc) throw Error("file: length or crc"); return x; }

struct Options { int rev = 2; bool archive = true; bool full = false; bool exact = false; bool mid = false; unsigned threads = 4; const Bytes* prior = nullptr; size_t part = PART1; };
struct Report { int kind = 0; size_t parts = 0; std::string codecs; size_t tried = 0; };
struct Cand { Codec c; Bytes y; };
// Selector: zstd-1 probes on the plain and delta streams decide which CMX candidates are worth running.
inline Cand best_part(const Bytes& x, const Options& o, std::atomic<size_t>& tried) {
    Cand b{RAW, x}; auto offer = [&](Codec c) { tried++; Bytes y = encode_part(c, x); if (y.size() < b.y.size()) b = {c, std::move(y)}; };
    for (Codec c : {ZSTD, D1Z, D2Z}) offer(c);
    if (!o.archive) return b;
    if (o.mid) { offer(CMXF); return b; }  // balanced profile: the six-context model only
    const bool primed = o.prior && x.size() <= PART1;
    auto offer_prior = [&] { if (!primed) return; tried++; Bytes y = prior_encode(*o.prior, x); if (y.size() < b.y.size()) b = {CMXP, std::move(y)}; };
    if (o.full) { for (Codec c : {CMX, D1X, D2X}) offer(c); offer_prior(); return b; }
    size_t z = zc(x, 3).size(), d1 = zc(num_forward(x, 1), 3).size(), d2 = zc(num_forward(x, 2), 3).size(), d = std::min(d1, d2);
    if (z * 100 > x.size() * 99 && d * 100 > x.size() * 99) { // near incompressible: try a 64 KiB CMX probe first
        Bytes s(x.begin(), x.begin() + std::min(x.size(), GRID)); if (cmx_encode(s).size() * 1000 > s.size() * 995) return b; }
    offer(CMX); if (d * 100 < z * 97) offer(d1 <= d2 ? D1X : D2X); // zstd probes mispredict CMX on delta data, so CMX always runs
    if (b.c != RAW) offer_prior();
    return b; }

inline Bytes pack(const Bytes& x, const Options& o = {}, Report* rep = nullptr) {
    Report r; Bytes none, best = header(o.rev, 0, x, none); best.insert(best.end(), x.begin(), x.end()); if (x.empty()) { if (rep) *rep = r; return best; }
    { Bytes h = header(o.rev, 1, x, none), z = zc(x); h.insert(h.end(), z.begin(), z.end()); if (h.size() < best.size()) { best = h; r.kind = 1; } }
    std::atomic<size_t> tried{0}; using Plan = std::vector<std::pair<size_t, size_t>>; const size_t N = x.size(), K = (N + GRID - 1) / GRID;
    auto slice = [&](size_t a, size_t b) { return Bytes(x.begin() + a, x.begin() + b); };
    auto emit = [&](const Plan& seg, std::vector<Cand>& c) { // write an indexed file for a finished plan
        Bytes idx, pay; std::string names; for (size_t i = 0; i < c.size(); i++) { put(idx, seg[i].first, 8); put(idx, pay.size(), 8); put(idx, crc32(&x[seg[i].first], seg[i].second - seg[i].first), 4); idx.push_back(c[i].c); put(idx, 0, 3); pay.insert(pay.end(), c[i].y.begin(), c[i].y.end()); names += char('0' + c[i].c); }
        Bytes h = header(o.rev, 2, x, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), pay.begin(), pay.end()); if (h.size() < best.size()) { best = std::move(h); r.kind = 2; r.parts = c.size(); r.codecs = names; } };
    // Section 4.1 dynamic program over 64 KiB boundaries. exact: real zstd-19 payloads; otherwise a zstd-3 proxy ranks the cuts.
    Plan cuts; std::vector<Cand> cut_enc;
    if (K <= 256 || o.exact) {
        struct Edge { size_t i, j; Codec c; size_t n; Bytes y; }; std::vector<Edge> e; for (size_t i = 0; i < K; i++) for (size_t k : {1, 2, 4, 8, 16}) { size_t j = std::min(i + k, K); if (!o.exact && k == 2) continue; e.push_back({i, j, RAW, 0, {}}); if (j == K) break; }
        const int lvl = o.exact ? 19 : 3;
        parallel(e.size(), o.threads, [&](size_t q) { Edge& g = e[q]; Bytes v = slice(g.i * GRID, std::min(N, g.j * GRID)); Bytes b = v; g.c = RAW;
            for (Codec c : {ZSTD, D1Z, D2Z}) { Bytes y = zc(c == ZSTD ? v : num_forward(v, c - 1), lvl); if (y.size() < b.size()) { b = std::move(y); g.c = c; } } g.n = b.size(); if (o.exact) g.y = std::move(b); });
        std::vector<size_t> D(K + 1, SIZE_MAX), P(K + 1); D[0] = 0;
        for (size_t q = 0; q < e.size(); q++) { size_t v = D[e[q].i] + 24 + e[q].n; if (v < D[e[q].j]) { D[e[q].j] = v; P[e[q].j] = q; } }
        for (size_t j = K; j;) { Edge& g = e[P[j]]; cuts.push_back({g.i * GRID, std::min(N, j * GRID)}); if (o.exact) cut_enc.push_back({g.c, g.y}); j = g.i; }
        std::reverse(cuts.begin(), cuts.end()); std::reverse(cut_enc.begin(), cut_enc.end()); if (o.exact) emit(cuts, cut_enc);
    }
    if (o.rev == 1) { if (o.archive && N <= 2 * GRID) { std::vector<Cand> c{{CM7, encode_part(CM7, x)}}; emit({{0, N}}, c); } }
    else {
        const size_t big = o.archive ? o.part : PART1; Plan uni; for (size_t a = 0; a < N; a += big) uni.push_back({a, std::min(N, a + big)});
        // merge neighbouring cuts whose data prefers the same family, so CMX keeps its learned state
        Plan capped; for (auto g : cuts) for (size_t a = g.first; a < g.second; a += big) capped.push_back({a, std::min(g.second, a + big)});  // parts never exceed the profile size
        Plan merged; std::vector<int> fam; for (auto g : capped) { Bytes v = slice(g.first, g.second); size_t z = zc(v, 3).size(), d = zc(num_forward(v, 1), 3).size(); int f = std::min(z, d) * 100 > v.size() * 99 ? 0 : d * 100 < z * 90 ? 2 : 1;
            if (!fam.empty() && fam.back() == f && g.second - merged.back().first <= big) merged.back().second = g.second; else { merged.push_back(g); fam.push_back(f); } }
        std::vector<Plan> plans{uni}; if (!merged.empty() && merged != uni) plans.push_back(merged);
        for (auto& pl : plans) { std::vector<Cand> c(pl.size()); parallel(pl.size(), o.threads, [&](size_t i) { c[i] = best_part(slice(pl[i].first, pl[i].second), o, tried); }); emit(pl, c); }
    }
    r.tried = tried; if (rep) *rep = r; return best; }
} // namespace efex
