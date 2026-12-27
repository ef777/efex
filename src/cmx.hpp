// EFEX 3.1 CMX: integer-only context mixing codec (codec id 5, format revision 2).
// Every table is derived with integer arithmetic, so encoder and decoder agree on any platform.
#pragma once
#include "captx.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <new>
#if defined(__linux__)
#include <sys/mman.h>
#endif
#if defined(_MSC_VER)
#include <xmmintrin.h>
#define EFEX_PREFETCH(p) _mm_prefetch((const char*)(p), _MM_HINT_T0)
#else
#define EFEX_PREFETCH(p) __builtin_prefetch(p)
#endif
namespace efex {
using Bytes = std::vector<uint8_t>;
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t;
using i16 = int16_t; using i32 = int32_t; using i64 = int64_t;

#ifndef EFEX_TICK
#define EFEX_TICK(k)
#endif
#ifdef EFEX_TUNE
struct Tune { int v[16]; };
inline Tune tune = {{0, 6, 40, 60, 400, 6, 0, 5, 20, 0, 0, 0, 0, 0, 0, 0}};
#define T_(i, d) (tune.v[i])
#else
#define T_(i, d) (d)
#endif

// ---------- logistic tables: 256 units per nat, 16-bit probabilities ----------
constexpr int ZMAX = 2815;
struct Logistic {
    u16 sq[2 * ZMAX + 1]; i16 st[4096];
    Logistic() {
        // exp(1/256) in Q40, repeated multiplication with rounding.
        const u64 ONE = u64(1) << 40; u64 step = 0, term = ONE;
        for (int k = 1; k < 12; k++) { step += term; term = term / (256u * k); }
        // squash(x) = e/(1+e); keep e in Q32 (e^11 < 2^16)
        u64 e = u64(1) << 32;
        for (int x = 0; x <= ZMAX; x++) {
            u64 den = ((u64(1) << 32) + e) >> 16;
            u64 p = e / den; if (p > 65535) p = 65535;
            sq[ZMAX + x] = u16(std::min<u64>(p, 65535)); sq[ZMAX - x] = u16(std::max<u64>(65536 - p, 1));
            u64 hi = e >> 24, lo = e & 0xffffff;              // e * step >> 40 without 128 bits
            e = ((hi * (step >> 16)) + ((lo * (step >> 16)) >> 24));
        }
        int x = -ZMAX;
        for (int i = 0; i < 4096; i++) { u32 p = u32(i) * 16 + 8; while (x < ZMAX && sq[ZMAX + x] < p) x++; st[i] = i16(x); }
    }
};
inline const Logistic LG;
inline int squash(int x) { return LG.sq[ZMAX + (x < -ZMAX ? -ZMAX : x > ZMAX ? ZMAX : x)]; }
inline int stretch(u32 p16) { return LG.st[p16 >> 4]; }

// ---------- bit history states ----------
struct States {
    u8 next[256][2]; u8 n0[256], n1[256]; int count = 0;
    // id 0 = empty; ids 1..30 = exact histories of length 1..4; the rest are (n0,n1,last).
    static bool ok(int a, int b) {
        int lo = std::min(a, b), hi = std::max(a, b);
        static const int lim[] = {41, 30, 12, 7, 5, 5};
        return lo <= 5 && hi <= lim[lo];
    }
    States() {
        static int id[48][48][2]; memset(id, -1, sizeof id); memset(next, 0, sizeof next);
        int cnt = 0; n0[0] = n1[0] = 0; cnt = 1;
        for (int len = 1; len <= 4; len++) for (int h = 0; h < (1 << len); h++) {
            int o = 0; for (int k = 0; k < len; k++) o += (h >> k) & 1;
            n0[cnt] = u8(len - o); n1[cnt] = u8(o); cnt++;
        }
        const int first = cnt; static u8 last[256];
        // quantised long runs keep the table within 256 entries
        auto allowed = [](int a, int b) {
            if (!ok(a, b)) return false; int hi = std::max(a, b), lo = std::min(a, b);
            if (lo == 0) return hi <= 12 || hi == 16 || hi == 20 || hi == 26 || hi == 33 || hi == 41;
            if (lo == 1) return hi <= 10 || hi == 13 || hi == 17 || hi == 23 || hi == 30;
            return true; };
        for (int s = 5; s <= 60; s++) for (int a = 0; a <= s && a < 48; a++) { int b = s - a; if (b >= 48 || !allowed(a, b)) continue;
            for (int l = 0; l < 2; l++) { if ((l ? b : a) == 0) continue; if (cnt >= 256) throw std::logic_error("states");
                id[a][b][l] = cnt; n0[cnt] = u8(a); n1[cnt] = u8(b); last[cnt] = u8(l); cnt++; } }
        count = cnt;
        auto step = [&](int a, int b, int y) {
            int& w = y ? b : a; int& o = y ? a : b;
            if (o > 2) o = o < 5 ? o - 1 : o < 9 ? 4 : o < 17 ? 5 : 6;
            int t = w + 1; for (int u = t; u < 48; u++) { if (allowed(y ? o : u, y ? u : o)) { t = u; break; } if (u == 47) t = -1; }
            if (t > 0 && allowed(y ? o : t, y ? t : o)) w = t;
            while (!allowed(a, b)) { if (o > w && o > 0) o--; else w--; }
            while (a + b < 5) { w++; if (!allowed(a, b)) { w--; break; } }
            return id[a][b][y]; };
        int s = 1;
        for (int len = 1; len <= 4; len++) for (int h = 0; h < (1 << len); h++, s++) for (int y = 0; y < 2; y++)
            next[s][y] = u8(len < 4 ? ((2 << len) - 1) + (h * 2 + y) : step(n0[s], n1[s], y));
        next[0][0] = 1; next[0][1] = 2;
        for (; s < cnt; s++) for (int y = 0; y < 2; y++) {
            // probabilistic growth is avoided: long quantised runs advance one level at a time
            next[s][y] = u8(step(n0[s], n1[s], y)); }
        (void)first; (void)last;
    }
};
inline const States ST;

struct Conf { u8 c[256]; Conf() { for (int i = 0; i < 256; i++) c[i] = u8(std::min(int(ST.n0[i]) + ST.n1[i], 8)); } };
inline const Conf CONF;
struct Total { u8 c[256]; Total() { for (int i = 0; i < 256; i++) c[i] = u8(ST.n0[i] + ST.n1[i]); } };
inline const Total TOT;
struct Recip { i32 r[1024]; Recip() { for (int i = 0; i < 1024; i++) r[i] = i32(65536 * 2 / (2 * i + 3)); } };
inline const Recip RC;

// adaptive probability: high 22 bits p, low 10 bits count
// Allocator for the big hash table: on Linux, blocks of 4 MiB and more are 2 MiB aligned and marked for transparent huge
// pages. Page faults and TLB misses then drop: opening a small file takes about a third less time, CMX runs about 10% faster.
template <class T> struct HugeAlloc { using value_type = T; HugeAlloc() = default; template <class U> HugeAlloc(const HugeAlloc<U>&) {}
    static constexpr size_t BIG = size_t(4) << 20, PAGE = size_t(2) << 20, AL = alignof(T) > 64 ? alignof(T) : 64;
    T* allocate(size_t n) { const size_t b = n * sizeof(T);
#if defined(__linux__)
        if (b >= BIG) { const size_t r = (b + PAGE - 1) / PAGE * PAGE; void* p = std::aligned_alloc(PAGE, r); if (!p) throw std::bad_alloc(); madvise(p, r, MADV_HUGEPAGE); return static_cast<T*>(p); }
#endif
        return static_cast<T*>(::operator new(b, std::align_val_t(AL))); }  // keeps alignas(T): AVX2 code loads slots aligned
    void deallocate(T* p, size_t n) {
#if defined(__linux__)
        if (n * sizeof(T) >= BIG) { std::free(p); return; }
#endif
        ::operator delete(p, std::align_val_t(AL)); }
    friend bool operator==(const HugeAlloc&, const HugeAlloc&) { return true; } };
struct AMap {
    std::vector<u32> t; u32 idx = 0; int lim;
    explicit AMap(size_t n = 1, int l = 255) : t(n, 1u << 31), lim(l) {}
    int p(u32 i) { idx = i; return int(t[i] >> 16); }
    void upd(int y) { bump(t[idx], y, lim); }
    static void bump(u32& v, int y, int lim) { int n = int(v & 1023), p = int(v >> 10);
        i32 tgt = y ? (1 << 22) - 1 : 0; p += i32((i64(tgt - p) * RC.r[n]) >> 16);
        v = (u32(p) << 10) | u32(n < lim ? n + 1 : n); }
};

struct alignas(64) Slot { u16 chk; u16 p[15]; u8 s[15]; u8 pad[17]; };
static_assert(sizeof(Slot) == 64, "slot");
inline const Slot FRESH = [] { Slot s{}; for (auto& p : s.p) p = 32768; return s; }();

constexpr u32 PHI = 0x9E3779B1u;
inline u32 hs(u32 a, u32 b) { u32 h = (a + 0x7f4a7c15u) * PHI; h ^= h >> 15; h = (h + b) * 0x85EBCA6Bu; return h ^ (h >> 13); }

#if defined(_MSC_VER)
#define EFEX_RESTRICT __restrict
#else
#define EFEX_RESTRICT __restrict__
#endif
template <int NW> inline i32 mix_dot(const i32* EFEX_RESTRICT x, const i32* EFEX_RESTRICT W) { i32 s = 0; for (int j = 0; j < NW; j++) s += (x[j] * (W[j] >> 4)) >> 8; return s; }
template <int NW> inline void mix_train(const i32* EFEX_RESTRICT x, i32* EFEX_RESTRICT W, i32 e) {
    for (int j = 0; j < NW; j++) { i32 v = W[j] + ((x[j] * e + 32768) >> 16); v = v > 524287 ? 524287 : v; W[j] = v < -524288 ? -524288 : v; } }

// FAST = codec 9: six contexts (orders 1-4, word, predicted byte), one weight set, one SSE stage.
template <bool FAST> struct ModelT {
    static constexpr int NC = FAST ? 6 : 11;  // hashed contexts
#ifdef EFEX_EXT
    static constexpr int NI = NC * 2 + 4;     // research hook: one extra expert supplied per bit
#else
    static constexpr int NI = NC * 2 + 2;
#endif
    static constexpr int NW = (NI + 7) & ~7, NS = FAST ? 1 : 3;  // mixer width (multiple of 8) and weight sets
    // history
    u32 pos = 0; std::vector<u8> hist;
    u32 c0 = 1, c4 = 0, c8 = 0; int bc = 0;
    // hashed contexts
    using SlotVec = std::vector<Slot, HugeAlloc<Slot>>;
    int bits; SlotVec table; u32 mask; u32 h[NC]{}; u32 sl[NC]{};  // indices, so that a Model can be copied
    std::vector<u32> sm;                  // indirect history maps, NC x 256
    // words, Turkish and field state
    u32 word = 0, word1 = 0, wlen = 0; u8 lead = 0;
    u32 field = 0, foff = 0, fhash = 0; std::vector<u32> prevF, curF;
    u32 mdl = 0, lpos = 0, pipes = 0, fence = 0, lhead = 0;  // Markdown line state
    // match model
    std::vector<u32> mt; u32 mmask; u32 mptr = 0, mlen = 0; AMap mm; u32 mctx = 0; int mbit = -1; std::vector<u32> mt2;
    // mixers
    alignas(32) i32 in[NW]{}; std::vector<i32> w[NS]; u32 sel[NS]{}; int o1[NS]{}; int st1[NS]{}; std::vector<i32> w2; u32 sel2 = 0;
    AMap a1, a2, a3; int px = 0, pr = 32768; u32 nbits = 0; int hits = 0; bool sse3 = false;  // sse3: flag 8, a third SSE keyed by match state

    static int pick_bits(size_t n, int cap = 0) { if (!cap) cap = T_(8, 20); int b = 10; while (b < cap && (size_t(1) << b) < n / 2 * 3) b++; return b; }
    static constexpr int WIDE = 22;  // table limit when payload flag bit 12 is set (EFEX 3.2: inputs over about 700 KB)

#ifdef EFEX_EXT
    std::vector<i16> ext; size_t ext_off = 0;
    static inline int FLR = 24; i32 fw[64 * 3]; u32 fsel = 0; int fin[3] = {0, 0, 0}, fpx = 0; bool fw_init = false;  // research: final mixer of CMX and the external expert
#endif
    u32 rec = 0; // record length chosen by the encoder, 0 = text/fields
    u32 mdv = 0;  // payload flag bit 11: Markdown line context instead of the sparse one (0 = EFEX 3.1 streams)
    ModelT(size_t n_total, int b, u32 rec_ = 0, u32 flags = 0) : bits(b), table(size_t(1) << b), mask((1u << b) - 1),
        mm(64 * 2, 1023), a1(1024 * 33, 127), a2(65536 * 33 / 4, 127), a3(!FAST && (flags & 8) ? 12288 * 33 : 1, 127) {
        rec = rec_; mdv = flags & 1; sse3 = !FAST && (flags & 8); hist.resize(n_total + 8);
        sm.assign(NC * 256, 1u << 31);
        for (int i = 0; i < NC; i++) {
            for (int s = 0; s < ST.count; s++) { u32 a = ST.n0[s], c = ST.n1[s];
                u32 p = ((c * 2 + 1) * 65536u) / ((a + c) * 2 + 2); sm[size_t(i) * 256 + size_t(s)] = (std::min(p, 65535u) << 16); } }
        if constexpr (FAST) a2 = AMap(1, 127);
        for (auto* a : {&a1, &a2, &a3}) for (size_t i = 0; i < a->t.size(); i++) a->t[i] = u32(squash((int(i % 33) - 16) * 176)) << 16 | 6;
        int mb = std::min(18, std::max(10, b)); mt.assign(size_t(1) << mb, 0); mt2.assign(size_t(1) << mb, 0); mmask = (1u << mb) - 1;
        static const int sizes[3] = {1024, 1024, 2048};
        for (int k = 0; k < NS; k++) w[k].assign(size_t(sizes[k]) * NW, 65536 * T_(5, 6) / 64);
        w2.assign(256 * NS, 65536 / NS);
        prevF.assign(256, 0); curF.assign(256, 0);
        contexts(); predict();
    }

    u32 page[NC]{};
    // Every member, for the state cache (cmx_state below). Keep in step with the declarations above.
    template <class F> void visit(F&& f) {
        f(pos); f(hist); f(c0); f(c4); f(c8); f(bc); f(bits); f(table); f(mask); f(h); f(sl); f(sm); f(word); f(word1); f(wlen); f(lead);
        f(field); f(foff); f(fhash); f(prevF); f(curF); f(mdl); f(lpos); f(pipes); f(fence); f(lhead); f(mt); f(mmask); f(mptr); f(mlen); f(mm);
        f(mctx); f(mbit); f(mt2); f(in); for (auto& v : w) f(v); f(sel); f(o1); f(st1); f(w2); f(sel2); f(a1); f(a2); f(a3); f(px); f(pr); f(nbits);
        f(hits); f(rec); f(mdv); f(page); }
    // Message mode: start from a copy of a trained base, then after each message restore it by copying every member
    // except the slot table, of which only the slots looked up since the last restore are copied back.
    // The match tables, mixer rows, SSE tables and history are journaled the same way; the small members are copied.
    bool journal = false; std::vector<u32> jr, jm, jw, ja;  // not part of the state
    void start_journal() { journal = true; jr.assign(sl, sl + NC); jm.clear(); jw.clear(); ja.clear(); }  // the next update writes to slots the base looked up
    void restore(const ModelT& b) {
        std::vector<const void*> src; const_cast<ModelT&>(b).visit([&](auto& m) { src.push_back(&m); }); size_t k = 0; const u32 p0 = pos;
        visit([&](auto& m) { using T = std::remove_reference_t<decltype(m)>; const T& s = *static_cast<const T*>(src[k++]);
            if constexpr (std::is_same_v<T, SlotVec>) { for (u32 j : jr) m[j] = s[j]; }
            else if constexpr (std::is_same_v<T, std::vector<u8>>) { if (&m == &hist && m.size() == s.size() && b.pos <= p0) { const size_t e = std::min<size_t>(size_t(p0) + 8, m.size()); memcpy(m.data() + b.pos, s.data() + b.pos, e - b.pos); } else m = s; }
            else if constexpr (std::is_same_v<T, std::vector<u32>>) { if ((&m == &mt || &m == &mt2) && m.size() == s.size()) { for (u32 j : jm) m[j] = s[j]; } else m = s; }
            else if constexpr (std::is_same_v<T, std::vector<i32>>) { int q = -1; for (int z = 0; z < NS; z++) if (&m == &w[z]) q = z;
                if (q >= 0 && m.size() == s.size()) { for (u32 j : jw) if (int(j >> 24) == q) memcpy(&m[size_t(j & 0xffffff) * NW], &s[size_t(j & 0xffffff) * NW], NW * sizeof(i32)); } else m = s; }
            else if constexpr (std::is_same_v<T, AMap>) { if ((&m == &a1 || &m == &a2) && m.t.size() == s.t.size()) { for (u32 j : ja) if (j < m.t.size()) m.t[j] = s.t[j]; m.idx = s.idx; }
                else if (&m == &a3 && m.t.size() == s.t.size()) { for (u32 j : ja) if (j >> 31 && (j & 0x7fffffffu) < m.t.size()) m.t[j & 0x7fffffffu] = s.t[j & 0x7fffffffu]; m.idx = s.idx; } else m = s; }
            else if constexpr (std::is_array_v<T>) memcpy(&m, &s, sizeof m); else m = s; });
        jr.assign(sl, sl + NC); jm.clear(); jw.clear(); ja.clear(); }
    // Indices that a damaged state could push out of range; checked after loading.
    bool sane() const { const size_t T = table.size(); if (T != (size_t(1) << bits) || mask != T - 1 || pos + 8 > hist.size() || bc < 0 || bc > 7) return false;
        for (int i = 0; i < NC; i++) if (sl[i] >= T || (page[i] | 63) >= T) return false;
        if (mbit < -1 || mbit > 1) return false;
        if (mptr >= hist.size() || (mmask + 1) != mt.size() || mt.size() != mt2.size() || field >= prevF.size() || prevF.size() != 256 || curF.size() != 256) return false;
        for (u32 v : mt) if (v > pos) return false; for (u32 v : mt2) if (v > pos) return false;
        for (const AMap* a : {&mm, &a1, &a2, &a3}) if (a->idx >= a->t.size()) return false;
        for (int k = 0; k < NS; k++) if ((size_t(sel[k]) + 1) * NW > w[k].size()) return false;
        return sel2 < 256 && c0 >= 1 && c0 < 256 && rec <= 1024 && mdv <= 1; }
    Slot* find(u32 ix, u16 ck) {
        if (!ck) ck = 1;
        Slot* a = &table[ix]; if (a->chk == ck) return a;
        Slot* b = &table[ix ^ 1]; if (b->chk == ck) return b;
        auto pri = [](const Slot* s) { return s->chk ? 1 + ST.n0[s->s[0]] + ST.n1[s->s[0]] : 0; };
        if (pri(b) < pri(a)) a = b;
        *a = FRESH; a->chk = ck; return a;
    }
    void lookup() { // at nibble boundaries; both nibbles of a byte stay within one 4 KiB page (64 slots)
        u32 ix[NC]; u16 ck[NC];
        for (int i = 0; i < NC; i++) {
            u32 x = ((bc ? hs(h[i], c0) : h[i]) + u32(i) * 0x6C8E9CF5u) * PHI; x ^= x >> 16; const u32 y = x * 0x2545F491u; ck[i] = u16(x);
            if (!bc) page[i] = y >> (32 - bits) & ~63u;
            ix[i] = page[i] | (y >> 8 & 63); EFEX_PREFETCH(&table[ix[i]]); }
        for (int i = 0; i < NC; i++) sl[i] = u32(find(ix[i], ck[i]) - table.data());
        if (journal) jr.insert(jr.end(), sl, sl + NC);
    }

    // ---------- Turkish-aware letter folding; only reads already coded bytes ----------
    void letters(u8 c) {
        u32 L = 0; // folded letter code, 0 = not a letter
        if (lead) {
            u32 k = u32(lead) << 8 | c; lead = 0;
            switch (k) { // upper -> lower for Turkish letters
                case 0xC387: k = 0xC3A7; break; case 0xC396: k = 0xC3B6; break; case 0xC39C: k = 0xC3BC; break;
                case 0xC49E: k = 0xC49F; break; case 0xC59E: k = 0xC59F; break; case 0xC4B0: k = 'i'; break; default: break; }
            L = k;
        } else if (c >= 0xC3 && c <= 0xDF) { lead = c; return; }
        else if (c >= 'a' && c <= 'z') L = c;
        else if (c >= 'A' && c <= 'Z') L = c == 'I' ? 0xC4B1 : c + 32;
        else if (c >= 0x80) L = c;
        if (!L) {
            if (wlen) { word1 = word; }
            word = wlen = 0; return;
        }
        word = hs(word, L); wlen++;
    }
    void markdown(u8 c) { // line kind from its first bytes; fenced code toggles on ``` at line start
        if (c == '\n') { if (lhead == ('`' | '`' << 8 | '`' << 16)) fence ^= 1; mdl = fence ? 9 : 0; lpos = 0; pipes = 0; lhead = 0; return; }
        if (lpos < 3) lhead |= u32(c) << (8 * lpos);
        if (lpos == 0 && !fence) mdl = c == '#' ? 1 : c == '-' || c == '*' || c == '+' ? 2 : c == '|' ? 3 : c == '>' ? 4 : c == ' ' || c == '\t' ? 5 : c >= '0' && c <= '9' ? 6 : c == '`' ? 7 : c == '!' || c == '[' ? 8 : 10;
        if (c == '|') pipes++; lpos++; }
    void fields(u8 c) {
        if (c == '\n') { std::swap(prevF, curF); std::fill(curF.begin(), curF.end(), 0u); field = 0; foff = 0; fhash = 0; curF[0] = pos; return; }
        bool alnum = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 128;
        if (!alnum) { if (field < 255) field++; curF[field] = pos; foff = 0; fhash = c; }
        else { foff++; fhash = hs(fhash, c); }
    }
    void contexts() {
        u32 c1 = c4 & 0xff; int i = 0; u32 H[11];
        u32 up = 0, up2 = 0; if (prevF[field]) { u32 q = prevF[field] + foff; if (q < pos) up = hist[q]; if (q + 1 < pos) up2 = hist[q + 1]; }
        H[i++] = hs(c1, 1);
        H[i++] = hs(c4 & 0xffff, 2);
        H[i++] = hs(c4 & 0xffffff, 3);
        H[i++] = hs(c4, 4);
        H[i++] = hs(c4, 6 + ((c8 & 0xffff) << 8));
        H[i++] = hs(word, 7 + (u32(lead) << 8) + (wlen ? 0 : c1 << 16));
        H[i++] = hs(hs(word, word1), 8 + (u32(lead) << 8) + (wlen ? 0 : c1 << 16));
        if (rec) { // binary records: bytes one and two rows above, plus column
            auto at = [&](u32 d) { return pos >= d ? u32(hist[pos - d]) : 0u; }; const u32 a = at(rec), b = at(2 * rec), col = pos % rec;
            H[4] = hs(((a + c1 - at(rec + 1)) & 255) | a << 8, 24); H[5] = hs(a | c1 << 8, 22); H[6] = hs(a | col << 8, 23); H[7] = hs(a | b << 8 | at(rec + 1) << 16, 20); H[8] = hs(c1 | col << 8, 21); }
        else {
        H[i++] = hs(up | up2 << 8 | c1 << 16, 10);                                                   // field above
        H[i++] = hs(fhash, 11 + (field << 8)); }
        i = 9;                                                      // column + field prefix
        H[i++] = hs(mlen ? hist[mptr] | std::min(mlen, 15u) << 8 : 0, 12 + (c1 << 16));              // predicted byte
        { const int v = mdv ? 3 : 0; // last context: sparse (3.1) or Markdown line kind + table column + word
          H[i++] = v == 0 ? hs(c4 & 0xffff00, 13) : v == 1 ? hs(mdl | std::min(pipes, 15u) << 4 | (c4 & 0xffff) << 8, 14) : v == 2 ? hs(mdl | std::min(lpos, 31u) << 4 | c1 << 9, 15) : hs(mdl | std::min(pipes, 15u) << 4 | word << 8, 16); }
        if constexpr (FAST) { static constexpr int pick[6] = {0, 1, 2, 3, 5, 9}; for (int j = 0; j < 6; j++) h[j] = H[pick[j]]; } else for (int j = 0; j < 11; j++) h[j] = H[j];                                                              // sparse, for records
    }
    void byte_done() {
        EFEX_TICK(0);
        u8 c = u8(c0); hist[pos++] = c; c8 = c8 << 8 | c4 >> 24; c4 = c4 << 8 | c; c0 = 1; bc = 0;
        letters(c); fields(c); markdown(c);
        if (mlen && hist[mptr] == c) { if (mlen < 65535) mlen++; mptr++; } else mlen = 0;
        if (pos >= 4) {
            u32 a = (hs(c4, 99)) & mmask, b = (hs(c4, 77 + ((c8 & 0xffffff) << 8))) & mmask;
            if (!mlen) for (u32 cand : {mt2[b], mt[a]}) if (cand && !mlen) { u32 l = 0; while (l < 40 && cand > l && hist[cand - 1 - l] == hist[pos - 1 - l]) l++; if (l >= u32(T_(7, 5))) { mlen = l; mptr = cand; } }
            mt[a] = pos; mt2[b] = pos; if (journal) { jm.push_back(a); jm.push_back(b); }
        }
        contexts();
        EFEX_TICK(7);
    }
    static u32 lenq(u32 l) { return l < 16 ? l : l < 24 ? 16 : l < 32 ? 17 : l < 48 ? 18 : l < 64 ? 19 : l < 128 ? 20 : l < 256 ? 21 : l < 512 ? 22 : 23; }

    void predict() {
        EFEX_TICK(3);
        if (bc == 0 || bc == 4) lookup();
        EFEX_TICK(4);
        const u32 node = bc < 4 ? c0 - 1 : (c0 & ((1u << (bc - 4)) - 1)) + (1u << (bc - 4)) - 1;
        hits = 0; const Slot* tab = table.data();
        for (int i = 0; i < NC; i++) {
            const Slot* s = tab + sl[i]; const u8 x = s->s[node];
            const int on = -int(x != 0);   // branch-free: unseen contexts contribute zero
            in[2 * i] = stretch(sm[size_t(i) * 256 + x] >> 16) & on; in[2 * i + 1] = (stretch(s->p[node]) * CONF.c[x]) >> 3;
            hits += (i < 5) & on;
        }
        mbit = -1; int k = NC * 2; in[k] = in[k + 1] = 0; u32 mq = 0;
        if (mlen) { u32 e = u32(hist[mptr]) | 256; if ((e >> (8 - bc)) == c0) { mbit = (e >> (7 - bc)) & 1; mq = lenq(mlen);
            int p = stretch(u32(mm.p(mq * 2))); in[k] = mbit ? p : -p; int c = int(std::min(mlen, 32u)) * 16; in[k + 1] = mbit ? c : -c; } else mlen = 0; }
#ifdef EFEX_EXT
        { size_t q = size_t(pos) * 8 + size_t(bc) - ext_off; in[NC * 2 + 2] = q < ext.size() ? ext[q] : 0; }
#endif
        const u32 c2 = c4 >> 8 & 0xff;
        sel[0] = (u32(hits) * 8 + u32(bc)) * 8 + (mbit < 0 ? 0 : 1 + std::min(mq / 4, 6u));
        if constexpr (!FAST) {  // codec 9 has one weight set
        sel[1] = T_(12, 0) ? (mdl * 4 + (wlen == 0 ? 0 : wlen < 4 ? 1 : wlen < 7 ? 2 : 3)) * 8 + u32(bc) : c2 + 256 * (wlen == 0 ? 0 : wlen < 4 ? 1 : wlen < 7 ? 2 : 3);
        sel[2] = rec ? (pos % rec) % 256 * 8 + u32(bc) : (std::min(field, 31u) * 8 + std::min(foff, 7u)) * 8 + u32(bc); }
        EFEX_TICK(5);
        i32 acc = 0; sel2 = c0;
        for (int m = 0; m < NS; m++) {
            const i32* W = &w[m][size_t(sel[m]) * NW]; i32 sum = mix_dot<NW>(in, W) >> 4; st1[m] = std::clamp(sum, -ZMAX, ZMAX); o1[m] = squash(st1[m]);
            acc += (st1[m] * (w2[size_t(sel2) * NS + m] >> 4)) >> 4;
        }
        px = std::clamp(acc >> 8, -ZMAX, ZMAX); int p0 = squash(px);
        EFEX_TICK(6);
        // SSE with interpolation between 33 buckets
        auto apm = [&](AMap& a, u32 c, int& wt) { int s = px + ZMAX + 1, b = s / 176, f = s % 176; u32 ix = c * 33 + u32(b);
            int r = int((i64(a.t[ix] >> 16) * (176 - f) + i64(a.t[ix + 1] >> 16) * f) / 176); a.idx = ix + (f >= 88); wt = r; return r; };
        int r1, r2 = 0; apm(a1, c0 | (mbit < 0 ? 0 : 256 + 256 * u32(mbit)), r1); if constexpr (!FAST) apm(a2, (hs(c4 & 0xffff, c0) >> 8) & 16383, r2);
        int p = FAST ? (p0 + r1 + 1) >> 1 : (p0 * 2 + r1 + r2 + 2) >> 2;
        if (sse3) { int r3; apm(a3, (std::min(u32(mlen), 15u) * 3 + u32(mbit + 1)) * 256 + c0, r3); p = (p0 * 2 + r1 * 3 + r2 * 3 + r3 * 2 + 5) / 10; }
        pr = std::clamp(p, 24, 65536 - 24);
        if (mlen >= 32 || px > 2300 || px < -2300) pr = std::clamp(p, 2, 65534);
#ifdef EFEX_EXT
        if (!fw_init) { for (int i = 0; i < 64; i++) { fw[i * 3] = 22000; fw[i * 3 + 1] = 46000; fw[i * 3 + 2] = 0; } fw_init = true; }
        { int e = fin[1] = in[NC * 2 + 2]; fin[0] = stretch(u32(pr)); fin[2] = 256; int a = e < 0 ? -e : e;
          fsel = u32(bc) * 8 + u32(std::min(a / 192, 7)); const i32* W = &fw[fsel * 3];
          fpx = std::clamp(int((i64(fin[0]) * W[0] + i64(fin[1]) * W[1] + i64(fin[2]) * W[2]) >> 16), -ZMAX, ZMAX);
          pr = std::clamp(squash(fpx), 2, 65534); }
#endif
    }
    void update(int y) {
        const u32 node = bc < 4 ? c0 - 1 : (c0 & ((1u << (bc - 4)) - 1)) + (1u << (bc - 4)) - 1;
        const int tgt = y ? 65535 : 0; nbits++;
#ifdef EFEX_EXT
        { i32* W = &fw[fsel * 3]; i64 e = i64(tgt - squash(fpx)) * FLR; for (int k = 0; k < 3; k++) W[k] = std::clamp<i32>(W[k] + i32((e * fin[k]) >> 20), -262144, 262144); }
#endif
        int lr = T_(3, 60) + int(u32(T_(4, 400)) * 4096u / (4096u + std::min(nbits, 1u << 28)));
        for (int m = 0; m < NS; m++) {
            i32* W = &w[m][size_t(sel[m]) * NW]; i32 e = ((tgt - o1[m]) * lr) >> 6;
            if (e) mix_train<NW>(in, W, e);
            if (journal) jw.push_back(u32(m) << 24 | sel[m]);
        }
        { i32* W = &w2[size_t(sel2) * NS]; i32 e = ((tgt - squash(px)) * T_(1, 6)) >> 5;
          for (int m = 0; m < NS; m++) W[m] = std::clamp(W[m] + ((st1[m] * e + 32768) >> 16), -524288, 524287); }
        EFEX_TICK(1);
        a1.upd(y); if constexpr (!FAST) a2.upd(y); if (sse3) a3.upd(y); if (journal) { ja.push_back(a1.idx); ja.push_back(a2.idx); if (sse3) ja.push_back(u32(a3.idx) | 0x80000000u); }
        if (mbit >= 0) { mm.upd(mbit == y); if (mbit != y) mlen = 0; }
        const int lim = T_(2, 40);
        Slot* tab = table.data(); u32* EFEX_RESTRICT M = sm.data(); const i32* R = RC.r;
        for (int i = 0; i < NC; i++) { Slot* EFEX_RESTRICT s = tab + sl[i]; const u8 x = s->s[node]; u32& mv = M[size_t(i) * 256 + x]; const u32 keep = mv; AMap::bump(mv, y, 255); if (!x) mv = keep;
            const int n = std::min<int>(TOT.c[x], lim), q = s->p[node]; s->p[node] = u16(std::clamp(q + int((i64(tgt - q) * R[n]) >> 16), 16, 65519)); s->s[node] = ST.next[x][y]; }
        EFEX_TICK(2);
        c0 = c0 << 1 | u32(y); bc++;
        if (bc == 8) byte_done();
        predict();
    }
};
using Model = ModelT<false>; using ModelFast = ModelT<true>;

// ---------- 32-bit carryless range coder, 16-bit probabilities ----------
struct Encoder { u32 lo = 0, hi = 0xffffffffu; Bytes& out; explicit Encoder(Bytes& o) : out(o) {}
    void bit(int y, u32 p) { u32 mid = lo + u32((u64(hi - lo) * p) >> 16); if (y) hi = mid; else lo = mid + 1;
        while (!((lo ^ hi) >> 24)) { out.push_back(u8(hi >> 24)); lo <<= 8; hi = hi << 8 | 255; } }
    void finish() { u32 v; int k = tail(lo, hi, v); for (int j = 0; j < k; j++) out.push_back(u8(v >> (24 - 8 * j))); }
    // Shortest tail: missing bytes read as zero. The decoder recomputes it, so every stream has one valid spelling.
    static int tail(u32 lo, u32 hi, u32& v) { v = 0; if (!lo) return 0; for (int k = 1; k < 4; k++) { const u32 m = 0xffffffffu >> (8 * k); const u64 t = (u64(lo) + m) & ~u64(m); if (t <= hi) { v = u32(t); return k; } } v = lo; return 4; } };
struct Decoder { u32 lo = 0, hi = 0xffffffffu, x = 0; const u8* p; const u8* e; u32 over = 0; size_t used = 0;
    Decoder(const u8* a, const u8* b) : p(a), e(b) { for (int i = 0; i < 4; i++) x = x << 8 | next(); }
    u32 next() { if (p < e) return *p++; over++; return 0; }
    int bit(u32 q) { u32 mid = lo + u32((u64(hi - lo) * q) >> 16); int y = x <= mid; if (y) hi = mid; else lo = mid + 1;
        while (!((lo ^ hi) >> 24)) { lo <<= 8; hi = hi << 8 | 255; x = x << 8 | next(); used++; } return y; }
    bool canonical(size_t len) const { u32 v; const int k = Encoder::tail(lo, hi, v); return x == v && len == used + size_t(k); } };

// State cache: a model trained on a fixed text, written to disk once and read back with every size checked against a
// freshly built model of the same shape, then a CRC and the index checks in sane(). Any mismatch means: retrain.
struct StateIO { std::vector<u8>* out = nullptr; const u8* in = nullptr; size_t left = 0; bool ok = true;
    void raw(void* p, size_t n) { if (out) { const u8* q = static_cast<const u8*>(p); out->insert(out->end(), q, q + n); } else if (ok && n <= left) { memcpy(p, in, n); in += n; left -= n; } else ok = false; }
    template <class T> void operator()(T& v) { static_assert(std::is_trivially_copyable_v<T>); raw(&v, sizeof v); }
    template <class T, class A> void operator()(std::vector<T, A>& v) { u64 n = v.size(); raw(&n, 8); if (n != v.size()) { ok = false; return; } raw(v.data(), n * sizeof(T)); }
    void operator()(AMap& a) { (*this)(a.t); (*this)(a.idx); int l = a.lim; (*this)(l); if (l != a.lim) ok = false; } };
template <class M> inline std::vector<u8> state_save(M& m) { std::vector<u8> o; StateIO io; io.out = &o; m.visit(io); return o; }
template <class M> inline bool state_load(M& m, const u8* d, size_t n) { StateIO io; io.in = d; io.left = n; m.visit(io); return io.ok && io.left == 0 && m.sane(); }
template <class M> inline void model_train(M& m, const u8* d, size_t n) { for (size_t i = 0; i < n; i++) for (int k = 7; k >= 0; k--) m.update(d[i] >> k & 1); }
template <class M> inline Bytes encode_with(M& m, const u8* d, size_t n) { Bytes o; Encoder e(o);
    for (size_t i = 0; i < n; i++) for (int k = 7; k >= 0; k--) { int y = d[i] >> k & 1; e.bit(y, u32(m.pr)); m.update(y); }
    e.finish(); return o; }
template <class M> inline Bytes decode_with(M& m, const u8* d, size_t len, size_t n) { Bytes o; o.reserve(n); Decoder e(d, d + len);
    for (size_t i = 0; i < n; i++) { int c = 0; for (int k = 0; k < 8; k++) { int y = e.bit(u32(m.pr)); m.update(y); c = c << 1 | y; } o.push_back(u8(c));
        if (e.over > 4) throw std::runtime_error("cmx: truncated payload"); }
    if (!e.canonical(len)) throw std::runtime_error("cmx: bad termination");
    return o; }
// Decodes a capital-transformed stream until it holds exactly n output bytes, then inverts it (captx, word_start).
template <class M> inline Bytes decode_cap(M& m, const u8* d, size_t len, size_t n) { Bytes t; t.reserve(n + n / 8 + 8); Decoder e(d, d + len); captx::Count k;
    while (!k.done(n)) { if (t.size() >= 2 * n + 2) throw std::runtime_error("cmx: transformed length"); int c = 0; for (int b = 0; b < 8; b++) { int y = e.bit(u32(m.pr)); m.update(y); c = c << 1 | y; }
        t.push_back(u8(c)); k.feed(u8(c)); if (e.over > 4) throw std::runtime_error("cmx: truncated payload"); }
    if (!e.canonical(len)) throw std::runtime_error("cmx: bad termination");
    return captx::inverse(t.data(), t.size(), n, true); }
inline Bytes cap_forward(const u8* d, size_t n) { return captx::forward(d, n, true); }
inline u32 find_record(const u8* d, size_t n) {
    // share of bytes equal to the byte one record earlier, sampled over at most 256 KiB
    const size_t m = std::min<size_t>(n, 262144); if (m < 4096) return 0; const u8* q = d + (n - m) / 2; size_t best = 0, sum = 0, cnt = 0; u32 arg = 0; std::vector<u32> hit(1025);
    for (u32 r = 2; r <= 1024; r++) { u32 k = 0; for (size_t i = 1024; i < m; i++) k += q[i] == q[i - r]; hit[r] = k; sum += k; cnt++; if (k > best) best = k, arg = r; }
    for (u32 r = 2; r < arg; r++) if (arg % r == 0 && hit[r] * 100 >= best * 97) { arg = r; break; }
    return best * cnt * 10 > sum * 13 ? arg : 0; }
// Text test for the Markdown line context (flag bit 11): tabs, line ends, printable ASCII and UTF-8 bytes make up at least
// 90% of a sample. Binary data keeps the sparse context of EFEX 3.1, which suits it better.
inline bool looks_text(const u8* d, size_t n) { const size_t m = std::min<size_t>(n, 65536); if (!m) return true; size_t t = 0, nl = 0; const u8* q = d + (n - m) / 2;
    for (size_t i = 0; i < m; i++) { const u8 c = q[i]; t += (c >= 32 && c < 127) || c == 9 || c == 10 || c == 13 || c >= 0x80; nl += c == 10; } return t * 10 >= m * 9 && (m < 256 || nl > 0); }
// Payload: u16le = record length (bits 0-10) | flags << 11, then the range coded bytes. Flag bit 11: Markdown line context;
// bit 12: hash table up to 2^22 slots instead of 2^20; bit 13: three slots per input byte (instead of 1.5), up to 2^22.
// The encoder sets the one bit that gives the dense table size, and none when the size equals the 3.2 rule.
// Bit 14 (codec 5 only; written since 3.3): a third SSE stage keyed by match length, expected bit and partial byte.
// Bit 15 (codec 5 only, no record length; since 3.3): the bytes coded are the capital transform of the part (captx.hpp).
template <class M> inline int cmx_bits(size_t n, u32 flags) { return flags & 4 ? M::pick_bits(n * 2, M::WIDE) : M::pick_bits(n, flags & 2 ? M::WIDE : 0); }
template <class M> inline u32 cmx_table_flag(size_t n) { const int d = M::pick_bits(n * 2, M::WIDE); return d == M::pick_bits(n) ? 0 : d == M::pick_bits(n, M::WIDE) ? 2 : 4; }
template <class M = Model> inline Bytes cmx_encode_r(const u8* d, size_t n, u32 rec, u32 flags = 1) { flags |= cmx_table_flag<M>(n) | (std::is_same_v<M, Model> ? 8u : 0u);
    const u32 f = rec | flags << 11; Bytes y{u8(f), u8(f >> 8)}, b;
    if (flags & 16) { const Bytes t = cap_forward(d, n); auto m = std::make_unique<M>(2 * n + 8, cmx_bits<M>(n, flags), rec, flags); b = encode_with(*m, t.data(), t.size()); }
    else { auto m = std::make_unique<M>(n, cmx_bits<M>(n, flags), rec, flags); b = encode_with(*m, d, n); }
    y.insert(y.end(), b.begin(), b.end()); return y; }
// Text parts try the capital transform: both ways up to 64 KiB, else on three 32 KiB samples.
template <class F> inline u32 pick_cap(const Bytes& x, u32 sc, F&& size_of) { if (!sc || x.empty()) return 0; if (x.size() <= 65536) return 2;
    size_t a = 0, b = 0; const size_t k = 32768; for (int i = 0; i < 3; i++) { const size_t o = (x.size() - k) / 2 * size_t(i); a += size_of(o, k, 0u); b += size_of(o, k, 16u); } return b < a ? 16u : 0u; }
template <class M = Model> inline Bytes cmx_encode_text(const Bytes& x, u32 sc) { if (!std::is_same_v<M, Model>) return cmx_encode_r<M>(x.data(), x.size(), 0, sc);
    const u32 c = pick_cap(x, sc, [&](size_t o, size_t k, u32 fl) { return cmx_encode_r<M>(x.data() + o, k, 0, sc | fl).size(); });
    if (c != 2) return cmx_encode_r<M>(x.data(), x.size(), 0, sc | c);
    Bytes p = cmx_encode_r<M>(x.data(), x.size(), 0, sc), q = cmx_encode_r<M>(x.data(), x.size(), 0, sc | 16); return q.size() < p.size() ? q : p; }
template <class M = Model> inline Bytes cmx_encode(const Bytes& x, int sc = -1) { if (sc < 0) sc = looks_text(x.data(), x.size());
    const u32 r = find_record(x.data(), x.size()); if (!r) return cmx_encode_text<M>(x, u32(sc));
    size_t a = 0, b = 0; const size_t k = std::min<size_t>(x.size(), 32768); // three samples; a full comparison when they are close
    for (int i = 0; i < 3; i++) { const u8* q = x.data() + (x.size() - k) / 2 * size_t(i); a += cmx_encode_r<M>(q, k, r, sc).size(); b += cmx_encode_r<M>(q, k, 0, sc).size(); }
    if (a * 100 < b * 88) return cmx_encode_r<M>(x.data(), x.size(), r, sc);
    Bytes p = cmx_encode_text<M>(x, u32(sc)); if (a * 100 > b * 103) return p;
    Bytes q = cmx_encode_r<M>(x.data(), x.size(), r, sc); return q.size() < p.size() ? q : p; }
template <class M = Model> inline Bytes cmx_decode(const u8* d, size_t len, size_t n) { if (len < 2) throw std::runtime_error("cmx: short payload"); const u32 f = u32(d[0] | d[1] << 8), r = f & 2047; if (r == 1 || r > 1024) throw std::runtime_error("cmx: record length"); if ((!std::is_same_v<M, Model> && f >> 14) || (f >> 15 && r)) throw std::runtime_error("cmx: unknown flags");
    const u32 t = f >> 11 & 6;  // 0: the 3.2 table rule; 2: written by the encoder of commit 2bc8384 or by a part where it is the dense size
    if (t == 6 || (t == 2 && M::pick_bits(n, M::WIDE) == M::pick_bits(n)) || (t == 4 && cmx_table_flag<M>(n) != 4)) throw std::runtime_error("cmx: table flag");
    if (f >> 15) { auto m = std::make_unique<M>(2 * n + 8, cmx_bits<M>(n, f >> 11), r, f >> 11); return decode_cap(*m, d + 2, len - 2, n); }
    auto m = std::make_unique<M>(n, cmx_bits<M>(n, f >> 11), r, f >> 11); return decode_with(*m, d + 2, len - 2, n); }
} // namespace efex
