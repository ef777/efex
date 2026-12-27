// BWX: Burrows-Wheeler transform (libsais) + a small bitwise context mixer over the transformed bytes.
// Payload: u32le primary index | range coded bytes. Research codec: the point is CM-class ratio at many times the speed.
#pragma once
#include "../src/cmx.hpp"
extern "C" {
#include "libsais.h"
}
namespace efex {
struct BwxModel {
    // dual-rate probability counters, 16-bit
    std::vector<u16> t0, t1, t2; std::vector<u16> rr; std::vector<i32> w; AMap a1, a2;
    u32 c0 = 1, c1 = 0, c2 = 0, run = 0, bp = 0; int pr = 32768, st = 0, p0 = 32768; int LR = 80; i32 in[8]{}; u32 ws = 0; u32 i1 = 0, i2 = 0, ir = 0; int ebit = -1;
    static constexpr int R0 = 2, R1 = 4, R2 = 7, H2 = 12;
    BwxModel() : t0(256, 32768), t1(65536 * 2, 32768), t2((size_t(256) << H2) * 2, 32768), rr(64 * 2 * 8, 32768),
        w(size_t(256) * 8, 0), a1(1024 * 33, 127), a2(1024 * 33, 127) {
        for (size_t i = 0; i < w.size(); i++) w[i] = (i % 8 == 7) ? 0 : 65536 * 3 / 10;
        for (auto* a : {&a1, &a2}) for (size_t i = 0; i < a->t.size(); i++) a->t[i] = u32(squash((int(i % 33) - 16) * 176)) << 16 | 6;
        predict(); }
    static void up(u16& p, int y, int r) { if (y) p += (65535 - p) >> r; else p -= p >> r; }
    void predict() {
        i1 = c1 << 8 | c0; i2 = ((u32(c2 * 0x9E3779B1u ^ c1 * 0x85EBCA77u) >> (32 - H2)) << 8) | c0;
        const u32 e = (c1 | 256) >> (8 - bp); ebit = e == c0 ? int((c1 >> (7 - bp)) & 1) : -1;
        const u32 rb = std::min(run, 63u); ir = (rb * 2 + u32(ebit > 0)) * 8 + bp;
        in[0] = stretch(t0[c0]); in[1] = stretch(t1[2 * i1]); in[2] = stretch(t1[2 * i1 + 1]); in[3] = stretch(t2[2 * i2]); in[4] = stretch(t2[2 * i2 + 1]);
        in[5] = ebit < 0 ? 0 : stretch(rr[ir]); in[6] = ebit < 0 ? 0 : (ebit ? 1 : -1) * int(std::min(run, 31u)) * 32; in[7] = 256;
        ws = (std::min(run, 3u) * 2 + u32(ebit >= 0)) * 8 + bp; const i32* W = &w[size_t(ws) * 8];
        st = std::clamp(mix_dot<8>(in, W) >> 4, -ZMAX, ZMAX); p0 = squash(st);
        auto apm = [&](AMap& a, u32 c) { int q = st + ZMAX + 1, k = q / 176, f = q % 176; u32 ix = c * 33 + u32(k);
            int r = int((i64(a.t[ix] >> 16) * (176 - f) + i64(a.t[ix + 1] >> 16) * f) / 176); a.idx = ix + (f >= 88); return r; };
        const int r1 = apm(a1, u32(ebit + 1) << 8 | c0), r2 = apm(a2, std::min(run, 3u) << 8 | c0);
        pr = std::clamp((p0 * 2 + r1 + r2 + 2) >> 2, 32, 65536 - 32); }
    void update(int y) {
        up(t0[c0], y, R0); up(t1[2 * i1], y, R1); up(t1[2 * i1 + 1], y, R2); up(t2[2 * i2], y, R1); up(t2[2 * i2 + 1], y, R2); if (ebit >= 0) up(rr[ir], y == ebit, 5);
        { const i32 e = (((y ? 65535 : 0) - p0) * LR) >> 6; if (e) mix_train<8>(in, &w[size_t(ws) * 8], e); }
        a1.upd(y); a2.upd(y);
        c0 = c0 << 1 | u32(y); bp++;
        if (bp == 8) { const u32 c = c0 & 255; run = c == c1 ? run + 1 : 0; c2 = c1; c1 = c; c0 = 1; bp = 0; }
        predict(); } };
inline Bytes bwx_encode(const u8* d, size_t n) {
    Bytes u(n); std::vector<int32_t> A(n + 1); const int32_t pi = n ? libsais_bwt(d, u.data(), A.data(), int32_t(n), 0, nullptr) : 0;
    if (pi < 0) throw std::runtime_error("bwx: bwt"); A.clear(); A.shrink_to_fit();
    Bytes o{u8(pi), u8(pi >> 8), u8(pi >> 16), u8(pi >> 24)}; auto m = std::make_unique<BwxModel>(); Bytes y = encode_with(*m, u.data(), n); o.insert(o.end(), y.begin(), y.end()); return o; }
inline Bytes bwx_decode(const u8* d, size_t len, size_t n) {
    if (len < 4) throw std::runtime_error("bwx: short"); const int32_t pi = int32_t(u32(d[0]) | u32(d[1]) << 8 | u32(d[2]) << 16 | u32(d[3]) << 24);
    if (pi < 0 || size_t(pi) > n) throw std::runtime_error("bwx: index");
    auto m = std::make_unique<BwxModel>(); Bytes u = decode_with(*m, d + 4, len - 4, n); if (!n) return u;
    Bytes x(n); std::vector<int32_t> A(n + 1); if (libsais_unbwt(u.data(), x.data(), A.data(), int32_t(n), nullptr, pi) != 0) throw std::runtime_error("bwx: unbwt"); return x; }
} // namespace efex
