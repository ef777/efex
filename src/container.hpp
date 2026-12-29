// EFX3 container. Revision 1 is byte compatible with EFEX 3.0; revision 2 adds codecs 5..7 and 16 MiB parts.
#pragma once
#include "legacy.hpp"
#include <atomic>
#include <cstdio>
#include <string>
#include <functional>
#include <filesystem>
#include <random>
#include <map>
#include <tuple>
#include <mutex>
#include <thread>
#define ZSTD_STATIC_LINKING_ONLY
#include <zstd.h>
namespace efex {
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
// CRC-32 (IEEE), slicing by 8: the same values as the bytewise loop, several times faster on the 12-40 MiB state cache.
inline u32 crc32(const u8* p, size_t n) { static const auto t = [] { std::vector<u32> v(256 * 8); for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; v[i] = c; }
        for (u32 i = 0; i < 256; i++) for (int k = 1; k < 8; k++) v[size_t(k) * 256 + i] = v[size_t(k - 1) * 256 + i] >> 8 ^ v[v[size_t(k - 1) * 256 + i] & 255]; return v; }();
    const u32* T = t.data(); u32 c = 0xffffffffu; size_t i = 0;
    for (; i + 8 <= n; i += 8) { const u32 a = c ^ (u32(p[i]) | u32(p[i + 1]) << 8 | u32(p[i + 2]) << 16 | u32(p[i + 3]) << 24), b = u32(p[i + 4]) | u32(p[i + 5]) << 8 | u32(p[i + 6]) << 16 | u32(p[i + 7]) << 24;
        c = T[7 * 256 + (a & 255)] ^ T[6 * 256 + (a >> 8 & 255)] ^ T[5 * 256 + (a >> 16 & 255)] ^ T[4 * 256 + (a >> 24)] ^ T[3 * 256 + (b & 255)] ^ T[2 * 256 + (b >> 8 & 255)] ^ T[256 + (b >> 16 & 255)] ^ T[b >> 24]; }
    for (; i < n; i++) c = T[(c ^ p[i]) & 255] ^ (c >> 8); return ~c; }
inline u32 crc32(const Bytes& b) { return crc32(b.data(), b.size()); }
struct Store;
struct Limits { u64 max_output = u64(1) << 30; u64 max_index = 1 << 20; u64 max_window = 8 << 20; unsigned threads = 4; const Bytes* prior = nullptr; const Store* store = nullptr; const Bytes* zdict = nullptr; };
enum Codec : u8 { RAW, ZSTD, D1Z, D2Z, CM7, CMX, D1X, D2X, CMXP, CMXF, CMXB, CMXQ, CMXB2, CMXR, ZDICT, SYNTH, NCODEC };
constexpr size_t GRID = 65536, PART1 = size_t(1) << 20, PART2 = size_t(1) << 24;

// One standard zstd frame from several threads (zstd's own workers; the bytes do not depend on the worker count >= 1).
inline Bytes zmt(const Bytes& x, int level, unsigned threads) { thread_local struct C { ZSTD_CCtx* c = ZSTD_createCCtx(); ~C() { ZSTD_freeCCtx(c); } } t; ZSTD_CCtx* c = t.c; if (!c) throw Error("zstd: context");
    ZSTD_CCtx_reset(c, ZSTD_reset_session_and_parameters);  // a reused context: no allocation per file
    ZSTD_CCtx_setParameter(c, ZSTD_c_compressionLevel, level); ZSTD_CCtx_setParameter(c, ZSTD_c_checksumFlag, 0);
    // Always at least one worker, so the output is the same for every -j; jobs of at least 1 MiB keep all threads busy on mid-sized files.
    ZSTD_CCtx_setParameter(c, ZSTD_c_nbWorkers, int(std::max(1u, threads))); ZSTD_CCtx_setParameter(c, ZSTD_c_jobSize, int(std::max<size_t>(size_t(1) << 20, x.size() / 8)));
    Bytes y(ZSTD_compressBound(x.size())); const size_t n = ZSTD_compress2(c, y.data(), y.size(), x.data(), x.size());
    if (ZSTD_isError(n)) throw Error("zstd encode"); y.resize(n); return y; }
inline Bytes zc(const Bytes& x, int level = 19) { Bytes y(ZSTD_compressBound(x.size())); size_t n = ZSTD_compress(y.data(), y.size(), x.data(), x.size(), level); if (ZSTD_isError(n)) throw Error("zstd encode"); y.resize(n); return y; }
inline Bytes zd(const u8* d, size_t len, u64 cap, const Limits& L, bool exact) {
    ZSTD_FrameHeader h; if (ZSTD_getFrameHeader(&h, d, len) != 0 || h.frameType != ZSTD_frame) throw Error("zstd: frame header");
    if (h.frameContentSize == ZSTD_CONTENTSIZE_UNKNOWN || h.frameContentSize > cap || (exact && h.frameContentSize != cap)) throw Error("zstd: content size");
    if (h.dictID || h.windowSize > std::max<u64>(L.max_window, h.frameContentSize)) throw Error("zstd: window or dictionary");
    size_t f = ZSTD_findFrameCompressedSize(d, len); if (ZSTD_isError(f) || f != len) throw Error("zstd: frame length");
    thread_local struct D { ZSTD_DCtx* c = ZSTD_createDCtx(); ~D() { ZSTD_freeDCtx(c); } } t; if (!t.c) throw Error("zstd: context");
    Bytes x(size_t(h.frameContentSize)); size_t n = ZSTD_decompressDCtx(t.c, x.data(), x.size(), d, len); if (ZSTD_isError(n) || n != x.size()) throw Error("zstd: decode"); return x; }

inline void put(Bytes& o, u64 v, int n) { for (int i = 0; i < n; i++) o.push_back(u8(v >> (8 * i))); }
inline u64 get(const u8* p, int n) { u64 v = 0; for (int i = n; i--;) v = v << 8 | p[i]; return v; }
} // namespace efex
#include "synth.hpp"
namespace efex {

// Codec 8: CMX primed with an installed, immutable text. Payload: u32le CRC-32 of that text, then the coded bytes.
constexpr size_t PRIOR_MAX = size_t(4) << 20;
// Codec 14 (since 3.5): zstd-19 with a zstd dictionary given with -m, a file that starts with the zstd dictionary magic.
// Payload: u32le CRC-32 of the dictionary | one zstd frame made with it (content size stored, dictionary id 0 or its own).
inline bool is_zdict(const Bytes& D) { return D.size() >= 8 && D[0] == 0x37 && D[1] == 0xA4 && D[2] == 0x30 && D[3] == 0xEC; }
inline Bytes zdict_encode(const Bytes& D, const Bytes& x, int level = 19) { const u32 id = crc32(D); Bytes y(4 + ZSTD_compressBound(x.size())); for (int k = 0; k < 4; k++) y[size_t(k)] = u8(id >> (8 * k));
    ZSTD_CCtx* c = ZSTD_createCCtx(); if (!c) throw Error("zstd: context"); const size_t n = ZSTD_compress_usingDict(c, y.data() + 4, y.size() - 4, x.data(), x.size(), D.data(), D.size(), level); ZSTD_freeCCtx(c);
    if (ZSTD_isError(n)) throw Error("zdict: encode"); y.resize(4 + n); return y; }
// Turbo with a dictionary: the dictionary is digested once per (dictionary, level) and reused by every part and file.
struct ZCDict { const Bytes* d = nullptr; int level = 0; ZSTD_CDict* c = nullptr; u32 id = 0; ~ZCDict() { ZSTD_freeCDict(c); } };
inline ZCDict& zcdict(const Bytes& D, int level) { static std::mutex mu; static ZCDict z; std::lock_guard<std::mutex> g(mu);
    if (z.c && z.d == &D && z.level == level) return z; ZSTD_freeCDict(z.c); z.c = ZSTD_createCDict(D.data(), D.size(), level); if (!z.c) throw Error("zstd: dictionary");
    z.d = &D; z.level = level; z.id = crc32(D); return z; }
inline Bytes zdict_encode_fast(const ZCDict& z, const Bytes& x) { Bytes y(4 + ZSTD_compressBound(x.size())); for (int k = 0; k < 4; k++) y[size_t(k)] = u8(z.id >> (8 * k));
    thread_local struct C { ZSTD_CCtx* c = ZSTD_createCCtx(); ~C() { ZSTD_freeCCtx(c); } } t; if (!t.c) throw Error("zstd: context");
    const size_t n = ZSTD_compress_usingCDict(t.c, y.data() + 4, y.size() - 4, x.data(), x.size(), z.c); if (ZSTD_isError(n)) throw Error("zdict: encode"); y.resize(4 + n); return y; }
inline Bytes zdict_decode(const Bytes* D, const u8* d, size_t len, size_t n, const Limits& L = {}) {
    if (len < 4) throw Error("zdict: short"); const u32 id = u32(d[0]) | u32(d[1]) << 8 | u32(d[2]) << 16 | u32(d[3]) << 24;
    static std::mutex mu; static struct DD { const Bytes* d = nullptr; size_t n = 0; u32 crc = 0; ZSTD_DDict* p = nullptr; ~DD() { ZSTD_freeDDict(p); } } dd;  // digested and summed once per dictionary
    const ZSTD_DDict* dp = nullptr; u32 dcrc = 0;
    if (D && is_zdict(*D)) { std::lock_guard<std::mutex> g(mu); if (!dd.p || dd.d != D || dd.n != D->size()) { ZSTD_freeDDict(dd.p); dd.p = ZSTD_createDDict(D->data(), D->size()); dd.d = D; dd.n = D->size(); dd.crc = crc32(*D); if (!dd.p) throw Error("zstd: dictionary"); } dp = dd.p; dcrc = dd.crc; }
    if (!dp || dcrc != id) { char b[72]; snprintf(b, sizeof b, "zdict: this file needs dictionary %08x (-m)", id); throw Error(b); }
    d += 4; len -= 4; ZSTD_FrameHeader h; if (ZSTD_getFrameHeader(&h, d, len) != 0 || h.frameType != ZSTD_frame) throw Error("zdict: frame header");
    if (h.frameContentSize != n) throw Error("zdict: content size");
    if (h.windowSize > std::max<u64>(L.max_window, n)) throw Error("zdict: window");
    if (h.dictID && h.dictID != ZSTD_getDictID_fromDict(D->data(), D->size())) throw Error("zdict: dictionary id");
    const size_t f = ZSTD_findFrameCompressedSize(d, len); if (ZSTD_isError(f) || f != len) throw Error("zdict: frame length");
    thread_local struct C { ZSTD_DCtx* c = ZSTD_createDCtx(); ~C() { ZSTD_freeDCtx(c); } } t; ZSTD_DCtx* c = t.c; if (!c) throw Error("zstd: context"); Bytes x(n); const size_t m = ZSTD_decompress_usingDDict(c, x.data(), x.size(), d, len, dp);
    if (ZSTD_isError(m) || m != n) throw Error("zdict: decode"); return x; }
inline std::unique_ptr<Model> prior_model(const Bytes& t, size_t n, int bits, u32 fl);  // below, with the state cache
inline Bytes prior_encode(const Bytes& t, const Bytes& x) { auto m = prior_model(t, x.size(), Model::pick_bits(t.size() + x.size()), 0);
    Bytes o; for (int k = 0; k < 4; k++) o.push_back(u8(crc32(t) >> (8 * k))); Bytes y = encode_with(*m, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); return o; }
inline Bytes prior_decode(const Bytes* t, const u8* d, size_t len, size_t n) { if (len < 4) throw Error("prior: short"); const u32 id = u32(d[0]) | u32(d[1]) << 8 | u32(d[2]) << 16 | u32(d[3]) << 24;
    if (!t || crc32(*t) != id) { char b[64]; snprintf(b, sizeof b, "prior: this file needs model %08x (-m)", id); throw Error(b); }
    auto m = prior_model(*t, n, Model::pick_bits(t->size() + n), 0); return decode_with(*m, d + 4, len - 4, n); }
// Codec 11: as codec 8 with the dense table and the Markdown line context on text. Payload: u32le model crc | u8 table bits |
// u8 flags (bit 0: Markdown line context; bit 3: third SSE stage; bit 4: capital transform of the part and of the model text;
// bits 3 and 4 written since 3.3) | range coded bytes. The table size must follow the rule, so every stream has one spelling.
inline int prior_bits(size_t t, size_t n) { return Model::pick_bits(2 * (t + n), Model::WIDE); }
inline Bytes prior_encode2(const Bytes& t, const u8* d, size_t n, u32 cap) { const int bits = prior_bits(t.size(), n); const u32 fl = u32(looks_text(d, n)) | 8u | cap;
    Bytes o; for (int k = 0; k < 4; k++) o.push_back(u8(crc32(t) >> (8 * k))); o.push_back(u8(bits)); o.push_back(u8(fl)); Bytes y;
    if (cap) { const Bytes tc = cap_forward(t.data(), t.size()), xc = cap_forward(d, n); auto m = prior_model(tc, 2 * n, bits, fl); y = encode_with(*m, xc.data(), xc.size()); }
    else { auto m = prior_model(t, n, bits, fl); y = encode_with(*m, d, n); }
    o.insert(o.end(), y.begin(), y.end()); return o; }
inline Bytes prior_encode2(const Bytes& t, const Bytes& x) { Bytes p = prior_encode2(t, x.data(), x.size(), 0);
    const u32 c = pick_cap(x, looks_text(x.data(), x.size()), [&](size_t o, size_t k, u32 fl) { return prior_encode2(t, x.data() + o, k, fl).size(); });
    if (c) { Bytes q = prior_encode2(t, x.data(), x.size(), 16); if (q.size() < p.size()) p = std::move(q); } return p; }
inline Bytes prior_decode2(const Bytes* t, const u8* d, size_t len, size_t n) { if (len < 6) throw Error("prior: short"); const u32 id = u32(d[0]) | u32(d[1]) << 8 | u32(d[2]) << 16 | u32(d[3]) << 24;
    if (!t || crc32(*t) != id) { char b[64]; snprintf(b, sizeof b, "prior: this file needs model %08x (-m)", id); throw Error(b); }
    if (d[4] != prior_bits(t->size(), n) || (d[5] & ~25u) || (d[5] & 16 && !(d[5] & 8))) throw Error("prior: table or flags");
    if (d[5] & 16) { const Bytes tc = cap_forward(t->data(), t->size()); auto m = prior_model(tc, 2 * n, d[4], d[5]); return decode_cap(*m, d + 6, len - 6, n); }
    auto m = prior_model(*t, n, d[4], d[5]); return decode_with(*m, d + 6, len - 6, n); }
// Codec 10: CMX started from a model trained on the built-in prior B1. Payload as codec 5 (u16le record | flags << 11).
// One trained model per table size and process; every part starts from a copy of it.
#include "builtin_b1.inc"
constexpr size_t BMAX = size_t(256) << 10;  // largest part coded with codec 10
inline const Bytes& builtin_b1() { static const Bytes t = [] { Bytes x(B1_N); size_t n = ZSTD_decompress(x.data(), x.size(), B1_Z, sizeof B1_Z);
        if (ZSTD_isError(n) || n != B1_N || crc32(x) != B1_CRC) throw Error("builtin prior: damaged"); return x; }(); return t; }
// Codec 12 (since 3.3): as codec 10 with the 256 KiB built-in prior B2 and a fixed table of 2^19 slots; payload flags must
// hold 1 and 8, and may hold 16 (capital transform).
#include "builtin_b2.inc"
inline const Bytes& builtin_b2() { static const Bytes t = [] { Bytes x(B2_N); size_t n = ZSTD_decompress(x.data(), x.size(), B2_Z, sizeof B2_Z);
        if (ZSTD_isError(n) || n != B2_N || crc32(x) != B2_CRC) throw Error("builtin prior: damaged"); return x; }(); return t; }
inline const Bytes& builtin_prior(int pv) { return pv == 2 ? builtin_b2() : builtin_b1(); }
// The trained B1 model is cached on disk ($EFEX_CACHE, else $XDG_CACHE_HOME/efex, ~/.cache/efex or %LOCALAPPDATA%\efex):
// about 12 MiB per table size, read in milliseconds instead of retraining. EFEX_CACHE=off disables it.
inline std::string cache_dir() { std::string d; auto env = [](const char* k) { const char* v = std::getenv(k); return v ? std::string(v) : std::string(); };
    if (!(d = env("EFEX_CACHE")).empty()) { if (d == "off") return {}; } else if (!(d = env("XDG_CACHE_HOME")).empty()) d += "/efex"; else if (!(d = env("LOCALAPPDATA")).empty()) d += "\\efex"; else if (!(d = env("HOME")).empty()) d += "/.cache/efex"; else return {};
    std::error_code ec; std::filesystem::create_directories(d, ec); return d; }
inline std::string b1_cache_path(int bits, u32 flags, const char* tag = "b1", u32 crc = B1_CRC) { const std::string d = cache_dir(); if (d.empty()) return {};
    char b[96]; snprintf(b, sizeof b, "/%s-%08x-%d-%u-s%zu.state", tag, crc, bits, flags, sizeof(Model)); return d + b; }
// State file (since 3.3): "EFXH" | 64-bit check of the rest (state_hash) | key bytes | state. A wrong key, length, check or
// shape refuses the file; files of 3.2 ("EFXS", CRC-32) are refused too and rebuilt. The check guards against damage only:
// the cache is the user's own, and a state is checked for shape (Model::sane) before use.
inline u64 state_hash(const u8* p, size_t n) {  // four xxh64-style lanes, about 10 GB/s; not a cryptographic hash
    constexpr u64 P1 = 0x9E3779B185EBCA87ull, P2 = 0xC2B2AE3D27D4EB4Full; u64 a[4] = {P1 + P2, P2, 0, 0 - P1}; size_t i = 0;
    auto rl = [](u64 x, int k) { return x << k | x >> (64 - k); };
    for (; i + 32 <= n; i += 32) for (int k = 0; k < 4; k++) { u64 w; memcpy(&w, p + i + 8 * size_t(k), 8); a[k] = rl(a[k] + w * P2, 31) * P1; }
    u64 h = rl(a[0], 1) + rl(a[1], 7) + rl(a[2], 12) + rl(a[3], 18) + u64(n);
    for (; i < n; i++) h = rl(h ^ (u64(p[i]) * P1), 11) * P2;
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P1; return h ^ (h >> 32); }
inline bool state_file_load(Model& m, const std::string& p, const Bytes& key = {}) { if (p.empty()) return false;
    std::error_code ec; const auto sz = std::filesystem::file_size(p, ec); if (ec || sz < 12 + key.size() || sz > (u64(256) << 20)) return false;
    const size_t n = static_cast<size_t>(sz); HugeAlloc<u8> al; std::unique_ptr<u8, std::function<void(u8*)>> d(al.allocate(n), [n](u8* q) { HugeAlloc<u8>().deallocate(q, n); });
    FILE* f = fopen(p.c_str(), "rb"); if (!f) return false; const bool rd = fread(d.get(), 1, n, f) == n; fclose(f);
    u64 hv = 0; for (int k = 7; k >= 0; k--) hv = hv << 8 | d.get()[4 + k];
    if (!rd || memcmp(d.get(), "EFXH", 4) || hv != state_hash(d.get() + 12, n - 12)) return false;
    if (!key.empty() && memcmp(d.get() + 12, key.data(), key.size())) return false;
    return state_load(m, d.get() + 12 + key.size(), n - 12 - key.size()); }  // false: m may be partly overwritten, the caller rebuilds it
inline bool b1_cache_load(Model& m, int bits, u32 flags, const char* tag = "b1", u32 crc = B1_CRC) { if (state_file_load(m, b1_cache_path(bits, flags, tag, crc))) return true;
    m = Model(m.hist.size() - 8, bits, 0, flags); return false; }
inline void state_file_save(Model& m, const std::string& p, const Bytes& key = {}) { if (p.empty()) return; std::vector<u8> s = key; std::vector<u8> st = state_save(m); s.insert(s.end(), st.begin(), st.end());
    Bytes h{'E', 'F', 'X', 'H'}; const u64 hv = state_hash(s.data(), s.size()); for (int k = 0; k < 8; k++) h.push_back(u8(hv >> (8 * k))); const std::string t = p + "." + std::to_string(std::random_device{}()) + ".tmp";
    FILE* f = fopen(t.c_str(), "wb"); if (!f) return; bool ok = fwrite(h.data(), 1, h.size(), f) == h.size() && fwrite(s.data(), 1, s.size(), f) == s.size(); ok = fclose(f) == 0 && ok;
    std::error_code ec; if (ok) std::filesystem::rename(t, p, ec); if (!ok || ec) std::filesystem::remove(t, ec); }
inline void b1_cache_save(Model& m, int bits, u32 flags, const char* tag = "b1", u32 crc = B1_CRC) { state_file_save(m, b1_cache_path(bits, flags, tag, crc)); }
// Installed models (codecs 8 and 11): one trained base per model, table size and flags in the process, and on disk for tables
// up to 2^20 slots. The key holds the model's length, CRC-32 and FNV-1a 64, and is checked against the model given with -m.
inline u64 fnv64(const Bytes& t) { u64 h = 1469598103934665603ull; for (u8 c : t) { h ^= c; h *= 1099511628211ull; } return h; }
inline std::unique_ptr<Model> prior_model(const Bytes& t, size_t n, int bits, u32 fl) {
    const u32 crc = crc32(t); const u64 fh = fnv64(t); static std::mutex mu; static std::map<std::tuple<u32, u64, size_t, int, u32>, std::unique_ptr<Model>> base;
    std::lock_guard g(mu); auto& b = base[{crc, fh, t.size(), bits, fl}];
    if (!b) { b = std::make_unique<Model>(t.size(), bits, 0, fl); Bytes key; for (int k = 0; k < 8; k++) key.push_back(u8(u64(t.size()) >> (8 * k))); for (int k = 0; k < 4; k++) key.push_back(u8(crc >> (8 * k))); for (int k = 0; k < 8; k++) key.push_back(u8(fh >> (8 * k)));
        std::string p; const std::string d = bits <= 20 ? cache_dir() : std::string();
        if (!d.empty()) { char nm[128]; snprintf(nm, sizeof nm, "/p1-%08x-%016llx-%d-%u-s%zu.state", crc, static_cast<unsigned long long>(fh), bits, fl, sizeof(Model)); p = d + nm; }
        if (!state_file_load(*b, p, key)) { *b = Model(t.size(), bits, 0, fl); model_train(*b, t.data(), t.size()); state_file_save(*b, p, key); } }
    auto m = std::make_unique<Model>(*b); m->hist.resize(t.size() + n + 8); return m; }  // the same state as Model(t.size() + n, ...) trained on t
// Payload flags: bit 11 must be set (Markdown line context); bit 12 = table of 2^B1_WIDE slots, set exactly when that is
// larger than the 3.2 rule. The model itself sees only bit 11.
constexpr int B1_WIDE = 19;
inline u32 b1_table_flag(size_t n, int pv = 1) { return pv == 1 && Model::pick_bits(builtin_b1().size() + n) < B1_WIDE ? 2u : 0u; }
// Flag 16: the part is capital-transformed, and the base is trained on the transformed prior (its own cache file).
inline const Bytes& builtin_prior_cap(int pv) { static const Bytes t1 = cap_forward(builtin_b1().data(), builtin_b1().size()), t2 = cap_forward(builtin_b2().data(), builtin_b2().size()); return pv == 2 ? t2 : t1; }
inline std::unique_ptr<Model> b1_model(size_t n, u32 rec, u32 flags, int pv = 1) { const int bits = pv == 2 || flags & 2 ? B1_WIDE : Model::pick_bits(builtin_b1().size() + n); flags &= 25;
    const Bytes& t = flags & 16 ? builtin_prior_cap(pv) : builtin_prior(pv); const u32 crc = pv == 2 ? B2_CRC : B1_CRC;
    static std::mutex mu; static std::map<std::tuple<int, int, u32>, std::unique_ptr<Model>> base; std::lock_guard g(mu); auto& b = base[{pv, bits, flags}];
    if (!b) { b = std::make_unique<Model>(t.size() + (flags & 16 ? 2 : 1) * BMAX + 8, bits, 0, flags); if (!b1_cache_load(*b, bits, flags, "b1", crc)) { model_train(*b, t.data(), t.size()); b1_cache_save(*b, bits, flags, "b1", crc); } }
    auto m = std::make_unique<Model>(*b); m->rec = rec; m->predict(); return m; }
inline Bytes b1_encode_r(const u8* d, size_t n, u32 rec, u32 cap = 0, int pv = 1) { const u32 fl = 9 | b1_table_flag(n, pv) | cap; auto m = b1_model(n, rec, fl, pv); const u32 f = rec | fl << 11; Bytes y{u8(f), u8(f >> 8)}, b;
    if (cap) { const Bytes t = cap_forward(d, n); b = encode_with(*m, t.data(), t.size()); } else b = encode_with(*m, d, n); y.insert(y.end(), b.begin(), b.end()); return y; }
inline Bytes b1_encode_r(const Bytes& x, u32 rec) { return b1_encode_r(x.data(), x.size(), rec); }
inline Bytes b1_encode(const Bytes& x, int pv = 1) { const u32 r = find_record(x.data(), x.size()); Bytes p = b1_encode_r(x.data(), x.size(), 0, 0, pv);
    if (r) { Bytes q = b1_encode_r(x.data(), x.size(), r, 0, pv); if (q.size() < p.size()) p = std::move(q); }
    const u32 c = pick_cap(x, looks_text(x.data(), x.size()), [&](size_t o, size_t k, u32 fl) { return b1_encode_r(x.data() + o, k, 0, fl, pv).size(); });
    if (c) { Bytes q = b1_encode_r(x.data(), x.size(), 0, 16, pv); if (q.size() < p.size()) p = std::move(q); } return p; }
inline Bytes b1_decode(const u8* d, size_t len, size_t n, int pv = 1) { if (len < 2 || n > BMAX) throw Error("cmxb: size"); const u32 f = u32(d[0] | d[1] << 8), r = f & 2047;
    if (r == 1 || r > 1024) throw Error("cmxb: record length"); const u32 fl = f >> 11, g = fl & ~24u;
    if ((pv == 2 ? fl != 9 && fl != 25 : g != 1 && !(g == 3 && b1_table_flag(n))) || (fl & 16 && (r || !(fl & 8)))) throw Error("cmxb: flags");
    auto m = b1_model(n, r, fl, pv); return fl & 16 ? decode_cap(*m, d + 2, len - 2, n) : decode_with(*m, d + 2, len - 2, n); }
// ---------- shared store and codec 13 (since 3.3): retrieval-augmented coding ----------
// A store is a folder that both ends keep with the same documents, each in <id>.doc where id is a 64-bit content id
// (16 hex digits). To code a part, the encoder retrieves up to REF_K stored documents whose word pairs cover the part best,
// names them in the payload, starts from the B2 model, trains it on them (least similar first) and codes the part. The
// decoder needs the same documents: a missing one is reported by id. A file whose name does not match its content is
// ignored. Documents are matched by content, so the order in which the two stores grew does not matter.
constexpr size_t REF_K = 5, REF_CAP = size_t(1) << 20, REF_DOC_MAX = size_t(4) << 20;
struct StoreDoc { u64 id; Bytes x; std::vector<u64> pairs; };
struct Store { std::string dir; std::vector<StoreDoc> docs;
    static u64 id_of(const Bytes& x) { return state_hash(x.data(), x.size()) ^ (u64(x.size()) * 0x9E3779B97F4A7C15ull); }
    static std::vector<u64> pairs_of(const Bytes& x) { std::vector<u64> s; u64 prev = 0, cur = 1469598103934665603ull; bool in = false;
        auto end = [&] { if (in) { s.push_back(prev * 31 + cur); prev = cur; cur = 1469598103934665603ull; in = false; } };
        for (u8 c : x) { const bool w = (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || c >= 0x80; if (w) { cur = (cur ^ c) * 1099511628211ull; in = true; } else end(); }
        end(); std::sort(s.begin(), s.end()); s.erase(std::unique(s.begin(), s.end()), s.end()); return s; }
    static std::string name(u64 id) { char b[24]; snprintf(b, sizeof b, "%016llx.doc", static_cast<unsigned long long>(id)); return b; }
    explicit Store(std::string d) : dir(std::move(d)) { std::error_code ec; std::filesystem::create_directories(dir, ec);
        for (auto& e : std::filesystem::directory_iterator(dir, ec)) { const std::string f = e.path().filename().string(); if (f.size() != 20 || f.substr(16) != ".doc") continue;
            const u64 sz = e.file_size(ec); if (ec || sz > REF_DOC_MAX) continue; FILE* q = fopen(e.path().string().c_str(), "rb"); if (!q) continue;
            Bytes x(static_cast<size_t>(sz)); const bool rd = fread(x.data(), 1, x.size(), q) == x.size(); fclose(q); if (!rd || name(id_of(x)) != f) continue;
            docs.push_back({id_of(x), std::move(x), {}}); docs.back().pairs = pairs_of(docs.back().x); }
        std::sort(docs.begin(), docs.end(), [](const StoreDoc& a, const StoreDoc& b) { return a.id < b.id; }); }
    const Bytes* get(u64 id) const { auto it = std::lower_bound(docs.begin(), docs.end(), id, [](const StoreDoc& a, u64 v) { return a.id < v; }); return it != docs.end() && it->id == id ? &it->x : nullptr; }
    bool add(const Bytes& x) { if (x.empty() || x.size() > REF_DOC_MAX) return false; const u64 id = id_of(x); if (get(id)) return false;
        const std::string p = dir + "/" + name(id), t = p + "." + std::to_string(std::random_device{}()) + ".tmp"; FILE* q = fopen(t.c_str(), "wb"); if (!q) throw Error("store: cannot write " + dir);
        bool ok = fwrite(x.data(), 1, x.size(), q) == x.size(); ok = fclose(q) == 0 && ok; std::error_code ec; if (ok) std::filesystem::rename(t, p, ec); if (!ok || ec) { std::filesystem::remove(t, ec); throw Error("store: cannot write " + dir); }
        StoreDoc d{id, x, pairs_of(x)}; docs.insert(std::upper_bound(docs.begin(), docs.end(), id, [](u64 v, const StoreDoc& a) { return v < a.id; }), std::move(d)); return true; }
    // best covering documents first; ties go to the smaller document, then the smaller id, so the choice is deterministic
    std::vector<const StoreDoc*> pick(const Bytes& x) const { const std::vector<u64> p = pairs_of(x); if (p.empty()) return {};
        std::vector<std::pair<size_t, const StoreDoc*>> sc; for (auto& d : docs) { size_t h = 0; auto a = p.begin(); auto b = d.pairs.begin();
            while (a != p.end() && b != d.pairs.end()) { if (*a < *b) ++a; else if (*b < *a) ++b; else { h++; ++a; ++b; } } if (h) sc.push_back({h, &d}); }  // even a weak match helps: same language; the planner keeps codec 12 when it does not
        std::sort(sc.begin(), sc.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second->x.size() != b.second->x.size() ? a.second->x.size() < b.second->x.size() : a.second->id < b.second->id; });
        std::vector<const StoreDoc*> o; size_t tot = 0; for (auto& [h, d] : sc) { if (o.size() == REF_K) break; if (tot + d->x.size() > REF_CAP) continue; o.push_back(d); tot += d->x.size(); } return o; } };
// Codec 13 payload: u8 k (1..REF_K) | k ids, u64le, most similar first | u16le flags << 11 (9, or 25 with the capital transform) | range coded bytes.
inline std::unique_ptr<Model> ref_model(const std::vector<const Bytes*>& refs, size_t n, u32 fl) { auto m = b1_model(n, 0, fl, 2); size_t extra = 16; for (auto* r : refs) extra += (fl & 16 ? 2 : 1) * r->size() + 8;
    m->hist.resize(m->hist.size() + extra); for (size_t i = refs.size(); i-- > 0;) { if (fl & 16) { const Bytes t = cap_forward(refs[i]->data(), refs[i]->size()); model_train(*m, t.data(), t.size()); } else model_train(*m, refs[i]->data(), refs[i]->size()); }
    return m; }
inline Bytes ref_encode(const Bytes& x, const std::vector<const StoreDoc*>& rd, u32 cap) { std::vector<const Bytes*> refs; Bytes o{u8(rd.size())};
    for (auto* d : rd) { refs.push_back(&d->x); for (int k = 0; k < 8; k++) o.push_back(u8(d->id >> (8 * k))); }
    const u32 fl = 9 | cap; o.push_back(u8(fl << 11)); o.push_back(u8((fl << 11) >> 8)); auto m = ref_model(refs, x.size(), fl);
    Bytes y = cap ? [&] { const Bytes t = cap_forward(x.data(), x.size()); return encode_with(*m, t.data(), t.size()); }() : encode_with(*m, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); return o; }
inline Bytes ref_decode(const Store* st, const u8* d, size_t len, size_t n) { if (len < 1 || n > BMAX) throw Error("store: size"); const size_t k = d[0]; if (!k || k > REF_K || len < 3 + 8 * k) throw Error("store: references");
    std::vector<const Bytes*> refs; for (size_t i = 0; i < k; i++) { u64 id = 0; for (int b = 7; b >= 0; b--) id = id << 8 | d[1 + 8 * i + size_t(b)];
        const Bytes* r = st ? st->get(id) : nullptr; if (!r) { char m[96]; snprintf(m, sizeof m, "store: this file needs document %016llx (-s folder)", static_cast<unsigned long long>(id)); throw Error(m); } refs.push_back(r); }
    const u32 f = u32(d[1 + 8 * k] | d[2 + 8 * k] << 8), fl = f >> 11; if ((f & 2047) || (fl != 9 && fl != 25)) throw Error("store: flags");
    auto m = ref_model(refs, n, fl); return fl & 16 ? decode_cap(*m, d + 3 + 8 * k, len - 3 - 8 * k, n) : decode_with(*m, d + 3 + 8 * k, len - 3 - 8 * k, n); }
inline Bytes encode_part(Codec c, const Bytes& x) { switch (c) {
    case RAW: return x; case ZSTD: return zc(x); case D1Z: return zc(num_forward(x, 1)); case D2Z: return zc(num_forward(x, 2));
    case CM7: return cm7<true>(x.data(), x.size(), x.size()); case CMX: return cmx_encode(x); case CMXF: return cmx_encode<ModelFast>(x); case CMXB: return b1_encode(x); case CMXB2: return b1_encode(x, 2);
    case SYNTH: { Bytes s = synth::encode(x, 19, SIZE_MAX); if (s.empty()) throw Error("synth: unsupported input"); return s; }
    default: { Bytes t = num_forward(x, c == D1X ? 1 : 2), o; for (int k = 0; k < 4; k++) o.push_back(u8(t.size() >> (8 * k))); Bytes y = cmx_encode(t); o.insert(o.end(), y.begin(), y.end()); return o; } } }
inline Bytes decode_part(u8 c, const u8* d, size_t len, size_t n, const Limits& L) { const u64 mid = 4 + 7 * u64(n); switch (c) {
    case RAW: if (len != n) throw Error("raw: length"); return Bytes(d, d + len);
    case ZSTD: return zd(d, len, n, L, true); case D1Z: case D2Z: return num_inverse(zd(d, len, mid, L, false), c - 1, n);
    case CM7: return cm7<false>(d, len, n); case CMX: return cmx_decode(d, len, n); case CMXF: return cmx_decode<ModelFast>(d, len, n);
    case D1X: case D2X: { if (len < 4) throw Error("dx: short"); u64 t = u64(d[0]) | u64(d[1]) << 8 | u64(d[2]) << 16 | u64(d[3]) << 24; if (t > mid) throw Error("dx: length"); return num_inverse(cmx_decode(d + 4, len - 4, size_t(t)), c == D1X ? 1 : 2, n); }
    case CMXP: return prior_decode(L.prior, d, len, n); case CMXQ: return prior_decode2(L.prior, d, len, n); case CMXB: return b1_decode(d, len, n); case CMXB2: return b1_decode(d, len, n, 2); case CMXR: return ref_decode(L.store, d, len, n);
    case ZDICT: return zdict_decode(L.zdict, d, len, n, L);
    case SYNTH: return synth::decode(d, len, n, L);
    default: throw Error("unknown codec"); } }

struct Row { u64 off, poff; u32 crc; u8 codec; };
inline Bytes header(int rev, int kind, const Bytes& x, const Bytes& idx) { Bytes h{'E', 'F', 'X', '3', u8(rev), u8(kind), 0, 0}; put(h, x.size(), 8); put(h, idx.size() / 24, 4); put(h, crc32(x), 4); put(h, crc32(idx), 4); put(h, crc32(h), 4); return h; }

inline void parallel(size_t n, unsigned th, const std::function<void(size_t)>& f) { std::atomic<size_t> nx{0}; std::exception_ptr err; std::mutex mu;
    auto w = [&] { for (size_t i; (i = nx++) < n;) try { f(i); } catch (...) { std::lock_guard g(mu); if (!err) err = std::current_exception(); nx = n; } };
    std::vector<std::thread> t; for (unsigned i = 1; i < std::min<size_t>(th, n); i++) t.emplace_back(w); w(); for (auto& x : t) x.join(); if (err) std::rethrow_exception(err); }

struct Parsed { int rev, kind; u64 raw; std::vector<Row> rows; const u8* data; size_t len; u32 crc; };
inline Parsed parse(const u8* p, size_t n, const Limits& L) {
    if (n < 32) throw Error("header: short"); if (memcmp(p, "EFX3", 4)) throw Error("header: magic"); if (get(p + 28, 4) != crc32(p, 28)) throw Error("header: crc");
    Parsed r{p[4], p[5], get(p + 8, 8), {}, p + 32, n - 32, u32(get(p + 20, 4))}; u64 cnt = get(p + 16, 4);
    if (r.rev < 1 || r.rev > 2 || r.kind > (r.rev == 2 ? 3 : 2) || p[6] || p[7]) throw Error("header: unsupported"); if (r.raw > L.max_output) throw Error("header: output limit");
    if (r.kind != 2) { if (cnt || get(p + 24, 4) || (!r.raw && r.kind) || (r.kind == 0 && r.len != r.raw)) throw Error("header: fields"); return r; }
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
// Kind 3 (rev 2), long-range dedup: in text parts, repeats of 64+ bytes whose source lies in an earlier part become references, so
// independently decoded parts keep most of what a single solid part would gain. Data: varint length of R | R | T, where
// R and T are complete kind 0-2 files of the reference stream and of the remaining literal bytes. A reference is
// three varints: literal bytes before it, distance back into the output, length.
constexpr size_t DMIN = 64, DWIN = 32;
inline void varint(Bytes& o, u64 v) { while (v >= 128) { o.push_back(u8(v | 128)); v >>= 7; } o.push_back(u8(v)); }
inline u64 unvarint(const u8*& p, const u8* e) { u64 v = 0; for (int k = 0; k < 10; k++) { if (p == e) throw Error("dedup: varint"); const u8 c = *p++; v |= u64(c & 127) << (7 * k); if (c < 128) return v; } throw Error("dedup: varint"); }
struct Dedup { Bytes lit, refs; size_t covered = 0; };
inline Dedup dedup_scan(const Bytes& x, size_t P) {
    Dedup d; const size_t n = x.size(); if (n < 2 * DMIN || P < DMIN) { d.lit = x; return d; }
    constexpr int HB = 22; std::vector<u32> T(size_t(1) << HB, 0); constexpr u32 B = 0x01000193u; u32 BA = 1; for (size_t k = 0; k < DWIN; k++) BA *= B;
    auto hash_at = [&](size_t i) { u32 h = 0; for (size_t k = 0; k < DWIN; k++) h = h * B + x[i + k]; return h; };
    auto slot = [&](u32 h) { return (h * 0x9E3779B1u) >> (32 - HB); };
    // binary parts keep their bytes: removing spans there shifts record alignment, which the record contexts rely on
    std::vector<u8> text((n + P - 1) / P); for (size_t k = 0; k < text.size(); k++) text[k] = looks_text(x.data() + k * P, std::min(P, n - k * P));
    size_t i = 0, last = 0, filled = 0; u32 h = hash_at(0);
    while (i + DWIN <= n) {
        const size_t part = i / P * P;
        if (filled < part) { size_t a = filled; u32 g = hash_at(a); for (; a + DWIN <= part; a++) { if (!(a & 1)) T[slot(g)] = u32(a + 1); if (a + DWIN < n) g = g * B - BA * x[a] + x[a + DWIN]; } filled = part; }
        const u32 c = T[slot(h)];
        if (c && text[i / P]) { size_t j = c - 1; if (j < part && !memcmp(&x[j], &x[i], DWIN)) {
            size_t L = DWIN; while (i + L < n && x[j + L] == x[i + L]) L++; size_t b = 0; while (b < i - last && b < j && x[i - b - 1] == x[j - b - 1]) b++;
            if (L + b >= DMIN) { const size_t s0 = i - b; d.lit.insert(d.lit.end(), x.begin() + last, x.begin() + s0); varint(d.refs, s0 - last); varint(d.refs, i - j); varint(d.refs, L + b);
                d.covered += L + b; i = last = s0 + L + b; if (i + DWIN <= n) h = hash_at(i); continue; } } }
        if (i + DWIN < n) h = h * B - BA * x[i] + x[i + DWIN]; i++; }
    d.lit.insert(d.lit.end(), x.begin() + last, x.end()); return d; }
inline Bytes dedup_apply(const Bytes& lit, const Bytes& refs, u64 raw) {
    Bytes o; o.reserve(size_t(raw)); size_t lp = 0; const u8 *p = refs.data(), *e = p + refs.size();
    while (p < e) { const u64 g = unvarint(p, e), dist = unvarint(p, e), len = unvarint(p, e);
        if (g > lit.size() - lp || len < DMIN || o.size() + g + len > raw) throw Error("dedup: reference range");
        o.insert(o.end(), lit.begin() + lp, lit.begin() + lp + g); lp += size_t(g); if (!dist || dist > o.size()) throw Error("dedup: distance");
        size_t src = o.size() - size_t(dist); for (u64 k = 0; k < len; k++) o.push_back(o[src + k]); }
    if (o.size() + (lit.size() - lp) != raw) throw Error("dedup: length"); o.insert(o.end(), lit.begin() + lp, lit.end()); return o; }
inline Bytes unpack(const u8* p, size_t n, const Limits& L = {});
inline Bytes unpack_dedup(const Parsed& f, const Limits& L) {
    const u8 *q = f.data, *e = f.data + f.len; const u64 rl = unvarint(q, e); if (rl > u64(e - q)) throw Error("dedup: length");
    for (const u8* s : {q, q + rl}) { size_t m = s == q ? size_t(rl) : size_t(e - q - rl); if (m < 32 || s[5] > 2) throw Error("dedup: inner kind"); }
    Limits I = L; I.max_output = f.raw; Bytes R = unpack(q, size_t(rl), I), T = unpack(q + rl, size_t(e - q - rl), I); return dedup_apply(T, R, f.raw); }
inline Bytes unpack(const u8* p, size_t n, const Limits& L) { Parsed f = parse(p, n, L); Bytes x;
    if (f.kind == 3) x = unpack_dedup(f, L); else if (f.kind == 0) x.assign(f.data, f.data + f.len); else if (f.kind == 1) x = zd(f.data, f.len, f.raw, L, true);
    else { std::vector<Bytes> o(f.rows.size()); parallel(o.size(), L.threads, [&](size_t i) { o[i] = unpack_part(f, i, L); }); x.reserve(size_t(f.raw)); for (auto& b : o) x.insert(x.end(), b.begin(), b.end()); }
    if (x.size() != f.raw || crc32(x) != f.crc) throw Error("file: length or crc"); return x; }

struct Options { int rev = 2; bool archive = true; bool full = false; bool exact = false; bool mid = false; unsigned threads = 4; const Bytes* prior = nullptr; size_t part = PART1; bool dedup = true; const Store* store = nullptr; const Bytes* zdict = nullptr; int turbo = 0; bool synth = false; };  // turbo: zstd level of the production profile (0 = off); synth: codec 15 structural/wave/binrec pre-transform
struct Report { int kind = 0; size_t parts = 0; std::string codecs; size_t tried = 0; };
struct Cand { Codec c; Bytes y; };
// Selector: zstd-1 probes on the plain and delta streams decide which CMX candidates are worth running.
inline Cand best_part(const Bytes& x, const Options& o, std::atomic<size_t>& tried) {
    Cand b{RAW, x}; auto offer = [&](Codec c) { tried++; Bytes y = encode_part(c, x); if (y.size() < b.y.size()) b = {c, std::move(y)}; };
    for (Codec c : {ZSTD, D1Z, D2Z}) offer(c);
    if (o.zdict) { tried++; Bytes y = zdict_encode(*o.zdict, x); if (y.size() < b.y.size()) b = {ZDICT, std::move(y)}; }
    if (!o.archive) return b;
    if (o.mid) { offer(CMXF); return b; }  // balanced profile: the six-context model only
    const bool primed = o.prior && x.size() <= PART1;
    auto offer_prior = [&] { if (!primed) return; tried++; Bytes y = prior_encode2(*o.prior, x); if (y.size() < b.y.size()) b = {CMXQ, std::move(y)}; };
    auto offer_ref = [&] { if (!o.store || x.size() > BMAX) return; const auto rd = o.store->pick(x); if (rd.empty()) return;
        for (u32 cap : {0u, 16u}) { if (cap && !looks_text(x.data(), x.size())) break; tried++; Bytes y = ref_encode(x, rd, cap); if (y.size() < b.y.size()) b = {CMXR, std::move(y)}; } };
    if (o.full) { for (Codec c : {CMX, D1X, D2X}) offer(c); if (x.size() <= BMAX) offer(CMXB2); offer_prior(); offer_ref(); return b; }
    size_t z = zc(x, 3).size(), d1 = zc(num_forward(x, 1), 3).size(), d2 = zc(num_forward(x, 2), 3).size(), d = std::min(d1, d2);
    if (z * 100 > x.size() * 99 && d * 100 > x.size() * 99) { // near incompressible: try a 64 KiB CMX probe first
        Bytes s(x.begin(), x.begin() + std::min(x.size(), GRID)); if (cmx_encode(s).size() * 1000 > s.size() * 995) return b; }
    offer(CMX); if (x.size() <= BMAX) offer(CMXB2); if (d * 100 < z * 97) offer(d1 <= d2 ? D1X : D2X); // zstd probes mispredict CMX on delta data, so CMX always runs
    if (b.c != RAW) { offer_prior(); offer_ref(); }
    return b; }

inline Bytes pack(const Bytes& x, const Options& o = {}, Report* rep = nullptr) {
    Report r; Bytes none, best = header(o.rev, 0, x, none); best.insert(best.end(), x.begin(), x.end()); if (x.empty()) { if (rep) *rep = r; return best; }
    if (!o.turbo) { Bytes h = header(o.rev, 1, x, none), z = zc(x); h.insert(h.end(), z.begin(), z.end()); if (h.size() < best.size()) { best = h; r.kind = 1; } }
    if (o.rev == 2 && o.archive && o.dedup && x.size() > o.part) {
        Dedup d = dedup_scan(x, o.part);
        if (d.covered * 100 >= x.size() * 3) { Options q = o; q.dedup = false; Report rr; Bytes R = pack(d.refs, q), T = pack(d.lit, q, &rr);
            Bytes h = header(2, 3, x, none); varint(h, R.size()); h.insert(h.end(), R.begin(), R.end()); h.insert(h.end(), T.begin(), T.end());
            if (!o.full) { rr.kind = 3; if (rep) *rep = rr; return h; }  // the full profile also codes the plain plan and keeps the smaller
            if (h.size() < best.size()) { best = std::move(h); r = rr; r.kind = 3; } } }
    std::atomic<size_t> tried{0}; using Plan = std::vector<std::pair<size_t, size_t>>; const size_t N = x.size(), K = (N + GRID - 1) / GRID;
    auto slice = [&](size_t a, size_t b) { return Bytes(x.begin() + a, x.begin() + b); };
    auto emit = [&](const Plan& seg, std::vector<Cand>& c) { // write an indexed file for a finished plan
        Bytes idx, pay; std::string names; for (size_t i = 0; i < c.size(); i++) { put(idx, seg[i].first, 8); put(idx, pay.size(), 8); put(idx, crc32(&x[seg[i].first], seg[i].second - seg[i].first), 4); idx.push_back(c[i].c); put(idx, 0, 3); pay.insert(pay.end(), c[i].y.begin(), c[i].y.end()); names += char(c[i].c < 10 ? '0' + c[i].c : 'A' + c[i].c - 10); }  // one character per part: 0-9, then A = codec 10, B = codec 11
        Bytes h = header(o.rev, 2, x, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), pay.begin(), pay.end()); if (h.size() < best.size()) { best = std::move(h); r.kind = 2; r.parts = c.size(); r.codecs = names; r.tried = 0; } };
    if (o.turbo) {  // production profile: one pass, no search. Without a dictionary one zstd frame (kind 1); with -synth, parallel structural/wave/binrec parts (codec 15); with -m dictionary, 1 MiB parts coded with it
        if (o.synth && !o.zdict && o.rev == 2) {
            Plan pl; for (size_t a = 0; a < N; a += o.part) pl.push_back({a, std::min(N, a + o.part)});
            std::vector<Cand> c(pl.size());
            std::atomic<bool> any_synth{false};
            parallel(pl.size(), o.threads, [&](size_t i) {
                Bytes v = slice(pl[i].first, pl[i].second);
                Bytes z = synth::zc_fast(v, o.turbo);
                Bytes s = synth::encode(v, o.turbo, z.size());
                if (!s.empty() && s.size() < v.size()) { any_synth.store(true, std::memory_order_relaxed); c[i] = Cand{SYNTH, std::move(s)}; }
                else if (z.size() < v.size()) c[i] = Cand{ZSTD, std::move(z)};
                else c[i] = Cand{RAW, std::move(v)};
            });
            if (any_synth.load()) emit(pl, c);
            if (!any_synth.load() || pl.size() > 1) {
                Bytes h = header(o.rev, 1, x, none), z = zmt(x, o.turbo, o.threads); h.insert(h.end(), z.begin(), z.end());
                if (h.size() < best.size()) { best = std::move(h); r.kind = 1; r.parts = 0; r.codecs.clear(); }
            }
        } else if (!o.zdict) { Bytes h = header(o.rev, 1, x, none), z = zmt(x, o.turbo, o.threads); h.insert(h.end(), z.begin(), z.end()); if (h.size() < best.size()) { best = std::move(h); r.kind = 1; } }
        else { Plan pl; for (size_t a = 0; a < N; a += PART1) pl.push_back({a, std::min(N, a + PART1)}); std::vector<Cand> c(pl.size());
            const ZCDict& zd = zcdict(*o.zdict, o.turbo); parallel(pl.size(), o.threads, [&](size_t i) { Bytes v = slice(pl[i].first, pl[i].second); Bytes y = zdict_encode_fast(zd, v); c[i] = y.size() < v.size() ? Cand{ZDICT, std::move(y)} : Cand{RAW, std::move(v)}; }); emit(pl, c); }
        if (rep) *rep = r; return best; }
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
// A model file given with -m may itself be an EFX3 file; its unpacked text is cached under the FNV-1a 64 of the file,
// with the text's CRC-32 (a CMX-packed 256 KB model takes over a second to unpack).
inline Bytes unpack_model(const Bytes& f) { if (f.size() < 4 || memcmp(f.data(), "EFX3", 4)) return f;
    const std::string d = cache_dir(); const u64 fh = fnv64(f); std::string p; if (!d.empty()) { char nm[96]; snprintf(nm, sizeof nm, "/t1-%016llx-%zu.txt", static_cast<unsigned long long>(fh), f.size()); p = d + nm; }
    if (!p.empty()) { std::error_code ec; const auto sz = std::filesystem::file_size(p, ec);
        if (!ec && sz >= 16 && sz <= PRIOR_MAX + 16) { FILE* q = fopen(p.c_str(), "rb"); Bytes c(static_cast<size_t>(sz)); const bool rd = q && fread(c.data(), 1, c.size(), q) == c.size(); if (q) fclose(q);
            if (rd && !memcmp(c.data(), "EFXT", 4) && get(&c[8], 8) == fh) { Bytes t(c.begin() + 16, c.end()); if (crc32(t) == u32(get(&c[4], 4))) return t; } } }
    Bytes t = unpack(f.data(), f.size()); if (p.empty()) return t;
    Bytes c{'E', 'F', 'X', 'T'}; put(c, crc32(t), 4); put(c, fh, 8); c.insert(c.end(), t.begin(), t.end());
    const std::string tmp = p + "." + std::to_string(std::random_device{}()) + ".tmp"; FILE* q = fopen(tmp.c_str(), "wb"); if (!q) return t;
    bool ok = fwrite(c.data(), 1, c.size(), q) == c.size(); ok = fclose(q) == 0 && ok; std::error_code ec; if (ok) std::filesystem::rename(tmp, p, ec); if (!ok || ec) std::filesystem::remove(tmp, ec); return t; }
} // namespace efex
