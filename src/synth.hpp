// EFEX-SYNTH (Codec 15): zero-schema structural (CSV/TSV + causal multi-channel Q10 integer Wave LPC),
// log template + cross-template ID pool, and DP binary-record field synthesizer.
// Decoder uses strictly integer math, bounded allocations, and EFEX's hardened zd() frame validator.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace efex::synth {

// ---------- Varints & Little-Endian Helpers ----------
inline void put_uvar(Bytes& o, u64 v) {
    while (v >= 0x80u) { o.push_back(u8((v & 0x7Fu) | 0x80u)); v >>= 7; }
    o.push_back(u8(v));
}
inline u64 get_uvar(const u8*& p, const u8* e) {
    u64 v = 0;
    for (int s = 0; s < 64; s += 7) {
        if (p >= e) throw Error("synth: uvar truncated");
        u8 b = *p++;
        if (s == 63 && b > 1) throw Error("synth: uvar overflow");
        v |= u64(b & 0x7Fu) << s;
        if (!(b & 0x80u)) return v;
    }
    throw Error("synth: uvar overflow");
}
inline void put_svar(Bytes& o, i64 v) {
    u64 uv = (u64(v) << 1) ^ u64(v >> 63);
    put_uvar(o, uv);
}
inline i64 get_svar(const u8*& p, const u8* e) {
    u64 uv = get_uvar(p, e);
    return i64((uv >> 1) ^ (0u - (uv & 1u)));
}
inline void put_u32(Bytes& o, u32 v) { for (int k = 0; k < 4; k++) o.push_back(u8(v >> (8 * k))); }
inline u32 get_u32(const u8*& p, const u8* e) {
    if (size_t(e - p) < 4) throw Error("synth: u32 truncated");
    u32 v = u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24);
    p += 4;
    return v;
}

inline Bytes zc_fast(const Bytes& b, int level) {
    thread_local struct C { ZSTD_CCtx* c = ZSTD_createCCtx(); ~C() { ZSTD_freeCCtx(c); } } t;
    if (!t.c) throw Error("synth: zstd ctx");
    Bytes out(ZSTD_compressBound(b.size()));
    size_t r = ZSTD_compressCCtx(t.c, out.data(), out.size(), b.data(), b.size(), level);
    if (ZSTD_isError(r)) throw Error("synth: zstd encode");
    out.resize(r);
    return out;
}

// ---------- Exact ASCII Integer / Hex / Decimal Parsing & Formatting ----------
struct StrRef { const u8* p; u32 len; };
inline bool eq_str(StrRef a, StrRef b) { return a.len == b.len && (a.len == 0 || memcmp(a.p, b.p, a.len) == 0); }
inline bool is_hex_d(u8 c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

inline bool parse_canon_i64(StrRef s, i64& out) {
    if (s.len == 0 || s.len > 19) return false;
    u32 i = 0; bool neg = false;
    if (s.p[0] == '-') { neg = true; i = 1; if (s.len == 1) return false; }
    if (s.len - i > 1 && s.p[i] == '0') return false;
    u64 acc = 0;
    for (; i < s.len; i++) {
        u8 c = s.p[i]; if (c < '0' || c > '9') return false;
        if (acc > 900000000000000000ull) return false;
        acc = acc * 10 + (c - '0');
    }
    if (neg && acc == 0) return false;
    out = neg ? -i64(acc) : i64(acc);
    return true;
}

inline bool parse_fixed_u64(StrRef s, u32 width, i64& out) {
    if (s.len != width || width == 0 || width > 18) return false;
    u64 acc = 0;
    for (u32 i = 0; i < width; i++) {
        u8 c = s.p[i]; if (c < '0' || c > '9') return false;
        acc = acc * 10 + (c - '0');
    }
    out = i64(acc);
    return true;
}

inline bool parse_hex_u64(StrRef s, u8& pfx_upper, u32& width, u8& hex_upper, i64& out, bool init) {
    if (s.len < 3 || s.len > 17) return false;
    if (s.p[0] != '0' || (s.p[1] != 'x' && s.p[1] != 'X')) return false;
    u8 pu = (s.p[1] == 'X') ? 1 : 0;
    u32 w = s.len - 2;
    if (!init && (pu != pfx_upper || w != width)) return false;
    u64 acc = 0; bool saw_lo = false, saw_hi = false;
    for (u32 i = 2; i < s.len; i++) {
        u8 c = s.p[i]; u32 d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') { d = 10 + (c - 'a'); saw_lo = true; }
        else if (c >= 'A' && c <= 'F') { d = 10 + (c - 'A'); saw_hi = true; }
        else return false;
        acc = (acc << 4) | d;
    }
    if (saw_lo && saw_hi) return false;
    if (init) { pfx_upper = pu; width = w; hex_upper = saw_hi ? 1 : (saw_lo ? 0 : 2); }
    else {
        if (saw_hi) { if (hex_upper == 0) return false; hex_upper = 1; }
        if (saw_lo) { if (hex_upper == 1) return false; hex_upper = 0; }
    }
    if (acc > 0x7fffffffffffffffull) return false;
    out = i64(acc);
    return true;
}

inline void append_u64(Bytes& out, u64 a) {
    char tmp[32]; int n = 0;
    do { tmp[n++] = char('0' + (a % 10)); a /= 10; } while (a);
    while (n > 0) out.push_back(u8(tmp[--n]));
}
inline void append_i64(Bytes& out, i64 v) {
    u64 a;
    if (v < 0) { out.push_back('-'); a = u64(-(v + 1)) + 1u; }
    else a = u64(v);
    append_u64(out, a);
}
inline void append_fixed_u64(Bytes& out, u64 a, u32 width) {
    char tmp[24];
    for (int i = int(width) - 1; i >= 0; i--) { tmp[i] = char('0' + (a % 10)); a /= 10; }
    out.insert(out.end(), tmp, tmp + width);
}
inline void append_hex(Bytes& out, u64 a, u32 width, u8 flags) {
    static const char* LO = "0123456789abcdef";
    static const char* HI = "0123456789ABCDEF";
    out.push_back('0'); out.push_back((flags & 1) ? 'X' : 'x');
    const char* H = (flags & 2) ? HI : LO;
    char tmp[20];
    for (int i = int(width) - 1; i >= 0; i--) { tmp[i] = H[a & 15u]; a >>= 4; }
    out.insert(out.end(), tmp, tmp + width);
}

// ---------- Ridge-Regularized Linear Solver (Encoder-Only, Q10 Integer Weights) ----------
inline std::vector<i64> fit_q10_lpc(const std::vector<const i64*>& feats, const std::vector<int>& lags,
                                    const std::vector<i64>& y, const std::vector<u8>& is_s,
                                    size_t start_t, bool has_bias) {
    const size_t n = y.size();
    const size_t F = feats.size() + (has_bias ? 1 : 0);
    std::vector<double> A(F * F, 0.0), b(F, 0.0), row(F);
    size_t cnt = 0;
    for (size_t i = start_t; i < n; i++) {
        if (is_s[i]) continue;
        for (size_t k = 0; k < feats.size(); k++) row[k] = double(feats[k][i - size_t(lags[k])]);
        if (has_bias) row[F - 1] = 1.0;
        double yi = double(y[i]);
        for (size_t r = 0; r < F; r++) {
            double rr = row[r];
            b[r] += rr * yi;
            for (size_t c = r; c < F; c++) A[r * F + c] += rr * row[c];
        }
        cnt++;
    }
    if (cnt < F + 8) return {};
    for (size_t r = 0; r < F; r++) {
        for (size_t c = 0; c < r; c++) A[r * F + c] = A[c * F + r];
        A[r * F + r] += 1e-3 * double(cnt) + 1e-6;
    }
    std::vector<double> aug(F * (F + 1));
    for (size_t r = 0; r < F; r++) {
        for (size_t c = 0; c < F; c++) aug[r * (F + 1) + c] = A[r * F + c];
        aug[r * (F + 1) + F] = b[r];
    }
    for (size_t col = 0; col < F; col++) {
        size_t piv = col;
        for (size_t r = col + 1; r < F; r++)
            if (std::fabs(aug[r * (F + 1) + col]) > std::fabs(aug[piv * (F + 1) + col])) piv = r;
        if (std::fabs(aug[piv * (F + 1) + col]) < 1e-12) return {};
        if (piv != col) for (size_t c = col; c <= F; c++) std::swap(aug[col * (F + 1) + c], aug[piv * (F + 1) + c]);
        double inv = 1.0 / aug[col * (F + 1) + col];
        for (size_t c = col; c <= F; c++) aug[col * (F + 1) + c] *= inv;
        for (size_t r = 0; r < F; r++) if (r != col) {
            double f = aug[r * (F + 1) + col];
            if (f != 0.0) for (size_t c = col; c <= F; c++) aug[r * (F + 1) + c] -= f * aug[col * (F + 1) + c];
        }
    }
    std::vector<i64> wq(F);
    for (size_t k = 0; k < F; k++) {
        double v = aug[k * (F + 1) + F] * 1024.0;
        if (!std::isfinite(v) || std::fabs(v) > 1e12) return {};
        wq[k] = i64(std::llround(v));
    }
    return wq;
}

inline u16 detect_period(const std::vector<i64>& clean) {
    const size_t n = clean.size();
    if (n < 256) return 0;
    size_t m = std::min<size_t>(n, 4096);
    double mean = 0.0;
    for (size_t i = 0; i < m; i++) mean += double(clean[i]);
    mean /= double(m);
    std::vector<double> c(m);
    double var = 0.0;
    for (size_t i = 0; i < m; i++) { c[i] = double(clean[i]) - mean; var += c[i] * c[i]; }
    if (var < 1e-6) return 0;
    int max_lag = int(std::min<size_t>(168, m / 3));
    int best_lag = 0; double best_ac = 0.35;
    for (int lag = 12; lag <= max_lag; lag++) {
        double s = 0.0;
        for (size_t i = size_t(lag); i < m; i++) s += c[i] * c[i - size_t(lag)];
        double ac = s / var;
        if (ac > best_ac) { best_ac = ac; best_lag = lag; }
    }
    return u16(best_lag);
}

inline bool detect_sentinel(const std::vector<i64>& arr, i64& out_sval) {
    const size_t n = arr.size();
    if (n < 64) return false;
    std::unordered_map<i64, u32> freq;
    freq.reserve(std::min<size_t>(n, 4096));
    i64 top_v = 0; u32 top_c = 0;
    for (i64 v : arr) { u32 c = ++freq[v]; if (c > top_c) { top_c = c; top_v = v; } }
    if (top_c < std::max<u32>(8u, u32(n / 50)) || top_c > n - 32) return false;
    std::vector<u64> all_d; all_d.reserve(n - 1);
    std::vector<u64> tr_d;
    for (size_t i = 1; i < n; i++) {
        i64 diff = i64(u64(arr[i]) - u64(arr[i - 1]));
        u64 d = diff < 0 ? u64(-(diff + 1)) + 1u : u64(diff);
        all_d.push_back(d);
        if ((arr[i] == top_v) != (arr[i - 1] == top_v)) tr_d.push_back(d);
    }
    if (tr_d.empty()) return false;
    std::nth_element(all_d.begin(), all_d.begin() + all_d.size() / 2, all_d.end());
    std::nth_element(tr_d.begin(), tr_d.begin() + tr_d.size() / 2, tr_d.end());
    double med_all = double(all_d[all_d.size() / 2]) + 1.0;
    double med_tr = double(tr_d[tr_d.size() / 2]);
    if (med_tr > 4.0 * med_all) { out_sval = top_v; return true; }
    return false;
}

// ---------- Integer Column Stream (Modes 0..4, 100% Wrapping u64 Arithmetic on Decode) ----------
inline Bytes encode_int_stream(const std::vector<i64>& arr, const std::vector<const std::vector<i64>*>& prev_clean,
                               std::vector<i64>& out_clean, bool allow_wave, int zlevel) {
    const size_t n = arr.size();
    Bytes c0; c0.push_back(0); for (i64 v : arr) put_svar(c0, v);
    Bytes c1; c1.push_back(1);
    for (size_t i = 0; i < n; i++) put_svar(c1, i ? i64(u64(arr[i]) - u64(arr[i - 1])) : arr[0]);
    Bytes c2;
    if (n >= 4) {
        c2.push_back(2);
        u64 prev_d = 0;
        for (size_t i = 0; i < n; i++) {
            u64 d = i ? (u64(arr[i]) - u64(arr[i - 1])) : u64(arr[0]);
            put_svar(c2, i >= 2 ? i64(d - prev_d) : i64(d));
            prev_d = d;
        }
    }
    Bytes c3;
    {
        std::unordered_map<i64, u32> umap; umap.reserve(std::min<size_t>(n, 4096));
        std::vector<i64> vocab; std::vector<u32> ids; ids.reserve(n);
        bool ok = true;
        for (i64 v : arr) {
            auto [it, ins] = umap.emplace(v, u32(vocab.size()));
            if (ins) {
                vocab.push_back(v);
                if (vocab.size() * 2 >= n) { ok = false; break; }
            }
            ids.push_back(it->second);
        }
        if (ok) {
            c3.push_back(3); put_uvar(c3, vocab.size());
            for (i64 v : vocab) put_svar(c3, v);
            for (u32 id : ids) put_uvar(c3, id);
        }
    }

    i64 sval = 0;
    bool use_sent = allow_wave && detect_sentinel(arr, sval);
    std::vector<u8> is_s(n, 0);
    out_clean.resize(n);
    i64 lv = 0;
    for (size_t i = 0; i < n; i++) {
        if (use_sent && arr[i] == sval) { is_s[i] = 1; out_clean[i] = lv; }
        else { out_clean[i] = arr[i]; lv = arr[i]; }
    }

    Bytes c4;
    if (allow_wave && n >= 64) {
        u16 period = detect_period(out_clean);
        size_t start_t = std::max<size_t>(2, size_t(period) + 1);
        size_t n_prev = std::min<size_t>(prev_clean.size(), 12);
        std::vector<const i64*> feats; std::vector<int> lags;
        feats.push_back(out_clean.data()); lags.push_back(1);
        feats.push_back(out_clean.data()); lags.push_back(2);
        if (period) {
            feats.push_back(out_clean.data()); lags.push_back(period);
            feats.push_back(out_clean.data()); lags.push_back(period + 1);
        }
        for (size_t k = 0; k < n_prev; k++) {
            feats.push_back(prev_clean[k]->data()); lags.push_back(0);
            feats.push_back(prev_clean[k]->data()); lags.push_back(1);
        }
        auto wq = fit_q10_lpc(feats, lags, arr, is_s, start_t, true);
        if (!wq.empty()) {
            c4.push_back(4);
            c4.push_back(use_sent ? 1 : 0);
            c4.push_back(u8(period & 255)); c4.push_back(u8(period >> 8));
            c4.push_back(u8(n_prev));
            if (use_sent) put_svar(c4, sval);
            put_uvar(c4, wq.size());
            for (i64 w : wq) put_svar(c4, w);
            if (use_sent) {
                size_t bml = (n + 7) / 8;
                size_t off = c4.size(); c4.resize(off + bml, 0);
                for (size_t i = 0; i < n; i++) if (is_s[i]) c4[off + (i >> 3)] |= u8(1u << (i & 7));
            }
            i64 clv = 0;
            for (size_t i = 0; i < n; i++) {
                if (is_s[i]) continue;
                i64 pr;
                if (i < start_t) pr = clv;
                else {
                    u64 acc = u64(wq.back());
                    for (size_t f = 0; f < feats.size(); f++) acc += u64(wq[f]) * u64(feats[f][i - size_t(lags[f])]);
                    pr = i64(acc + 512u) >> 10;
                }
                put_svar(c4, i64(u64(arr[i]) - u64(pr)));
                clv = arr[i];
            }
        }
    }

    int proxy_lv = std::min(zlevel, 3);
    const Bytes* best = &c0;
    size_t best_sz = zc_fast(c0, proxy_lv).size();
    for (const Bytes* cand : {&c1, &c2, &c3, &c4}) {
        if (cand->empty()) continue;
        size_t sz = zc_fast(*cand, proxy_lv).size();
        if (sz < best_sz) { best_sz = sz; best = cand; }
    }
    return *best;
}

inline std::vector<i64> decode_int_stream(const u8*& p, const u8* e, size_t n,
                                          const std::vector<const std::vector<i64>*>& prev_clean,
                                          std::vector<i64>& out_clean) {
    if (p >= e) throw Error("synth: int stream truncated");
    u8 mode = *p++;
    std::vector<i64> arr(n);
    if (mode == 0) {
        for (size_t i = 0; i < n; i++) arr[i] = get_svar(p, e);
        out_clean = arr; return arr;
    }
    if (mode == 1) {
        u64 acc = 0;
        for (size_t i = 0; i < n; i++) { acc += u64(get_svar(p, e)); arr[i] = i64(acc); }
        out_clean = arr; return arr;
    }
    if (mode == 2) {
        u64 a0 = 0, a1 = 0;
        for (size_t i = 0; i < n; i++) {
            u64 v = u64(get_svar(p, e));
            if (i == 0) { a0 = v; arr[i] = i64(a0); }
            else if (i == 1) { a1 = v; a0 += a1; arr[i] = i64(a0); }
            else { a1 += v; a0 += a1; arr[i] = i64(a0); }
        }
        out_clean = arr; return arr;
    }
    if (mode == 3) {
        u64 nv64 = get_uvar(p, e);
        if (nv64 == 0 || nv64 > n) throw Error("synth: int dict size");
        size_t nv = size_t(nv64);
        std::vector<i64> vocab(nv);
        for (size_t i = 0; i < nv; i++) vocab[i] = get_svar(p, e);
        for (size_t i = 0; i < n; i++) {
            u64 id = get_uvar(p, e);
            if (id >= nv) throw Error("synth: int dict id");
            arr[i] = vocab[size_t(id)];
        }
        out_clean = arr; return arr;
    }
    if (mode == 4) {
        if (size_t(e - p) < 4) throw Error("synth: wave hdr");
        u8 use_sent = *p++;
        if (use_sent > 1) throw Error("synth: wave sent flag");
        u16 period = u16(p[0]) | (u16(p[1]) << 8); p += 2;
        size_t n_prev = *p++;
        if (period > 1024 || n_prev > prev_clean.size() || n_prev > 12) throw Error("synth: wave params");
        i64 sval = use_sent ? get_svar(p, e) : 0;
        u64 nw64 = get_uvar(p, e);
        size_t base_w = 2 + (period ? 2 : 0);
        if (nw64 != base_w + 2 * n_prev + 1) throw Error("synth: wave nw");
        size_t nw = size_t(nw64);
        std::vector<i64> wq(nw);
        for (size_t k = 0; k < nw; k++) wq[k] = get_svar(p, e);
        const u8* bm = nullptr;
        if (use_sent) {
            size_t bml = (n + 7) / 8;
            if (size_t(e - p) < bml) throw Error("synth: wave bm");
            bm = p; p += bml;
        }
        out_clean.resize(n);
        size_t start_t = std::max<size_t>(2, size_t(period) + 1);
        u64 w0 = u64(wq[0]), w1 = u64(wq[1]);
        u64 wp0 = period ? u64(wq[2]) : 0, wp1 = period ? u64(wq[3]) : 0;
        u64 wbias = u64(wq.back());
        std::vector<u64> cross(n, wbias);
        for (size_t k = 0; k < n_prev; k++) {
            const i64* pc = prev_clean[k]->data();
            u64 wa = u64(wq[base_w + 2 * k]), wb = u64(wq[base_w + 2 * k + 1]);
            if (wa) for (size_t i = 0; i < n; i++) cross[i] += wa * u64(pc[i]);
            if (wb) for (size_t i = 1; i < n; i++) cross[i] += wb * u64(pc[i - 1]);
        }
        i64 lv = 0;
        for (size_t i = 0; i < n; i++) {
            if (use_sent && (bm[i >> 3] & (1u << (i & 7)))) {
                arr[i] = sval; out_clean[i] = lv;
            } else {
                i64 pr;
                if (i < start_t) pr = lv;
                else {
                    u64 acc = w0 * u64(out_clean[i - 1]) + w1 * u64(out_clean[i - 2]) + cross[i];
                    if (period) acc += wp0 * u64(out_clean[i - period]) + wp1 * u64(out_clean[i - period - 1]);
                    pr = i64(acc + 512u) >> 10;
                }
                i64 val = i64(u64(pr) + u64(get_svar(p, e)));
                arr[i] = val; out_clean[i] = val; lv = val;
            }
        }
        return arr;
    }
    throw Error("synth: unknown int mode");
}

// ---------- Typed Column Encoder / Decoder (Tags 0..7, 9) ----------
inline void split_subtok(StrRef s, std::vector<StrRef>& lits, std::vector<StrRef>& nums) {
    lits.clear(); nums.clear();
    const u8* p = s.p; u32 L = s.len; u32 i = 0, lit_start = 0;
    while (i < L) {
        bool is_hex = (i + 2 < L && p[i] == '0' && (p[i + 1] == 'x' || p[i + 1] == 'X') && is_hex_d(p[i + 2]));
        bool is_num = (p[i] >= '0' && p[i] <= '9') || (p[i] == '-' && i + 1 < L && p[i + 1] >= '0' && p[i + 1] <= '9');
        if (is_hex || is_num) {
            lits.push_back({p + lit_start, i - lit_start});
            u32 j = is_hex ? (i + 2) : (i + (p[i] == '-' ? 1 : 0));
            if (is_hex) { while (j < L && is_hex_d(p[j])) j++; }
            else        { while (j < L && p[j] >= '0' && p[j] <= '9') j++; }
            nums.push_back({p + i, j - i});
            i = j; lit_start = i;
        } else i++;
    }
    lits.push_back({p + lit_start, L - lit_start});
}

inline Bytes encode_column(const std::vector<StrRef>& vals,
                           const std::vector<const std::vector<i64>*>& prev_clean,
                           std::vector<i64>& out_clean, bool& out_is_num, bool allow_wave, int zlevel,
                           bool allow_subtmpl = true) {
    out_is_num = false;
    const size_t n = vals.size();
    if (n == 0) return {0};
    bool all_eq = true;
    for (size_t i = 1; i < n; i++) if (!eq_str(vals[i], vals[0])) { all_eq = false; break; }
    if (all_eq) {
        Bytes b; b.push_back(9); b.insert(b.end(), vals[0].p, vals[0].p + vals[0].len);
        return b;
    }
    {
        std::vector<i64> arr(n); bool ok = true;
        for (size_t i = 0; i < n; i++) if (!parse_canon_i64(vals[i], arr[i])) { ok = false; break; }
        if (ok) {
            out_is_num = true;
            Bytes b; b.push_back(1);
            Bytes ib = encode_int_stream(arr, prev_clean, out_clean, allow_wave, zlevel);
            b.insert(b.end(), ib.begin(), ib.end());
            return b;
        }
    }
    if (vals[0].len >= 1 && vals[0].len <= 18) {
        u32 w = vals[0].len;
        std::vector<i64> arr(n); bool ok = true;
        for (size_t i = 0; i < n; i++) if (!parse_fixed_u64(vals[i], w, arr[i])) { ok = false; break; }
        if (ok) {
            out_is_num = true;
            Bytes b; b.push_back(4); b.push_back(u8(w));
            Bytes ib = encode_int_stream(arr, prev_clean, out_clean, allow_wave, zlevel);
            b.insert(b.end(), ib.begin(), ib.end());
            return b;
        }
    }
    {
        u8 pu = 0, hu = 2; u32 w = 0;
        std::vector<i64> arr(n); bool ok = true;
        for (size_t i = 0; i < n; i++) if (!parse_hex_u64(vals[i], pu, w, hu, arr[i], i == 0)) { ok = false; break; }
        if (ok) {
            out_is_num = true;
            u8 flags = pu | ((hu == 1) ? 2 : 0);
            Bytes b; b.push_back(6); b.push_back(u8(w)); b.push_back(flags);
            Bytes ib = encode_int_stream(arr, prev_clean, out_clean, allow_wave, zlevel);
            b.insert(b.end(), ib.begin(), ib.end());
            return b;
        }
    }
    {
        u8 dsep = 0; u32 scale = 0;
        for (size_t i = 0; i < n && !dsep; i++) {
            for (u32 k = 0; k < vals[i].len; k++) if (vals[i].p[k] == '.' || vals[i].p[k] == ',') {
                dsep = vals[i].p[k]; scale = vals[i].len - k - 1; break;
            }
        }
        if (dsep && scale >= 1 && scale <= 6) {
            i64 mul = 1; for (u32 k = 0; k < scale; k++) mul *= 10;
            std::vector<i64> arr(n); std::vector<u8> hdec(n, 0);
            bool ok = true, all_dec = true;
            for (size_t i = 0; i < n; i++) {
                StrRef s = vals[i];
                int dp = -1;
                for (u32 k = 0; k < s.len; k++) if (s.p[k] == dsep) { if (dp >= 0) { ok = false; break; } dp = int(k); }
                if (!ok) break;
                if (dp < 0) {
                    i64 iv; if (!parse_canon_i64(s, iv)) { ok = false; break; }
                    u64 aiv = iv < 0 ? u64(-(iv + 1)) + 1u : u64(iv);
                    if (aiv > 900000000000000000ull / u64(mul)) { ok = false; break; }
                    arr[i] = iv * mul; hdec[i] = 0; all_dec = false;
                } else {
                    if (u32(s.len - u32(dp) - 1) != scale) { ok = false; break; }
                    StrRef ip{s.p, u32(dp)};
                    bool neg = (ip.len > 0 && ip.p[0] == '-');
                    StrRef ip_abs = neg ? StrRef{ip.p + 1, ip.len - 1} : ip;
                    if (ip_abs.len == 0 || (ip_abs.len > 1 && ip_abs.p[0] == '0')) { ok = false; break; }
                    u64 iacc = 0, facc = 0;
                    for (u32 k = 0; k < ip_abs.len; k++) {
                        u8 c = ip_abs.p[k]; if (c < '0' || c > '9') { ok = false; break; }
                        if (iacc > 900000000000000000ull / u64(mul)) { ok = false; break; }
                        iacc = iacc * 10 + (c - '0');
                    }
                    if (!ok) break;
                    for (u32 k = u32(dp) + 1; k < s.len; k++) {
                        u8 c = s.p[k]; if (c < '0' || c > '9') { ok = false; break; }
                        facc = facc * 10 + (c - '0');
                    }
                    if (!ok) break;
                    u64 tot = iacc * u64(mul) + facc;
                    if (neg && tot == 0) { ok = false; break; }
                    arr[i] = neg ? -i64(tot) : i64(tot);
                    hdec[i] = 1;
                }
            }
            if (ok) {
                out_is_num = true;
                Bytes b; b.push_back(2); b.push_back(dsep); b.push_back(u8(scale)); b.push_back(all_dec ? 1 : 0);
                if (!all_dec) {
                    size_t bml = (n + 7) / 8; size_t off = b.size(); b.resize(off + bml, 0);
                    for (size_t i = 0; i < n; i++) if (hdec[i]) b[off + (i >> 3)] |= u8(1u << (i & 7));
                }
                Bytes ib = encode_int_stream(arr, prev_clean, out_clean, allow_wave, zlevel);
                b.insert(b.end(), ib.begin(), ib.end());
                return b;
            }
        }
    }
    if (allow_subtmpl && n >= 8 && vals[0].len >= 3 && vals[0].len <= 64) {
        std::vector<StrRef> skel0, nums0;
        split_subtok(vals[0], skel0, nums0);
        bool any_lit = false, has_nul_lit = false;
        for (StrRef l : skel0) {
            if (l.len) any_lit = true;
            if (l.len && memchr(l.p, 0, l.len)) has_nul_lit = true;
        }
        if (nums0.size() >= 2 && nums0.size() <= 6 && any_lit && !has_nul_lit) {
            size_t nc = nums0.size();
            std::vector<std::vector<StrRef>> sub_cols(nc);
            for (auto& sc : sub_cols) sc.reserve(n);
            for (size_t j = 0; j < nc; j++) sub_cols[j].push_back(nums0[j]);
            std::vector<StrRef> lits, nums;
            bool ok = true;
            for (size_t i = 1; i < n; i++) {
                split_subtok(vals[i], lits, nums);
                if (nums.size() != nc || lits.size() != skel0.size()) { ok = false; break; }
                for (size_t k = 0; k < skel0.size(); k++) if (!eq_str(lits[k], skel0[k])) { ok = false; break; }
                if (!ok) break;
                for (size_t j = 0; j < nc; j++) sub_cols[j].push_back(nums[j]);
            }
            if (ok) {
                std::vector<Bytes> sblobs(nc);
                for (size_t j = 0; j < nc; j++) {
                    std::vector<i64> dcl; bool dnum = false;
                    sblobs[j] = encode_column(sub_cols[j], {}, dcl, dnum, false, zlevel, false);
                }
                Bytes b; b.push_back(7); b.push_back(u8(skel0.size()));
                for (StrRef l : skel0) { b.insert(b.end(), l.p, l.p + l.len); b.push_back(0); }
                for (size_t j = 0; j < nc; j++) put_uvar(b, sblobs[j].size());
                for (size_t j = 0; j < nc; j++) b.insert(b.end(), sblobs[j].begin(), sblobs[j].end());
                return b;
            }
        }
    }
    bool has_nul = false;
    for (size_t i = 0; i < n && !has_nul; i++) if (vals[i].len && memchr(vals[i].p, 0, vals[i].len)) has_nul = true;
    if (!has_nul) {
        std::unordered_map<std::string, u32> umap; umap.reserve(std::min<size_t>(n, 4096));
        std::vector<std::string> vocab; std::vector<u32> ids; ids.reserve(n);
        bool ok = true;
        for (size_t i = 0; i < n; i++) {
            std::string s((const char*)vals[i].p, vals[i].len);
            auto [it, ins] = umap.emplace(s, u32(vocab.size()));
            if (ins) { vocab.push_back(std::move(s)); if (vocab.size() * 3 >= n || vocab.size() > 65535) { ok = false; break; } }
            ids.push_back(it->second);
        }
        if (ok) {
            Bytes b; b.push_back(3); put_uvar(b, vocab.size());
            for (const auto& s : vocab) { b.insert(b.end(), s.begin(), s.end()); b.push_back(0); }
            for (u32 id : ids) put_uvar(b, id);
            return b;
        }
        Bytes b; b.push_back(0);
        for (size_t i = 0; i < n; i++) {
            if (i) b.push_back(0);
            b.insert(b.end(), vals[i].p, vals[i].p + vals[i].len);
        }
        return b;
    }
    Bytes b; b.push_back(5);
    for (size_t i = 0; i < n; i++) put_uvar(b, vals[i].len);
    for (size_t i = 0; i < n; i++) b.insert(b.end(), vals[i].p, vals[i].p + vals[i].len);
    return b;
}

struct FlatCol {
    Bytes buf;
    std::vector<u32> off;
    inline StrRef at(size_t i) const { return {buf.data() + off[i], off[i + 1] - off[i]}; }
};

inline FlatCol decode_column(const Bytes& blob, size_t n,
                             const std::vector<const std::vector<i64>*>& prev_clean,
                             std::vector<i64>& out_clean, bool& out_is_num, size_t max_out, int depth = 0) {
    out_is_num = false;
    if (depth > 1) throw Error("synth: col recursion");
    FlatCol fc; fc.off.resize(n + 1, 0);
    if (n == 0) {
        if (blob.size() != 1 || blob[0] != 0) throw Error("synth: empty col");
        return fc;
    }
    if (blob.empty()) throw Error("synth: col empty");
    const u8* p = blob.data(); const u8* e = p + blob.size();
    u8 tag = *p++;
    if (tag == 9) {
        size_t len = size_t(e - p);
        if (len > 0 && len > max_out / n) throw Error("synth: col9 cap");
        fc.buf.resize(len * n);
        for (size_t i = 0; i < n; i++) {
            if (len) memcpy(fc.buf.data() + i * len, p, len);
            fc.off[i] = u32(i * len);
        }
        fc.off[n] = u32(n * len);
        return fc;
    }
    if (tag == 0) {
        if (size_t(e - p) > max_out + n) throw Error("synth: col0 cap");
        fc.buf.reserve(std::min(size_t(e - p), max_out));
        size_t idx = 0; fc.off[0] = 0;
        const u8* cur = p;
        while (idx < n) {
            const u8* nul = (idx + 1 < n) ? (const u8*)memchr(cur, 0, size_t(e - cur)) : e;
            if (!nul) throw Error("synth: col0 short");
            if (fc.buf.size() + size_t(nul - cur) > max_out) throw Error("synth: col0 out");
            fc.buf.insert(fc.buf.end(), cur, nul);
            fc.off[++idx] = u32(fc.buf.size());
            cur = (nul < e) ? (nul + 1) : e;
        }
        if (cur != e) throw Error("synth: col0 tail");
        return fc;
    }
    if (tag == 5) {
        std::vector<u32> lens(n); size_t tot = 0;
        for (size_t i = 0; i < n; i++) {
            u64 L = get_uvar(p, e);
            if (L > max_out - tot) throw Error("synth: col5 cap");
            lens[i] = u32(L); tot += size_t(L);
        }
        if (size_t(e - p) != tot) throw Error("synth: col5 len");
        fc.buf.assign(p, p + tot);
        u32 cur = 0;
        for (size_t i = 0; i < n; i++) { fc.off[i] = cur; cur += lens[i]; }
        fc.off[n] = cur;
        return fc;
    }
    if (tag == 3) {
        u64 nv64 = get_uvar(p, e);
        if (nv64 == 0 || nv64 > 65536 || nv64 > n) throw Error("synth: col3 nv");
        size_t nv = size_t(nv64);
        std::vector<StrRef> vocab(nv);
        for (size_t i = 0; i < nv; i++) {
            const u8* nul = (const u8*)memchr(p, 0, size_t(e - p));
            if (!nul) throw Error("synth: col3 vocab");
            vocab[i] = {p, u32(nul - p)};
            p = nul + 1;
        }
        fc.buf.reserve(std::min(n * 6, max_out));
        for (size_t i = 0; i < n; i++) {
            u64 id = get_uvar(p, e);
            if (id >= nv) throw Error("synth: col3 id");
            StrRef v = vocab[size_t(id)];
            if (fc.buf.size() + v.len > max_out) throw Error("synth: col3 cap");
            fc.off[i] = u32(fc.buf.size());
            fc.buf.insert(fc.buf.end(), v.p, v.p + v.len);
        }
        if (p != e) throw Error("synth: col3 tail");
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    if (tag == 1) {
        out_is_num = true;
        auto arr = decode_int_stream(p, e, n, prev_clean, out_clean);
        if (p != e) throw Error("synth: col1 tail");
        fc.buf.reserve(std::min(n * 6, max_out));
        for (size_t i = 0; i < n; i++) {
            fc.off[i] = u32(fc.buf.size());
            append_i64(fc.buf, arr[i]);
            if (fc.buf.size() > max_out) throw Error("synth: col1 cap");
        }
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    if (tag == 4) {
        if (p >= e) throw Error("synth: col4 hdr");
        u32 w = *p++;
        if (w < 1 || w > 18 || w > max_out / n) throw Error("synth: col4 w");
        out_is_num = true;
        auto arr = decode_int_stream(p, e, n, prev_clean, out_clean);
        if (p != e) throw Error("synth: col4 tail");
        fc.buf.reserve(n * w);
        for (size_t i = 0; i < n; i++) { fc.off[i] = u32(fc.buf.size()); append_fixed_u64(fc.buf, u64(arr[i]), w); }
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    if (tag == 6) {
        if (size_t(e - p) < 2) throw Error("synth: col6 hdr");
        u32 w = *p++; u8 flags = *p++;
        if (w < 1 || w > 16 || flags > 3 || (w + 2) > max_out / n) throw Error("synth: col6 w");
        out_is_num = true;
        auto arr = decode_int_stream(p, e, n, prev_clean, out_clean);
        if (p != e) throw Error("synth: col6 tail");
        fc.buf.reserve(n * (w + 2));
        for (size_t i = 0; i < n; i++) { fc.off[i] = u32(fc.buf.size()); append_hex(fc.buf, u64(arr[i]), w, flags); }
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    if (tag == 2) {
        if (size_t(e - p) < 3) throw Error("synth: col2 hdr");
        u8 dsep = *p++; u32 scale = *p++; u8 all_dec = *p++;
        if ((dsep != '.' && dsep != ',') || scale < 1 || scale > 6 || all_dec > 1) throw Error("synth: col2 params");
        const u8* bm = nullptr;
        if (!all_dec) {
            size_t bml = (n + 7) / 8;
            if (size_t(e - p) < bml) throw Error("synth: col2 bm");
            bm = p; p += bml;
        }
        out_is_num = true;
        auto arr = decode_int_stream(p, e, n, prev_clean, out_clean);
        if (p != e) throw Error("synth: col2 tail");
        u64 div = 1; for (u32 k = 0; k < scale; k++) div *= 10;
        fc.buf.reserve(std::min(n * 8, max_out));
        for (size_t i = 0; i < n; i++) {
            fc.off[i] = u32(fc.buf.size());
            i64 v = arr[i];
            u64 a = v < 0 ? u64(-(v + 1)) + 1u : u64(v);
            if (!all_dec && !(bm[i >> 3] & (1u << (i & 7)))) {
                if (v < 0 && a >= div) fc.buf.push_back('-');
                append_u64(fc.buf, a / div);
            } else {
                if (v < 0) fc.buf.push_back('-');
                append_u64(fc.buf, a / div);
                fc.buf.push_back(dsep);
                append_fixed_u64(fc.buf, a % div, scale);
            }
            if (fc.buf.size() > max_out) throw Error("synth: col2 cap");
        }
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    if (tag == 7) {
        if (p >= e) throw Error("synth: col7 hdr");
        size_t ns = *p++;
        if (ns < 2 || ns > 16) throw Error("synth: col7 ns");
        std::vector<StrRef> skel(ns);
        for (size_t k = 0; k < ns; k++) {
            const u8* nul = (const u8*)memchr(p, 0, size_t(e - p));
            if (!nul) throw Error("synth: col7 skel");
            skel[k] = {p, u32(nul - p)}; p = nul + 1;
        }
        size_t nc = ns - 1;
        std::vector<size_t> blens(nc);
        for (size_t j = 0; j < nc; j++) {
            u64 L = get_uvar(p, e);
            if (L > size_t(e - p)) throw Error("synth: col7 blen");
            blens[j] = size_t(L);
        }
        std::vector<FlatCol> scols(nc);
        for (size_t j = 0; j < nc; j++) {
            if (blens[j] > size_t(e - p)) throw Error("synth: col7 sub");
            Bytes sb(p, p + blens[j]); p += blens[j];
            std::vector<i64> dcl; bool dnum = false;
            scols[j] = decode_column(sb, n, {}, dcl, dnum, max_out, depth + 1);
        }
        if (p != e) throw Error("synth: col7 tail");
        fc.buf.reserve(std::min(n * 12, max_out));
        for (size_t i = 0; i < n; i++) {
            fc.off[i] = u32(fc.buf.size());
            if (fc.buf.size() + skel[0].len > max_out) throw Error("synth: col7 cap");
            fc.buf.insert(fc.buf.end(), skel[0].p, skel[0].p + skel[0].len);
            for (size_t j = 0; j < nc; j++) {
                StrRef cell = scols[j].at(i);
                if (fc.buf.size() + cell.len + skel[j + 1].len > max_out) throw Error("synth: col7 cap");
                fc.buf.insert(fc.buf.end(), cell.p, cell.p + cell.len);
                fc.buf.insert(fc.buf.end(), skel[j + 1].p, skel[j + 1].p + skel[j + 1].len);
            }
        }
        fc.off[n] = u32(fc.buf.size());
        return fc;
    }
    throw Error("synth: unknown col tag");
}

// ---------- Split Lines ----------
inline std::vector<StrRef> split_lines(const Bytes& raw) {
    std::vector<StrRef> lines;
    const u8* p = raw.data(); const u8* e = p + raw.size();
    while (p < e) {
        const u8* nl = (const u8*)memchr(p, '\n', size_t(e - p));
        const u8* nxt = nl ? (nl + 1) : e;
        lines.push_back({p, u32(nxt - p)});
        p = nxt;
    }
    return lines;
}

// ---------- ARM 1: Delimited Table + Causal Multi-Channel Wave LPC ----------
inline Bytes encode_arm1_csv(const Bytes& raw, int level) {
    auto lines = split_lines(raw);
    if (lines.size() < 16) return {};
    u8 best_sep = 0; u32 best_c0 = 0;
    size_t smax = std::min<size_t>(lines.size(), 200);
    for (u8 sep : {u8(';'), u8(','), u8('\t')}) {
        std::unordered_map<u32, u32> cnt;
        u32 top_c = 0, top_n = 0;
        for (size_t i = 1; i < smax; i++) {
            u32 c = 0; for (u32 k = 0; k < lines[i].len; k++) if (lines[i].p[k] == sep) c++;
            u32 f = ++cnt[c]; if (f > top_n) { top_n = f; top_c = c; }
        }
        if (top_c >= 2 && top_c < 512 && top_n * 10 >= (smax - 1) * 9 && top_c > best_c0) { best_sep = sep; best_c0 = top_c; }
    }
    if (!best_sep) return {};
    u32 ncols = best_c0 + 1;
    StrRef hdr = lines[0];
    size_t nb = lines.size() - 1;

    static const u8 EOL_RN[2] = {'\r', '\n'}, EOL_N[1] = {'\n'}, EOL_F[1] = {'F'};
    std::vector<StrRef> eols; eols.reserve(nb);
    std::vector<std::vector<StrRef>> cols(ncols);
    for (auto& c : cols) c.reserve(nb);
    std::vector<StrRef> fallback;

    for (size_t i = 1; i < lines.size(); i++) {
        StrRef ln = lines[i];
        StrRef eol{nullptr, 0}; u32 clen = ln.len;
        if (clen >= 2 && ln.p[clen - 2] == '\r' && ln.p[clen - 1] == '\n') { eol = {EOL_RN, 2}; clen -= 2; }
        else if (clen >= 1 && ln.p[clen - 1] == '\n') { eol = {EOL_N, 1}; clen -= 1; }
        std::vector<StrRef> parts; parts.reserve(ncols + 2);
        const u8* cur = ln.p; const u8* end = ln.p + clen;
        bool any_nonempty = false;
        while (true) {
            const u8* s = (const u8*)memchr(cur, best_sep, size_t(end - cur));
            const u8* stop = s ? s : end;
            u32 plen = u32(stop - cur);
            if (plen) any_nonempty = true;
            parts.push_back({cur, plen});
            if (!s) break;
            cur = s + 1;
        }
        if (parts.size() == ncols && any_nonempty) {
            eols.push_back(eol);
            for (u32 j = 0; j < ncols; j++) cols[j].push_back(parts[j]);
        } else {
            eols.push_back({EOL_F, 1});
            fallback.push_back(ln);
        }
    }

    std::vector<Bytes> col_blobs; col_blobs.reserve(ncols);
    std::vector<std::vector<i64>> clean_pool; clean_pool.reserve(ncols);
    std::vector<const std::vector<i64>*> prev_ptrs;
    for (u32 j = 0; j < ncols; j++) {
        std::vector<i64> cl; bool is_num = false;
        Bytes cb = encode_column(cols[j], prev_ptrs, cl, is_num, true, level);
        col_blobs.push_back(std::move(cb));
        if (is_num) { clean_pool.push_back(std::move(cl)); prev_ptrs.push_back(&clean_pool.back()); }
    }

    std::vector<i64> dummy; bool dnum = false;
    Bytes eol_b = encode_column(eols, {}, dummy, dnum, false, level);
    Bytes fb_b = encode_column(fallback, {}, dummy, dnum, false, level);

    Bytes meta; meta.push_back(best_sep); put_u32(meta, ncols); put_u32(meta, hdr.len); put_u32(meta, u32(nb));
    meta.insert(meta.end(), hdr.p, hdr.p + hdr.len);

    std::vector<Bytes> cparts;
    cparts.push_back(zc_fast(meta, level));
    cparts.push_back(zc_fast(eol_b, level));
    cparts.push_back(zc_fast(fb_b, level));
    for (const auto& cb : col_blobs) cparts.push_back(zc_fast(cb, level));

    Bytes out_percol; out_percol.push_back(1); out_percol.push_back(0);
    put_uvar(out_percol, cparts.size());
    for (const auto& cp : cparts) put_uvar(out_percol, cp.size());
    for (const auto& cp : cparts) out_percol.insert(out_percol.end(), cp.begin(), cp.end());

    Bytes flat;
    put_uvar(flat, meta.size()); flat.insert(flat.end(), meta.begin(), meta.end());
    put_uvar(flat, eol_b.size()); flat.insert(flat.end(), eol_b.begin(), eol_b.end());
    put_uvar(flat, fb_b.size()); flat.insert(flat.end(), fb_b.begin(), fb_b.end());
    for (const auto& cb : col_blobs) { put_uvar(flat, cb.size()); flat.insert(flat.end(), cb.begin(), cb.end()); }
    Bytes cz = zc_fast(flat, level);
    Bytes out_single; out_single.push_back(1); out_single.push_back(1);
    out_single.insert(out_single.end(), cz.begin(), cz.end());

    return out_percol.size() <= out_single.size() ? out_percol : out_single;
}

inline Bytes decode_arm1_csv(const u8* p, const u8* e, size_t expected_n, const Limits& L) {
    if (p >= e) throw Error("synth: a1 short");
    u8 sub = *p++;
    const u64 cap = std::max<u64>(expected_n * 4 + 65536, 65536);
    Bytes meta, eol_b, fb_b;
    std::vector<Bytes> col_blobs;
    if (sub == 0) {
        u64 np64 = get_uvar(p, e);
        if (np64 < 4 || np64 > 1028) throw Error("synth: a1 np");
        size_t np = size_t(np64);
        std::vector<size_t> lens(np);
        for (size_t i = 0; i < np; i++) {
            u64 l = get_uvar(p, e);
            if (l > size_t(e - p)) throw Error("synth: a1 plen");
            lens[i] = size_t(l);
        }
        std::vector<Bytes> parts(np);
        for (size_t i = 0; i < np; i++) {
            if (lens[i] > size_t(e - p)) throw Error("synth: a1 part");
            parts[i] = zd(p, lens[i], cap, L, false);
            p += lens[i];
        }
        if (p != e) throw Error("synth: a1 tail");
        meta = std::move(parts[0]); eol_b = std::move(parts[1]); fb_b = std::move(parts[2]);
        for (size_t i = 3; i < np; i++) col_blobs.push_back(std::move(parts[i]));
    } else if (sub == 1) {
        Bytes flat = zd(p, size_t(e - p), cap, L, false);
        const u8* q = flat.data(); const u8* qe = q + flat.size();
        auto rd = [&]() {
            u64 l = get_uvar(q, qe);
            if (l > size_t(qe - q)) throw Error("synth: a1 flat len");
            Bytes b(q, q + size_t(l)); q += size_t(l); return b;
        };
        meta = rd(); eol_b = rd(); fb_b = rd();
        while (q < qe) {
            if (col_blobs.size() >= 1024) throw Error("synth: a1 too many cols");
            col_blobs.push_back(rd());
        }
    } else throw Error("synth: a1 sub");

    const u8* mp = meta.data(); const u8* me = mp + meta.size();
    if (size_t(me - mp) < 13) throw Error("synth: a1 meta");
    u8 sep = *mp++; u32 ncols = get_u32(mp, me); u32 hdr_len = get_u32(mp, me); u32 nb = get_u32(mp, me);
    if (ncols == 0 || ncols != col_blobs.size() || size_t(me - mp) != hdr_len || hdr_len > expected_n || nb > expected_n)
        throw Error("synth: a1 meta fields");
    StrRef hdr{mp, hdr_len};

    std::vector<i64> dummy; bool dnum = false;
    FlatCol eols = decode_column(eol_b, nb, {}, dummy, dnum, expected_n + 64);
    size_t n_ok = 0;
    for (size_t i = 0; i < nb; i++) { StrRef er = eols.at(i); if (!(er.len == 1 && er.p[0] == 'F')) n_ok++; }
    FlatCol fb = decode_column(fb_b, nb - n_ok, {}, dummy, dnum, expected_n);

    std::vector<FlatCol> cols(ncols);
    std::vector<std::vector<i64>> clean_pool; clean_pool.reserve(ncols);
    std::vector<const std::vector<i64>*> prev_ptrs;
    for (u32 j = 0; j < ncols; j++) {
        std::vector<i64> cl; bool is_num = false;
        cols[j] = decode_column(col_blobs[j], n_ok, prev_ptrs, cl, is_num, expected_n);
        if (is_num) { clean_pool.push_back(std::move(cl)); prev_ptrs.push_back(&clean_pool.back()); }
    }

    Bytes out; out.reserve(expected_n);
    out.insert(out.end(), hdr.p, hdr.p + hdr.len);
    size_t ok_i = 0, fb_i = 0;
    for (size_t i = 0; i < nb; i++) {
        StrRef er = eols.at(i);
        if (er.len == 1 && er.p[0] == 'F') {
            StrRef fl = fb.at(fb_i++);
            if (out.size() + fl.len > expected_n) throw Error("synth: a1 out");
            out.insert(out.end(), fl.p, fl.p + fl.len);
        } else {
            for (u32 j = 0; j < ncols; j++) {
                if (j) { if (out.size() >= expected_n) throw Error("synth: a1 out"); out.push_back(sep); }
                StrRef cell = cols[j].at(ok_i);
                if (out.size() + cell.len > expected_n) throw Error("synth: a1 out");
                out.insert(out.end(), cell.p, cell.p + cell.len);
            }
            if (out.size() + er.len > expected_n) throw Error("synth: a1 out");
            out.insert(out.end(), er.p, er.p + er.len);
            ok_i++;
        }
    }
    if (out.size() != expected_n) throw Error("synth: a1 size mismatch");
    return out;
}

// ---------- ARM 2: Zero-Schema Log Template + Cross-Template Shared ID Pool ----------
inline Bytes encode_arm2_log(const Bytes& raw, int level) {
    auto lines = split_lines(raw);
    if (lines.size() < 20) return {};
    size_t chk = std::min<size_t>(raw.size(), 4096);
    for (size_t i = 0; i < chk; i++) if (raw[i] == 0) return {};

    std::unordered_map<std::string, u32> tmpl_map;
    std::vector<std::string> tmpl_keys;
    std::vector<u32> tmpl_nslots;
    std::vector<std::vector<std::vector<StrRef>>> tmpl_cols;
    std::vector<u32> line_tids; line_tids.reserve(lines.size());

    std::string tkey; tkey.reserve(256);
    std::vector<StrRef> vals; vals.reserve(32);

    for (StrRef ln : lines) {
        tkey.clear(); vals.clear();
        const u8* p = ln.p; u32 L = ln.len; u32 i = 0;
        while (i < L) {
            bool is_hex = (i + 2 < L && p[i] == '0' && (p[i + 1] == 'x' || p[i + 1] == 'X') && is_hex_d(p[i + 2]));
            bool is_num = (p[i] >= '0' && p[i] <= '9') || (p[i] == '-' && i + 1 < L && p[i + 1] >= '0' && p[i + 1] <= '9');
            if (is_hex) {
                u32 j = i + 2; while (j < L && is_hex_d(p[j])) j++;
                tkey.push_back(1); vals.push_back({p + i, j - i}); i = j;
            } else if (is_num) {
                u32 j = i + (p[i] == '-' ? 1 : 0); while (j < L && p[j] >= '0' && p[j] <= '9') j++;
                tkey.push_back(1); vals.push_back({p + i, j - i}); i = j;
            } else {
                u8 c = p[i++];
                if (c == 1 || c == 2) { tkey.push_back(2); tkey.push_back(char(c)); }
                else tkey.push_back(char(c));
            }
        }
        auto [it, ins] = tmpl_map.emplace(tkey, u32(tmpl_keys.size()));
        u32 tid = it->second;
        if (ins) {
            tmpl_keys.push_back(tkey);
            tmpl_nslots.push_back(u32(vals.size()));
            tmpl_cols.emplace_back(vals.size());
            if (tmpl_keys.size() * 2 > lines.size() && lines.size() > 200) return {};
        }
        line_tids.push_back(tid);
        for (size_t j = 0; j < vals.size(); j++) tmpl_cols[tid][j].push_back(vals[j]);
    }
    if (tmpl_keys.size() * 2 > lines.size()) return {};

    std::unordered_map<std::string, u32> long_cnt, long_last_t, long_ntmpl;
    for (size_t t = 0; t < tmpl_keys.size(); t++) {
        for (size_t j = 0; j < tmpl_cols[t].size(); j++) {
            for (StrRef v : tmpl_cols[t][j]) {
                if (v.len >= 8 && v.len <= 32) {
                    std::string s((const char*)v.p, v.len);
                    long_cnt[s]++;
                    auto it = long_last_t.find(s);
                    if (it == long_last_t.end() || it->second != u32(t)) { long_last_t[s] = u32(t); long_ntmpl[s]++; }
                }
            }
        }
    }
    std::vector<std::pair<u32, std::string>> gfreq;
    for (auto& kv : long_cnt) if (kv.second >= 2 && long_ntmpl[kv.first] >= 2) gfreq.push_back({kv.second, kv.first});
    std::sort(gfreq.begin(), gfreq.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    std::vector<std::string> gpool; gpool.reserve(gfreq.size());
    std::unordered_map<std::string, u32> gmap; gmap.reserve(gfreq.size() * 2 + 1);
    for (auto& kv : gfreq) { gmap[kv.second] = u32(gpool.size()); gpool.push_back(std::move(kv.second)); }

    Bytes meta; put_u32(meta, u32(lines.size())); put_u32(meta, u32(tmpl_keys.size()));
    put_uvar(meta, gpool.size());
    for (const auto& gs : gpool) { meta.insert(meta.end(), gs.begin(), gs.end()); meta.push_back(0); }
    for (size_t t = 0; t < tmpl_keys.size(); t++) { put_uvar(meta, tmpl_keys[t].size()); put_uvar(meta, tmpl_nslots[t]); }
    for (const auto& tk : tmpl_keys) meta.insert(meta.end(), tk.begin(), tk.end());

    Bytes tids_b; for (u32 tid : line_tids) put_uvar(tids_b, tid);

    Bytes num_buf, txt_buf, col_is_num;
    std::vector<u32> col_lens;
    for (size_t t = 0; t < tmpl_keys.size(); t++) {
        for (size_t j = 0; j < tmpl_cols[t].size(); j++) {
            const auto& col = tmpl_cols[t][j];
            size_t hits = 0;
            if (!gpool.empty()) {
                for (StrRef v : col) if (v.len >= 8 && v.len <= 32 && gmap.count(std::string((const char*)v.p, v.len))) hits++;
            }
            Bytes cb; bool is_num = false;
            if (!gpool.empty() && hits >= std::max<size_t>(2, col.size() / 2)) {
                std::vector<i64> gids; gids.reserve(col.size());
                std::vector<StrRef> misses;
                for (StrRef v : col) {
                    if (v.len >= 8 && v.len <= 32) {
                        auto it = gmap.find(std::string((const char*)v.p, v.len));
                        if (it != gmap.end()) { gids.push_back(i64(it->second)); continue; }
                    }
                    gids.push_back(-1); misses.push_back(v);
                }
                std::vector<i64> dcl; bool dnum = false;
                Bytes mblob = encode_column(misses, {}, dcl, dnum, false, level, false);
                Bytes gblob = encode_int_stream(gids, {}, dcl, false, level);
                cb.push_back(8); put_uvar(cb, misses.size()); put_uvar(cb, mblob.size());
                cb.insert(cb.end(), mblob.begin(), mblob.end());
                cb.insert(cb.end(), gblob.begin(), gblob.end());
                is_num = true;
            } else {
                std::vector<i64> dummy;
                cb = encode_column(col, {}, dummy, is_num, false, level, false);
            }
            col_is_num.push_back(is_num ? 1 : 0);
            col_lens.push_back(u32(cb.size()));
            Bytes& dst = is_num ? num_buf : txt_buf;
            dst.insert(dst.end(), cb.begin(), cb.end());
        }
    }
    meta.insert(meta.end(), col_is_num.begin(), col_is_num.end());
    for (u32 L : col_lens) put_uvar(meta, L);

    Bytes pm = zc_fast(meta, level), pt = zc_fast(tids_b, level), pn = zc_fast(num_buf, level), px = zc_fast(txt_buf, level);
    Bytes out_split; out_split.push_back(2); out_split.push_back(0);
    put_uvar(out_split, pm.size()); put_uvar(out_split, pt.size()); put_uvar(out_split, pn.size()); put_uvar(out_split, px.size());
    out_split.insert(out_split.end(), pm.begin(), pm.end());
    out_split.insert(out_split.end(), pt.begin(), pt.end());
    out_split.insert(out_split.end(), pn.begin(), pn.end());
    out_split.insert(out_split.end(), px.begin(), px.end());

    Bytes single;
    put_uvar(single, meta.size()); put_uvar(single, tids_b.size()); put_uvar(single, num_buf.size()); put_uvar(single, txt_buf.size());
    single.insert(single.end(), meta.begin(), meta.end());
    single.insert(single.end(), tids_b.begin(), tids_b.end());
    single.insert(single.end(), num_buf.begin(), num_buf.end());
    single.insert(single.end(), txt_buf.begin(), txt_buf.end());
    Bytes ps = zc_fast(single, level);
    Bytes out_single; out_single.push_back(2); out_single.push_back(1);
    out_single.insert(out_single.end(), ps.begin(), ps.end());

    return out_split.size() <= out_single.size() ? out_split : out_single;
}

inline Bytes reassemble_arm2_inner(const Bytes& meta, const Bytes& tids_b, const Bytes& num_buf, const Bytes& txt_buf, size_t expected_n) {
    const u8* mp = meta.data(); const u8* me = mp + meta.size();
    u32 nlines = get_u32(mp, me), ntmpl = get_u32(mp, me);
    if (nlines == 0 || nlines > expected_n || ntmpl == 0 || ntmpl > nlines) throw Error("synth: a2 counts");
    u64 ng64 = get_uvar(mp, me);
    if (ng64 > expected_n) throw Error("synth: a2 ngpool");
    size_t ngpool = size_t(ng64);
    std::vector<StrRef> gpool(ngpool);
    for (size_t i = 0; i < ngpool; i++) {
        const u8* nul = (const u8*)memchr(mp, 0, size_t(me - mp));
        if (!nul) throw Error("synth: a2 gpool");
        gpool[i] = {mp, u32(nul - mp)}; mp = nul + 1;
    }
    std::vector<u32> tlens(ntmpl), nslots(ntmpl);
    size_t tot_cols = 0;
    for (u32 t = 0; t < ntmpl; t++) {
        u64 tl = get_uvar(mp, me), ns = get_uvar(mp, me);
        if (tl > size_t(me - mp) || ns > expected_n || tot_cols + size_t(ns) > expected_n) throw Error("synth: a2 tmpl");
        tlens[t] = u32(tl); nslots[t] = u32(ns); tot_cols += size_t(ns);
    }
    std::vector<std::vector<Bytes>> tsegs(ntmpl);
    for (u32 t = 0; t < ntmpl; t++) {
        if (tlens[t] > size_t(me - mp)) throw Error("synth: a2 tkey");
        const u8* tp = mp; const u8* te = mp + tlens[t]; mp = te;
        Bytes cur;
        while (tp < te) {
            u8 c = *tp++;
            if (c == 2) { if (tp >= te) throw Error("synth: a2 esc"); cur.push_back(*tp++); }
            else if (c == 1) { tsegs[t].push_back(std::move(cur)); cur.clear(); }
            else cur.push_back(c);
        }
        tsegs[t].push_back(std::move(cur));
        if (tsegs[t].size() != size_t(nslots[t]) + 1) throw Error("synth: a2 slots");
    }
    if (size_t(me - mp) < tot_cols) throw Error("synth: a2 flags");
    const u8* col_is_num = mp; mp += tot_cols;
    for (size_t i = 0; i < tot_cols; i++) if (col_is_num[i] > 1) throw Error("synth: a2 flag");
    std::vector<u32> col_lens(tot_cols);
    for (size_t i = 0; i < tot_cols; i++) {
        u64 L = get_uvar(mp, me);
        if (L > num_buf.size() + txt_buf.size()) throw Error("synth: a2 clen");
        col_lens[i] = u32(L);
    }
    if (mp != me) throw Error("synth: a2 meta tail");

    const u8* tp2 = tids_b.data(); const u8* te2 = tp2 + tids_b.size();
    std::vector<u32> line_tids(nlines), tcnt(ntmpl, 0);
    for (u32 i = 0; i < nlines; i++) {
        u64 tid = get_uvar(tp2, te2);
        if (tid >= ntmpl) throw Error("synth: a2 tid");
        line_tids[i] = u32(tid); tcnt[size_t(tid)]++;
    }
    if (tp2 != te2) throw Error("synth: a2 tids tail");

    size_t np = 0, xp = 0, ci = 0;
    std::vector<std::vector<FlatCol>> cols(ntmpl);
    for (u32 t = 0; t < ntmpl; t++) {
        cols[t].resize(nslots[t]);
        for (u32 j = 0; j < nslots[t]; j++) {
            u32 L = col_lens[ci];
            const Bytes& src = col_is_num[ci] ? num_buf : txt_buf;
            size_t& off = col_is_num[ci] ? np : xp;
            if (L > src.size() - off) throw Error("synth: a2 col oob");
            Bytes blob(src.begin() + off, src.begin() + off + L); off += L;
            if (!blob.empty() && blob[0] == 8) {
                const u8* bp = blob.data() + 1; const u8* be = blob.data() + blob.size();
                u64 nm64 = get_uvar(bp, be), ml64 = get_uvar(bp, be);
                if (nm64 > tcnt[t] || ml64 > size_t(be - bp)) throw Error("synth: a2 col8");
                Bytes mblob(bp, bp + size_t(ml64)); bp += size_t(ml64);
                std::vector<i64> dcl; bool dnum = false;
                FlatCol misses = decode_column(mblob, size_t(nm64), {}, dcl, dnum, expected_n);
                auto gids = decode_int_stream(bp, be, tcnt[t], {}, dcl);
                if (bp != be) throw Error("synth: a2 col8 tail");
                FlatCol fc; fc.off.resize(tcnt[t] + 1, 0); fc.buf.reserve(std::min<size_t>(size_t(tcnt[t]) * 12, expected_n));
                size_t mi = 0;
                for (u32 r = 0; r < tcnt[t]; r++) {
                    fc.off[r] = u32(fc.buf.size());
                    StrRef cell;
                    if (gids[r] == -1) {
                        if (mi >= size_t(nm64)) throw Error("synth: a2 miss oob");
                        cell = misses.at(mi++);
                    } else {
                        if (gids[r] < 0 || u64(gids[r]) >= ngpool) throw Error("synth: a2 gid oob");
                        cell = gpool[size_t(gids[r])];
                    }
                    if (fc.buf.size() + cell.len > expected_n) throw Error("synth: a2 col8 cap");
                    fc.buf.insert(fc.buf.end(), cell.p, cell.p + cell.len);
                }
                if (mi != size_t(nm64)) throw Error("synth: a2 miss count");
                fc.off[tcnt[t]] = u32(fc.buf.size());
                cols[t][j] = std::move(fc);
            } else {
                std::vector<i64> dummy; bool dnum = false;
                cols[t][j] = decode_column(blob, tcnt[t], {}, dummy, dnum, expected_n);
            }
            ci++;
        }
    }
    if (np != num_buf.size() || xp != txt_buf.size()) throw Error("synth: a2 buf tail");

    Bytes out; out.reserve(expected_n);
    std::vector<u32> tpos(ntmpl, 0);
    for (u32 i = 0; i < nlines; i++) {
        u32 tid = line_tids[i]; u32 row = tpos[tid]++;
        const auto& segs = tsegs[tid];
        if (out.size() + segs[0].size() > expected_n) throw Error("synth: a2 out");
        out.insert(out.end(), segs[0].begin(), segs[0].end());
        for (u32 j = 0; j < nslots[tid]; j++) {
            StrRef cell = cols[tid][j].at(row);
            if (out.size() + cell.len + segs[j + 1].size() > expected_n) throw Error("synth: a2 out");
            out.insert(out.end(), cell.p, cell.p + cell.len);
            out.insert(out.end(), segs[j + 1].begin(), segs[j + 1].end());
        }
    }
    if (out.size() != expected_n) throw Error("synth: a2 size mismatch");
    return out;
}

inline Bytes decode_arm2_log(const u8* p, const u8* e, size_t expected_n, const Limits& L) {
    if (p >= e) throw Error("synth: a2 short");
    u8 sub = *p++;
    const u64 cap = std::max<u64>(expected_n * 4 + 65536, 65536);
    Bytes meta, tids_b, num_buf, txt_buf;
    if (sub == 0) {
        u64 ls[4];
        for (int k = 0; k < 4; k++) { ls[k] = get_uvar(p, e); if (ls[k] > size_t(e - p)) throw Error("synth: a2 len"); }
        if (ls[0] + ls[1] + ls[2] + ls[3] != u64(e - p)) throw Error("synth: a2 sum");
        meta = zd(p, size_t(ls[0]), cap, L, false); p += size_t(ls[0]);
        tids_b = zd(p, size_t(ls[1]), cap, L, false); p += size_t(ls[1]);
        num_buf = zd(p, size_t(ls[2]), cap, L, false); p += size_t(ls[2]);
        txt_buf = zd(p, size_t(ls[3]), cap, L, false); p += size_t(ls[3]);
    } else if (sub == 1) {
        Bytes s = zd(p, size_t(e - p), cap, L, false);
        const u8* q = s.data(); const u8* qe = q + s.size();
        u64 ls[4];
        for (int k = 0; k < 4; k++) { ls[k] = get_uvar(q, qe); if (ls[k] > size_t(qe - q)) throw Error("synth: a2 slen"); }
        if (ls[0] + ls[1] + ls[2] + ls[3] != u64(qe - q)) throw Error("synth: a2 ssum");
        meta.assign(q, q + size_t(ls[0])); q += size_t(ls[0]);
        tids_b.assign(q, q + size_t(ls[1])); q += size_t(ls[1]);
        num_buf.assign(q, q + size_t(ls[2])); q += size_t(ls[2]);
        txt_buf.assign(q, q + size_t(ls[3])); q += size_t(ls[3]);
    } else throw Error("synth: a2 sub");
    return reassemble_arm2_inner(meta, tids_b, num_buf, txt_buf, expected_n);
}

// ---------- ARM 3: Binary Record Stride + DP Field-Width Program Synthesis ----------
inline u64 flt_ord_fwd(u64 v, u32 w) {
    u64 sign = 1ull << (8 * w - 1);
    u64 mask = (w == 8) ? ~0ull : ((1ull << (8 * w)) - 1ull);
    return (v & sign) ? ((~v) & mask) : (v | sign);
}
inline u64 flt_ord_inv(u64 u, u32 w) {
    u64 sign = 1ull << (8 * w - 1);
    u64 mask = (w == 8) ? ~0ull : ((1ull << (8 * w)) - 1ull);
    return (u & sign) ? (u & ~sign) : ((~u) & mask);
}

inline u32 detect_binary_stride(const Bytes& raw) {
    if (raw.size() < 4096) return 0;
    size_t m = std::min<size_t>(raw.size(), 131072);
    const u8* q = raw.data() + (raw.size() - m) / 2;
    u64 sum = 0; u32 best = 0, arg = 0;
    std::vector<u32> hit(129, 0);
    for (u32 r = 2; r <= 128; r++) {
        u32 k = 0; for (size_t i = 128; i < m; i++) k += (q[i] == q[i - r]);
        hit[r] = k; sum += k;
        if (k > best) { best = k; arg = r; }
    }
    for (u32 r = 2; r < arg; r++) if (arg % r == 0 && hit[r] * 100 >= best * 97) { arg = r; break; }
    return (u64(best) * 127 * 10 > sum * 13) ? arg : 0;
}

inline Bytes apply_field_fwd(const u8* raw, size_t nrec, u32 stride, u32 foff, u32 w, u8 op) {
    Bytes tmp(nrec * w);
    for (size_t r = 0; r < nrec; r++) memcpy(&tmp[r * w], raw + r * stride + foff, w);
    auto do_xor = [&]() {
        Bytes x(nrec * w);
        memcpy(x.data(), tmp.data(), w);
        for (size_t r = 1; r < nrec; r++) for (u32 b = 0; b < w; b++) x[r * w + b] = tmp[r * w + b] ^ tmp[(r - 1) * w + b];
        tmp.swap(x);
    };
    auto do_delta = [&](bool be, bool d2, bool flt_ord) {
        auto rd = [&](const u8* s) -> u64 {
            u64 v = 0;
            if (be) { for (u32 b = 0; b < w; b++) v = (v << 8) | s[b]; }
            else    { for (u32 b = 0; b < w; b++) v |= u64(s[b]) << (8 * b); }
            return flt_ord ? flt_ord_fwd(v, w) : v;
        };
        auto wr = [&](u8* d, u64 v) {
            if (be) { for (int b = int(w) - 1; b >= 0; b--) { d[b] = u8(v); v >>= 8; } }
            else    { for (u32 b = 0; b < w; b++) { d[b] = u8(v); v >>= 8; } }
        };
        Bytes x(nrec * w);
        u64 prev = 0, prev_d = 0;
        for (size_t r = 0; r < nrec; r++) {
            u64 v = rd(&tmp[r * w]);
            u64 d = (r == 0) ? v : (v - prev);
            u64 outv = (d2 && r >= 2) ? (d - prev_d) : d;
            wr(&x[r * w], outv);
            prev = v; prev_d = d;
        }
        tmp.swap(x);
    };
    if (op == 2 || op == 3) do_xor();
    else if (op == 4 || op == 5) do_delta(false, false, false);
    else if (op == 6 || op == 7) do_delta(true, false, false);
    else if (op == 8) do_delta(false, true, false);
    else if (op == 9) do_delta(true, true, false);
    else if (op == 10) do_delta(false, false, true);
    else if (op == 11) do_delta(true, false, true);
    else if (op == 12) do_delta(false, true, true);
    else if (op == 13) do_delta(true, true, true);

    bool tp = (op == 1 || op == 3 || op == 5 || op == 7 || op >= 8);
    if (!tp || w == 1) return tmp;
    Bytes out(nrec * w);
    for (size_t r = 0; r < nrec; r++) for (u32 b = 0; b < w; b++) out[b * nrec + r] = tmp[r * w + b];
    return out;
}

inline void apply_field_inv(const Bytes& src, u8* dst, size_t nrec, u32 stride, u32 foff, u32 w, u8 op) {
    if (src.size() != nrec * w) throw Error("synth: a3 field len");
    bool tp = (op == 1 || op == 3 || op == 5 || op == 7 || op >= 8);
    Bytes tmp(nrec * w);
    if (tp && w > 1) {
        for (size_t r = 0; r < nrec; r++) for (u32 b = 0; b < w; b++) tmp[r * w + b] = src[b * nrec + r];
    } else tmp = src;

    if (op == 2 || op == 3) {
        for (size_t r = 1; r < nrec; r++) for (u32 b = 0; b < w; b++) tmp[r * w + b] ^= tmp[(r - 1) * w + b];
    } else if (op >= 4) {
        bool be = (op == 6 || op == 7 || op == 9 || op == 11 || op == 13);
        bool d2 = (op == 8 || op == 9 || op == 12 || op == 13);
        bool flt_ord = (op >= 10);
        auto rd = [&](const u8* s) -> u64 {
            u64 v = 0;
            if (be) { for (u32 b = 0; b < w; b++) v = (v << 8) | s[b]; }
            else    { for (u32 b = 0; b < w; b++) v |= u64(s[b]) << (8 * b); }
            return v;
        };
        auto wr = [&](u8* d, u64 v) {
            if (flt_ord) v = flt_ord_inv(v, w);
            if (be) { for (int b = int(w) - 1; b >= 0; b--) { d[b] = u8(v); v >>= 8; } }
            else    { for (u32 b = 0; b < w; b++) { d[b] = u8(v); v >>= 8; } }
        };
        u64 a0 = 0, a1 = 0;
        for (size_t r = 0; r < nrec; r++) {
            u64 v = rd(&tmp[r * w]);
            if (d2) {
                if (r == 0) a0 = v;
                else if (r == 1) { a1 = v; a0 += a1; }
                else { a1 += v; a0 += a1; }
            } else {
                a0 = (r == 0) ? v : (a0 + v);
            }
            wr(&tmp[r * w], a0);
        }
    }
    for (size_t r = 0; r < nrec; r++) memcpy(dst + r * stride + foff, &tmp[r * w], w);
}

inline Bytes encode_arm3_binrec(const Bytes& raw, int level) {
    u32 r = detect_binary_stride(raw);
    if (r < 2 || raw.size() < size_t(r) * 64) return {};
    size_t nrec = raw.size() / r;
    size_t tail = raw.size() - nrec * r;
    size_t sample_n = std::min<size_t>(nrec, 8192);
    std::vector<u64> dp(r + 1, 1ull << 60);
    struct Step { u32 prev; u8 w; u8 op; };
    std::vector<Step> back(r + 1);
    dp[0] = 0;
    for (u32 i = 0; i < r; i++) {
        if (dp[i] >= (1ull << 59)) continue;
        for (u32 w : {1u, 2u, 4u, 8u}) {
            if (i + w > r) continue;
            u8 max_op = (w == 1) ? 4 : ((w == 4 || w == 8) ? 13 : 9);
            for (u8 op = 0; op <= max_op; op++) {
                if (w == 1 && (op == 1 || op == 3)) continue;
                Bytes fb = apply_field_fwd(raw.data(), sample_n, r, i, w, op);
                u64 cost = zc_fast(fb, 3).size() + 12;
                if (dp[i] + cost < dp[i + w]) {
                    dp[i + w] = dp[i] + cost;
                    back[i + w] = {i, u8(w), op};
                }
            }
        }
    }
    std::vector<std::pair<u8, u8>> prog;
    for (u32 cur = r; cur > 0; cur = back[cur].prev) prog.push_back({back[cur].w, back[cur].op});
    std::reverse(prog.begin(), prog.end());

    std::vector<Bytes> streams; streams.reserve(prog.size());
    u32 foff = 0;
    for (auto [w, op] : prog) {
        Bytes fb = apply_field_fwd(raw.data(), nrec, r, foff, w, op);
        streams.push_back(zc_fast(fb, level));
        foff += w;
    }
    Bytes out;
    out.push_back(3);
    put_uvar(out, raw.size());
    put_uvar(out, r);
    put_uvar(out, prog.size());
    for (auto [w, op] : prog) { out.push_back(w); out.push_back(op); }
    for (const auto& s : streams) put_uvar(out, s.size());
    for (const auto& s : streams) out.insert(out.end(), s.begin(), s.end());
    if (tail) out.insert(out.end(), raw.end() - ptrdiff_t(tail), raw.end());
    return out;
}

inline Bytes decode_arm3_binrec(const u8* p, const u8* e, size_t expected_n, const Limits& L) {
    u64 raw_len = get_uvar(p, e), r64 = get_uvar(p, e), nf64 = get_uvar(p, e);
    if (raw_len != expected_n || r64 < 2 || r64 > 128 || nf64 == 0 || nf64 > r64) throw Error("synth: a3 hdr");
    u32 r = u32(r64); size_t nf = size_t(nf64);
    if (size_t(e - p) < 2 * nf) throw Error("synth: a3 prog");
    std::vector<std::pair<u8, u8>> prog(nf);
    u32 sum_w = 0;
    for (size_t i = 0; i < nf; i++) {
        u8 w = *p++, op = *p++;
        if (w != 1 && w != 2 && w != 4 && w != 8) throw Error("synth: a3 w");
        u8 max_op = (w == 1) ? 4 : ((w == 4 || w == 8) ? 13 : 9);
        if (op > max_op) throw Error("synth: a3 op");
        prog[i] = {w, op}; sum_w += w;
    }
    if (sum_w != r) throw Error("synth: a3 sum_w");
    std::vector<size_t> lens(nf);
    for (size_t i = 0; i < nf; i++) {
        u64 l = get_uvar(p, e);
        if (l > size_t(e - p)) throw Error("synth: a3 slen");
        lens[i] = size_t(l);
    }
    size_t nrec = expected_n / r;
    size_t tail = expected_n - nrec * r;
    Bytes out(expected_n);
    u32 foff = 0;
    for (size_t i = 0; i < nf; i++) {
        if (lens[i] > size_t(e - p)) throw Error("synth: a3 stream");
        Bytes fb = zd(p, lens[i], nrec * prog[i].first, L, true);
        p += lens[i];
        apply_field_inv(fb, out.data(), nrec, r, foff, prog[i].first, prog[i].second);
        foff += prog[i].first;
    }
    if (size_t(e - p) != tail) throw Error("synth: a3 tail");
    if (tail) memcpy(out.data() + nrec * r, p, tail);
    return out;
}

// ---------- Codec 15 Public API ----------
// Returns empty Bytes if no structural arm beats zstd_limit (so caller emits plain ZSTD/RAW with zero overhead).
inline Bytes encode(const Bytes& raw, int level, size_t zstd_limit) {
    if (raw.size() < 256) return {};
    size_t chk = std::min<size_t>(raw.size(), 4096);
    bool is_bin = memchr(raw.data(), 0, chk) != nullptr;
    Bytes best;
    auto offer = [&](Bytes cand) {
        if (!cand.empty() && cand.size() < zstd_limit && (best.empty() || cand.size() < best.size()))
            best = std::move(cand);
    };
    if (is_bin) {
        offer(encode_arm3_binrec(raw, level));
    } else {
        offer(encode_arm1_csv(raw, level));
        if (best.empty()) offer(encode_arm2_log(raw, level));
    }
    return best;
}

inline Bytes decode(const u8* d, size_t len, size_t expected_n, const Limits& L) {
    if (len < 2 || expected_n == 0) throw Error("synth: short");
    u8 arm = d[0];
    if (arm == 1) return decode_arm1_csv(d + 1, d + len, expected_n, L);
    if (arm == 2) return decode_arm2_log(d + 1, d + len, expected_n, L);
    if (arm == 3) return decode_arm3_binrec(d + 1, d + len, expected_n, L);
    throw Error("synth: unknown arm");
}

} // namespace efex::synth
