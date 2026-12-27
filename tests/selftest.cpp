// Golden vectors, boundaries, exhaustive truncation, bit flips and random fuzz. Exit code 0 on success.
#include "../src/message.hpp"
#include <cstdio>
#include <random>
using namespace efex;
static int bad = 0, n_ok = 0;
#define CHECK(c) do { if (c) n_ok++; else { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static std::string hex(const Bytes& b) { std::string s; char t[3]; for (u8 c : b) { snprintf(t, 3, "%02x", c); s += t; } return s; }
static Bytes B(const char* s) { return Bytes(s, s + strlen(s)); }
template <class F> static bool rejects(F f) { try { f(); return false; } catch (const std::exception&) { return true; } }
int main(int c, char** v) {
    const int rounds = c > 1 ? atoi(v[1]) : 3000; std::mt19937 g(c > 2 ? unsigned(atoi(v[2])) : 1); auto rnd = [&](u32 n) { return u32(g() % n); };
    // section 10.2 vectors from 3.0
    Bytes seq; for (int i = 0; i < 256; i++) seq.push_back(u8(i));
    CHECK(hex(cm7<true>(nullptr, 0, 0)) == "00000000"); CHECK(hex(cm7<true>(B("abc").data(), 3, 3)) == "9e9a3064faf7"); { u8 f = 255; CHECK(hex(cm7<true>(&f, 1, 1)) == "0000000000"); }
    { Bytes y = cm7<true>(seq.data(), 256, 256); CHECK(y.size() == 244 && crc32(y) == 0x391f16a3u); }
    CHECK(hex(num_forward(B("007\n009\n011\n"), 2)) == "09000000ff030aff030aff030a0e0900"); CHECK(hex(header(1, 0, B("abc"), {})) == "4546583301000000030000000000000000000000c241243500000000a8676d13");
    // CMX vectors and table fingerprints, compared across compilers and CPUs
    printf("cmx states %d crc sq %08x st %08x next %08x\n", ST.count, crc32((const u8*)LG.sq, sizeof LG.sq), crc32((const u8*)LG.st, sizeof LG.st), crc32(&ST.next[0][0], sizeof ST.next));
    Bytes big; for (int i = 0; i < 6000; i++) { char t[64]; snprintf(t, 64, "%05d;%d;Çınar İŞ ısı;%u\r\n", i, 700000 + 5 * i, rnd(1000)); Bytes q = B(t); big.insert(big.end(), q.begin(), q.end()); }
    std::mt19937 gg(5); Bytes rec; for (int i = 0; i < 3000; i++) { for (int k = 0; k < 13; k++) rec.push_back(u8(k < 9 ? k * 3 + (i >> 6) : gg())); }
    for (const Bytes& x : {Bytes{}, B("abc"), Bytes{255}, seq, B("Çınar, ısı ve İŞ"), rec}) { Bytes y = cmx_encode(x); CHECK(cmx_decode(y.data(), y.size(), x.size()) == x); printf("cmx %zu %zu %08x\n", x.size(), y.size(), crc32(y)); }
    for (const Bytes& x : {Bytes{}, B("abc"), B("# Başlık\n\n- [link](https://example.com) metin"), rec}) { Bytes y = b1_encode(x); CHECK(b1_decode(y.data(), y.size(), x.size()) == x); printf("cmxb %zu %zu %08x\n", x.size(), y.size(), crc32(y)); }
    // boundaries for both revisions
    for (size_t n : {0u, 1u, 2u, 255u, 256u, 65535u, 65536u, 65537u, 131072u, 131073u}) for (int rev : {1, 2}) { Bytes x; while (x.size() < n) { x.push_back(u8("0009\xff\x01\r\nabc"[x.size() % 11])); } Options o; o.rev = rev; o.exact = rev == 1; Bytes y = pack(x, o); CHECK(unpack(y.data(), y.size()) == x); CHECK(y.size() <= n + 32); }
    { Options o; o.archive = false; for (size_t n : {(1u << 20) - 1, 1u << 20, (1u << 20) + 1}) { Bytes x(n); for (auto& q : x) q = u8(rnd(4) + '0'); Bytes y = pack(x, o); CHECK(unpack(y.data(), y.size()) == x); } }
    for (int i = 0; i < 2000; i++) { Bytes x(rnd(400)); for (auto& q : x) q = u8(rnd(3) ? "0123456789\n\xff,-"[rnd(14)] : rnd(256)); for (int d : {1, 2}) CHECK(num_inverse(num_forward(x, d), d, x.size()) == x); }
    // corrupt files: every truncation, single bit flips with repaired header/index CRC, random payload damage
    Bytes doc(big.begin(), big.begin() + 3000); std::vector<Bytes> files; for (Codec k : {RAW, ZSTD, D1Z, D2Z, CM7, CMX, D1X, D2X, CMXF, CMXB}) { Bytes idx, p = encode_part(k, doc); put(idx, 0, 8); put(idx, 0, 8); put(idx, crc32(doc), 4); idx.push_back(k); put(idx, 0, 3); Bytes h = header(2, 2, doc, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), p.begin(), p.end()); files.push_back(h); CHECK(unpack(h.data(), h.size()) == doc); }
    { Bytes idx, p = prior_encode(big, doc); put(idx, 0, 8); put(idx, 0, 8); put(idx, crc32(doc), 4); idx.push_back(CMXP); put(idx, 0, 3); Bytes h = header(2, 2, doc, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), p.begin(), p.end());
      Limits Q; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &doc; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &big; CHECK(unpack(h.data(), h.size(), Q) == doc); }
    Limits L; L.max_output = 1 << 22; L.threads = 1; int same = 0;
    for (auto& f : files) { for (size_t n = 0; n < f.size(); n += f.size() > 900 && n > 100 ? 23 : 1) CHECK(rejects([&] { unpack(f.data(), n, L); })); Bytes t = f; t.push_back(0); CHECK(rejects([&] { unpack(t.data(), t.size(), L); })); }
    auto fix = [](Bytes& f) { u64 n = get(&f[16], 4); if (n * 24 + 32 <= f.size()) { u32 k = crc32(&f[32], size_t(n * 24)); for (int i = 0; i < 4; i++) f[24 + i] = u8(k >> (8 * i)); } u32 k = crc32(f.data(), 28); for (int i = 0; i < 4; i++) f[28 + i] = u8(k >> (8 * i)); };
    for (int i = 0; i < rounds; i++) { Bytes f = files[rnd(u32(files.size()))]; const u32 span = rnd(2) ? 60 : u32(f.size()); for (u32 k = 1 + rnd(4); k--;) f[rnd(span)] ^= u8(1 << rnd(8)); if (rnd(8) == 0) f.resize(32 + rnd(u32(f.size() - 32))); fix(f);
        try { Bytes x = unpack(f.data(), f.size(), L); if (x == doc) same++; else CHECK(!"wrong output accepted"); } catch (const std::exception&) { n_ok++; } }
    // messages: independence from order and loss, unknown ids, damage must not crash
    Prior p(big); Session a(p), b(p); std::vector<Bytes> m, y; for (int i = 0; i < 60; i++) { size_t s = rnd(u32(big.size() - 300)); m.push_back(Bytes(big.begin() + s, big.begin() + s + rnd(300))); y.push_back(a.encode(m.back())); }
    for (int i = 59; i >= 0; i -= 1 + int(rnd(3))) CHECK(b.decode(y[size_t(i)]) == m[size_t(i)]); CHECK(a.encode(m[7]) == y[7]); CHECK(b.decode(a.encode({})) == Bytes{});
    { Bytes t = a.encode(Bytes(big.begin(), big.begin() + 200)); CHECK(t[0] == 3); t[1] ^= 1; CHECK(rejects([&] { b.decode(t); })); } for (int i = 0; i < rounds / 10; i++) { Bytes t = y[rnd(60)]; for (auto& q : t) if (rnd(6) == 0) q = u8(rnd(256)); try { b.decode(t); } catch (const std::exception&) {} n_ok++; }
    // state cache: a loaded state must code exactly like the trained one; short or out-of-range states are refused
    { const Bytes& t = builtin_b1(); Model a(t.size() + BMAX + 8, 17, 0, 1); model_train(a, t.data(), t.size()); std::vector<u8> s = state_save(a);
      Model b(t.size() + BMAX + 8, 17, 0, 1); CHECK(state_load(b, s.data(), s.size())); Model a2(a), b2(b); CHECK(encode_with(a2, doc.data(), doc.size()) == encode_with(b2, doc.data(), doc.size()));
      Model c(t.size() + BMAX + 8, 17, 0, 1); CHECK(!state_load(c, s.data(), s.size() - 1)); Model e(t.size() + 8, 17, 0, 1); CHECK(!state_load(e, s.data(), s.size()));
      for (int k = 0; k < 6; k++) { Model q(b); if (k == 0) q.sl[3] = u32(q.table.size()); if (k == 1) q.mptr = u32(q.hist.size()); if (k == 2) q.mbit = 2; if (k == 3) q.mt[7] = q.pos + 1; if (k == 4) q.field = 256; if (k == 5) q.a1.idx = u32(q.a1.t.size()); CHECK(!q.sane()); } CHECK(b.sane()); }
    // long-range dedup (kind 3): round trip, malformed references, damage
    { Bytes c3; while (c3.size() < 50000) c3.insert(c3.end(), big.begin(), big.begin() + std::min<size_t>(big.size(), 50000 - c3.size()));
      for (auto& q : c3) q ^= u8(rnd(97) == 0); Bytes x3; for (int k = 0; k < 3; k++) { x3.insert(x3.end(), c3.begin(), c3.end()); x3.push_back(u8('A' + k)); }
      Options o; o.part = 65536; Report rp; Bytes y3 = pack(x3, o, &rp); CHECK(rp.kind == 3); CHECK(unpack(y3.data(), y3.size()) == x3); printf("dedup %zu -> %zu\n", x3.size(), y3.size());
      Dedup d = dedup_scan(x3, 65536); CHECK(d.covered > 0); CHECK(dedup_apply(d.lit, d.refs, x3.size()) == x3);
      Bytes lit(100, 'x'); auto refs = [](std::initializer_list<u64> v) { Bytes r; for (u64 q : v) varint(r, q); return r; };
      CHECK(dedup_apply(lit, refs({10, 5, 64}), 164) == Bytes(164, 'x'));
      for (Bytes r : {refs({10, 0, 64}), refs({0, 1, 64}), refs({10, 11, 64}), refs({101, 1, 64}), refs({10, 5, 63}), refs({10, 5, 64}), Bytes{0x80}, refs({10, 5, 1u << 30})})
          CHECK(rejects([&] { dedup_apply(lit, r, r == refs({10, 5, 64}) ? 165 : 164); }));
      for (size_t n = 0; n < y3.size(); n += 97) CHECK(rejects([&] { unpack(y3.data(), n, L); }));
      for (int i = 0; i < rounds / 4; i++) { Bytes f = y3; for (u32 k = 1 + rnd(4); k--;) f[rnd(u32(f.size()))] ^= u8(1 << rnd(8)); fix(f);
          try { Bytes x = unpack(f.data(), f.size(), L); CHECK(x == x3); } catch (const std::exception&) { n_ok++; } } }
    printf("checks %d failed %d (harmless flips %d)\n", n_ok, bad, same); return bad != 0; }
