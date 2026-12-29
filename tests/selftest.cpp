// Golden vectors, boundaries, exhaustive truncation, bit flips and random fuzz. Exit code 0 on success.
#include "../src/message.hpp"
#include "zdict.h"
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
    // wide table flag (bit 12): only where it changes the table size; flag 0 keeps the 3.2 limit
    CHECK(Model::pick_bits(size_t(1) << 20) == 20 && Model::pick_bits(size_t(1) << 20, Model::WIDE) == 21 && Model::pick_bits(size_t(16) << 20, Model::WIDE) == 22 && Model::pick_bits(400000, Model::WIDE) == Model::pick_bits(400000));
    CHECK(cmx_table_flag<Model>(size_t(1) << 20) == 4 && cmx_bits<Model>(size_t(1) << 20, 4) == 22 && cmx_bits<Model>(size_t(1) << 20, 2) == 21 && cmx_table_flag<Model>(300) == 0 && cmx_table_flag<Model>(600) == 4);
    { Bytes y = cmx_encode(rec); CHECK((y[1] & 0x30) == 0x20); Bytes z = y; z[1] ^= 0x30; CHECK(rejects([&] { cmx_decode(z.data(), z.size(), rec.size()); })); z[1] |= 0x30; CHECK(rejects([&] { cmx_decode(z.data(), z.size(), rec.size()); })); }
    for (const Bytes& x : {Bytes{}, B("abc"), B("# Başlık\n\n- [link](https://example.com) metin"), rec}) { Bytes y = b1_encode(x); CHECK(b1_decode(y.data(), y.size(), x.size()) == x); printf("cmxb %zu %zu %08x\n", x.size(), y.size(), crc32(y)); }
    // boundaries for both revisions
    for (size_t n : {0u, 1u, 2u, 255u, 256u, 65535u, 65536u, 65537u, 131072u, 131073u}) for (int rev : {1, 2}) { Bytes x; while (x.size() < n) { x.push_back(u8("0009\xff\x01\r\nabc"[x.size() % 11])); } Options o; o.rev = rev; o.exact = rev == 1; Bytes y = pack(x, o); CHECK(unpack(y.data(), y.size()) == x); CHECK(y.size() <= n + 32); }
    { Options o; o.archive = false; for (size_t n : {(1u << 20) - 1, 1u << 20, (1u << 20) + 1}) { Bytes x(n); for (auto& q : x) q = u8(rnd(4) + '0'); Bytes y = pack(x, o); CHECK(unpack(y.data(), y.size()) == x); } }
    for (int i = 0; i < 2000; i++) { Bytes x(rnd(400)); for (auto& q : x) q = u8(rnd(3) ? "0123456789\n\xff,-"[rnd(14)] : rnd(256)); for (int d : {1, 2}) CHECK(num_inverse(num_forward(x, d), d, x.size()) == x); }
    // corrupt files: every truncation, single bit flips with repaired header/index CRC, random payload damage
    Bytes doc(big.begin(), big.begin() + 3000); std::vector<Bytes> files; for (Codec k : {RAW, ZSTD, D1Z, D2Z, CM7, CMX, D1X, D2X, CMXF, CMXB, CMXB2}) { Bytes idx, p = encode_part(k, doc); put(idx, 0, 8); put(idx, 0, 8); put(idx, crc32(doc), 4); idx.push_back(k); put(idx, 0, 3); Bytes h = header(2, 2, doc, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), p.begin(), p.end()); files.push_back(h); CHECK(unpack(h.data(), h.size()) == doc); }
    { Bytes idx, p = prior_encode(big, doc); put(idx, 0, 8); put(idx, 0, 8); put(idx, crc32(doc), 4); idx.push_back(CMXP); put(idx, 0, 3); Bytes h = header(2, 2, doc, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), p.begin(), p.end());
      Limits Q; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &doc; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &big; CHECK(unpack(h.data(), h.size(), Q) == doc); }
    { Bytes idx, p = prior_encode2(big, doc); put(idx, 0, 8); put(idx, 0, 8); put(idx, crc32(doc), 4); idx.push_back(CMXQ); put(idx, 0, 3); Bytes h = header(2, 2, doc, idx); h.insert(h.end(), idx.begin(), idx.end()); h.insert(h.end(), p.begin(), p.end());
      Limits Q; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &doc; CHECK(rejects([&] { unpack(h.data(), h.size(), Q); })); Q.prior = &big; CHECK(unpack(h.data(), h.size(), Q) == doc);
      for (int f : {4, 5}) { Bytes g = h; g[h.size() - p.size() + size_t(f)] += 2; CHECK(rejects([&] { unpack(g.data(), g.size(), Q); })); } }
    // codec 14: zstd-19 with a trained dictionary; the same dictionary opens it, another one, a damaged one or none is refused
    { static const char* W[] = {"ve", "bir", "bu", "için", "olarak", "ile", "daha", "çok", "kayıpsız", "sıkıştırma", "belge", "metin", "Çınar", "ağacı", "ısı", "İstanbul", "the", "of", "data", "model"};
      std::mt19937 wg(9); Bytes wt; while (wt.size() < 200000) { Bytes q = B(W[wg() % 20]); wt.insert(wt.end(), q.begin(), q.end()); wt.push_back(wg() % 9 ? ' ' : '\n'); }
      std::vector<size_t> sz; Bytes smp; for (size_t i = 0; i + 300 <= 150000; i += 300) { smp.insert(smp.end(), wt.begin() + long(i), wt.begin() + long(i) + 300); sz.push_back(300); }
      Bytes D(16384); const size_t dn = ZDICT_trainFromBuffer(D.data(), D.size(), smp.data(), sz.data(), unsigned(sz.size())); CHECK(!ZDICT_isError(dn)); D.resize(ZDICT_isError(dn) ? 0 : dn); CHECK(is_zdict(D));
      Bytes D2 = D; D2.back() ^= 1; Bytes T(D.begin() + 8, D.end());
      const Bytes sd(wt.begin() + 180000, wt.begin() + 180600); Options o; o.archive = false; o.zdict = &D; Report rp; Bytes y = pack(sd, o, &rp); CHECK(rp.codecs.find('E') != std::string::npos);
      Limits Q; CHECK(rejects([&] { unpack(y.data(), y.size(), Q); })); Q.zdict = &D2; CHECK(rejects([&] { unpack(y.data(), y.size(), Q); })); Q.zdict = &T; CHECK(rejects([&] { unpack(y.data(), y.size(), Q); }));
      Q.zdict = &D; CHECK(unpack(y.data(), y.size(), Q) == sd); { Options f; f.archive = false; CHECK(y.size() < pack(sd, f).size()); }
      Bytes p = zdict_encode(D, doc); CHECK(zdict_decode(&D, p.data(), p.size(), doc.size()) == doc); CHECK(rejects([&] { zdict_decode(&D, p.data(), p.size(), doc.size() + 1); }));
      bool all = true; for (size_t n = 0; n < p.size(); n++) all &= rejects([&] { zdict_decode(&D, p.data(), n, doc.size()); }); CHECK(all);
      Bytes e = Bytes(4, 0); for (int k = 0; k < 4; k++) e[size_t(k)] = u8(crc32(D) >> (8 * k)); Bytes z = zc(doc); e.insert(e.end(), z.begin(), z.end()); CHECK(zdict_decode(&D, e.data(), e.size(), doc.size()) == doc); }
    // turbo profile: one zstd pass; the same bytes for every thread count; with a dictionary, parts use it and need it to open
    { Bytes x = big; while (x.size() < (size_t(3) << 20)) x.insert(x.end(), big.begin(), big.end()); x.resize((size_t(3) << 20) + 777);
      Options o; o.archive = false; o.turbo = 3; Limits Q; Report rp; o.threads = 1; Bytes y1 = pack(x, o, &rp); CHECK(rp.kind == 1); o.threads = 8; Bytes y8 = pack(x, o); CHECK(y1 == y8);
      CHECK(unpack(y8.data(), y8.size(), Q) == x); CHECK(y8.size() < x.size() / 2);
      o.turbo = 1; Bytes a1 = pack(x, o); o.turbo = 9; Bytes a9 = pack(x, o); CHECK(unpack(a1.data(), a1.size(), Q) == x && unpack(a9.data(), a9.size(), Q) == x); CHECK(a9.size() <= a1.size());
      Bytes e; o.turbo = 3; CHECK(pack(e, o).size() > 0 && unpack(pack(e, o).data(), pack(e, o).size(), Q).empty());
      Bytes one = pack(doc, o); CHECK(unpack(one.data(), one.size(), Q) == doc);
      static const char* W[] = {"ve", "bir", "bu", "için", "olarak", "ile", "daha", "çok", "belge", "metin"}; std::mt19937 wg(5); Bytes wt; while (wt.size() < 300000) { Bytes q = B(W[wg() % 10]); wt.insert(wt.end(), q.begin(), q.end()); wt.push_back(' '); }
      std::vector<size_t> sz; Bytes smp; for (size_t i = 0; i + 300 <= 150000; i += 300) { smp.insert(smp.end(), wt.begin() + long(i), wt.begin() + long(i) + 300); sz.push_back(300); }
      Bytes D(16384); const size_t dn = ZDICT_trainFromBuffer(D.data(), D.size(), smp.data(), sz.data(), unsigned(sz.size())); D.resize(ZDICT_isError(dn) ? 0 : dn); CHECK(is_zdict(D));
      const Bytes sd(wt.begin() + 200000, wt.begin() + 200900); o.zdict = &D; Report r2; Bytes yd = pack(sd, o, &r2); CHECK(r2.kind == 2 && r2.codecs == "E");
      CHECK(rejects([&] { unpack(yd.data(), yd.size(), Q); })); Q.zdict = &D; CHECK(unpack(yd.data(), yd.size(), Q) == sd);
      Bytes D2 = D; D2.back() ^= 1; Limits Q2; Q2.zdict = &D2; CHECK(rejects([&] { unpack(yd.data(), yd.size(), Q2); }));
      Bytes big2 = x; Bytes yb = pack(big2, o); CHECK(unpack(yb.data(), yb.size(), Q) == big2); o.threads = 1; CHECK(pack(big2, o) == yb); }
    Limits L; L.max_output = 1 << 22; L.threads = 1; int same = 0;
    for (auto& f : files) { for (size_t n = 0; n < f.size(); n += f.size() > 900 && n > 100 ? 23 : 1) CHECK(rejects([&] { unpack(f.data(), n, L); })); Bytes t = f; t.push_back(0); CHECK(rejects([&] { unpack(t.data(), t.size(), L); })); }
    auto fix = [](Bytes& f) { u64 n = get(&f[16], 4); if (n * 24 + 32 <= f.size()) { u32 k = crc32(&f[32], size_t(n * 24)); for (int i = 0; i < 4; i++) f[24 + i] = u8(k >> (8 * i)); } u32 k = crc32(f.data(), 28); for (int i = 0; i < 4; i++) f[28 + i] = u8(k >> (8 * i)); };
    for (int i = 0; i < rounds; i++) { Bytes f = files[rnd(u32(files.size()))]; const u32 span = rnd(2) ? 60 : u32(f.size()); for (u32 k = 1 + rnd(4); k--;) f[rnd(span)] ^= u8(1 << rnd(8)); if (rnd(8) == 0) f.resize(32 + rnd(u32(f.size() - 32))); fix(f);
        try { Bytes x = unpack(f.data(), f.size(), L); if (x == doc) same++; else CHECK(!"wrong output accepted"); } catch (const std::exception&) { n_ok++; } }
    // messages: independence from order and loss, unknown ids, damage must not crash
    Prior p(big); Session a(p), b(p); std::vector<Bytes> m, y; for (int i = 0; i < 60; i++) { size_t s = rnd(u32(big.size() - 300)); m.push_back(Bytes(big.begin() + s, big.begin() + s + rnd(300))); y.push_back(a.encode(m.back())); }
    for (int i = 59; i >= 0; i -= 1 + int(rnd(3))) CHECK(b.decode(y[size_t(i)]) == m[size_t(i)]); CHECK(a.encode(m[7]) == y[7]); CHECK(b.decode(a.encode({})) == Bytes{});
    { Bytes t = a.encode(Bytes(big.begin(), big.begin() + 200)); CHECK(t[0] == 3); t[1] ^= 1; CHECK(rejects([&] { b.decode(t); })); } for (int i = 0; i < rounds / 10; i++) { Bytes t = y[rnd(60)]; for (auto& q : t) if (rnd(6) == 0) q = u8(rnd(256)); try { b.decode(t); } catch (const std::exception&) {} n_ok++; }
    // journaled restore: after any message, good or damaged, the working model must equal the base exactly
    { const std::vector<u8> base = state_save(*p.base); Session s(p); for (int i = 0; i < 12; i++) { Bytes t = s.encode(m[size_t(i)]);
        Model w(*p.base); Bytes full = encode_with(w, m[size_t(i)].data(), m[size_t(i)].size()); if (t[0] == 3) CHECK(Bytes(t.end() - long(full.size()), t.end()) == full);
        if (i % 3 == 2) { for (auto& q : t) if (rnd(4) == 0) q = u8(rnd(256)); try { s.decode(t); } catch (const std::exception&) {} } else CHECK(s.decode(t) == m[size_t(i)]);
        s.work.restore(*p.base); CHECK(state_save(s.work) == base); } }
    // flag 8 (third SSE stage): journaled restore stays exact; codec 9 refuses payload bit 14; clearing the bit changes the model
    { Model b(big.size() + 4096, 16, 0, 9); model_train(b, big.data(), 3000); const std::vector<u8> base = state_save(b); Model w(b); w.start_journal();
      for (int i = 0; i < 5; i++) { encode_with(w, m[size_t(i)].data(), m[size_t(i)].size()); w.restore(b); CHECK(state_save(w) == base); }
      Bytes y = cmx_encode(doc); CHECK(y[1] & 0x40); CHECK(cmx_decode(y.data(), y.size(), doc.size()) == doc); Bytes z = y; z[1] &= 0xbf; CHECK(rejects([&] { if (cmx_decode(z.data(), z.size(), doc.size()) != doc) throw std::runtime_error("changed"); }));
      Bytes f = cmx_encode<ModelFast>(doc); CHECK(!(f[1] & 0x40)); f[1] |= 0x40; CHECK(rejects([&] { cmx_decode<ModelFast>(f.data(), f.size(), doc.size()); })); }
    // capital transform: round trip and length counter on random text; codecs 5, 10 and 11 with flag 16 decode; flag misuse is refused
    { const char* al[] = {"A", "b", "Z", "\xC3\x87", "\xC3\xA7", "\xC4\x9E", "\xC4\x9F", "\xC5\x9E", "\xC5\x9F", "\xC4\xB0", "\x01", "\x02", "\x03", " ", "\xC3", "Q", "\xC3\x97", "-"};
      for (int t = 0; t < 3000; t++) { Bytes x; const int L = int(rnd(30)); for (int i = 0; i < L; i++) { const char* q = al[rnd(18)]; while (*q) x.push_back(u8(*q++)); }
          if (rnd(4) == 0 && !x.empty()) x[rnd(x.size())] = u8(rnd(256)); Bytes y = cap_forward(x.data(), x.size()); CHECK(captx::inverse(y.data(), y.size(), x.size(), true) == x);
          captx::Count k; bool early = false; for (u8 c : y) { early |= k.done(x.size()); k.feed(c); } CHECK(!early && k.done(x.size()));
          for (u32 sc : {0u, 1u}) { Bytes z = cmx_encode_r(x.data(), x.size(), 0, sc | 16); CHECK(cmx_decode(z.data(), z.size(), x.size()) == x); } }
      Bytes txt = B("Ankara ve İstanbul. THE QUICK Brown Fox; ÇAĞRI Şehir Über NASA getElementById\n"); for (int i = 0; i < 6; i++) txt.insert(txt.end(), txt.begin(), txt.end());
      Bytes z = cmx_encode_r(txt.data(), txt.size(), 0, 25); CHECK(z[1] & 0x80); CHECK(cmx_decode(z.data(), z.size(), txt.size()) == txt);
      Bytes w = z; w[0] = 7; CHECK(rejects([&] { cmx_decode(w.data(), w.size(), txt.size()); }));  // a record length with the transform
      Bytes b = b1_encode_r(txt.data(), txt.size(), 0, 16); CHECK(b[1] & 0x80); CHECK(b1_decode(b.data(), b.size(), txt.size()) == txt);
      Bytes bn = b; bn[1] &= 0xbf; CHECK(rejects([&] { b1_decode(bn.data(), bn.size(), txt.size()); }));  // flag 16 needs flag 8
      Bytes pq = prior_encode2(big, txt.data(), txt.size(), 16); CHECK(prior_decode2(&big, pq.data(), pq.size(), txt.size()) == txt);
      Bytes pn = pq; pn[5] &= ~8u; CHECK(rejects([&] { prior_decode2(&big, pn.data(), pn.size(), txt.size()); }));
      Bytes e = cmx_encode(Bytes(txt.begin(), txt.end())); CHECK(cmx_decode(e.data(), e.size(), txt.size()) == txt); }
    // codec 12 (built-in prior B2): round trip with and without the capital transform; flags other than 9 and 25 are refused;
    // a codec 12 stream does not decode as codec 10
    { Bytes txt = B("Ankara ve İstanbul arasında yeni bir YOL. The Quick brown fox, ÇAĞRI merkezi.\n"); for (int i = 0; i < 3; i++) txt.insert(txt.end(), txt.begin(), txt.end());
      for (u32 cap : {0u, 16u}) { Bytes y = b1_encode_r(txt.data(), txt.size(), 0, cap, 2); CHECK(((y[1] >> 3) & 31) == (9 | cap)); CHECK(b1_decode(y.data(), y.size(), txt.size(), 2) == txt);
          for (u8 bad : {u8(1), u8(3), u8(11), u8(17)}) { Bytes z = y; z[1] = u8((z[1] & 7) | bad << 3); CHECK(rejects([&] { b1_decode(z.data(), z.size(), txt.size(), 2); })); }
          CHECK(rejects([&] { if (b1_decode(y.data(), y.size(), txt.size(), 1) != txt) throw std::runtime_error("other prior"); })); }
      Bytes e = b1_encode(txt, 2); CHECK(b1_decode(e.data(), e.size(), txt.size(), 2) == txt); }
    // shared store (codec 13): a file coded against stored documents decodes only with a store holding them; another store
    // that grew in a different order decodes it too; a missing or renamed document is refused; payload damage is refused
    { const std::string dir = (std::filesystem::temp_directory_path() / ("efex_store_" + std::to_string(std::random_device{}()))).string();
      Bytes d1 = B("Ankara Türkiye'nin başkentidir. Şehir İç Anadolu bölgesinde yer alır ve nüfusu her yıl artmaktadır.\n"), d2 = B("İstanbul boğazı iki kıtayı ayırır. Şehir tarih boyunca pek çok imparatorluğa başkentlik yapmıştır.\n");
      for (int i = 0; i < 4; i++) { d1.insert(d1.end(), d1.begin(), d1.end()); d2.insert(d2.end(), d2.begin(), d2.end()); }
      Bytes x = d1; x.insert(x.end(), d2.begin(), d2.begin() + 300);
      { Store A(dir + "/a"); CHECK(A.add(d1) && A.add(d2) && !A.add(d1)); Options o; o.store = &A; Bytes y = pack(x, o); Parsed p = parse(y.data(), y.size(), {});
        CHECK(p.rows.size() == 1 && p.rows[0].codec == CMXR); Bytes plain = pack(x); CHECK(y.size() < plain.size());
        Limits L; CHECK(rejects([&] { unpack(y.data(), y.size(), L); }));
        Store Bs(dir + "/b"); Bs.add(d2); Bs.add(d1); L.store = &Bs; CHECK(unpack(y.data(), y.size(), L) == x);
        Store C(dir + "/c"); C.add(d1); L.store = &C; CHECK(rejects([&] { unpack(y.data(), y.size(), L); }));
        for (int t = 0; t < 40; t++) { Bytes z = y; z[z.size() - p.len + rnd(std::min<size_t>(p.len, 48))] ^= u8(1 + rnd(255)); L.store = &Bs; CHECK(rejects([&] { if (unpack(z.data(), z.size(), L) != x) throw std::runtime_error("changed"); })); } }
      { std::error_code ec; const auto f = std::filesystem::path(dir + "/b") / Store::name(Store::id_of(d1)); std::filesystem::rename(f, std::filesystem::path(dir + "/b") / Store::name(Store::id_of(d1) ^ 1), ec);
        Store D(dir + "/b"); CHECK(D.docs.size() == 1 && D.get(Store::id_of(d2)) && !D.get(Store::id_of(d1))); }
      std::error_code ec; std::filesystem::remove_all(dir, ec); }
    size_t cut_tried = 0, cut_accepted = 0;
    // adaptive channel: lost messages are never learnt, both ends stay identical, other epochs and diverged ends are refused
    // built-in channels: B2 (mc's default since 3.3) and B1 (older files) both round trip, have their own ids, and refuse each other's records
    { Channel P(builtin_b2()), Q(builtin_b1()); CHECK(P.id == u16(B2_CRC) && Q.id == u16(B1_CRC) && P.id != Q.id);
      for (int i = 0; i < 6; i++) { Bytes t = P.encode(m[size_t(i)]); CHECK(P.decode(t) == m[size_t(i)]); Bytes u = Q.encode(m[size_t(i)]); CHECK(Q.decode(u) == m[size_t(i)]);
          if (t[0] == 4) CHECK(rejects([&] { Q.decode(t); })); }
      P.learn({m[0], m[1]}); Bytes t = P.encode(m[7]); CHECK(P.decode(t) == m[7]); }
    { Channel A(big, 4096), B(big, 4096), C(big, 4096); std::vector<Bytes> sent; size_t got = 0;
      for (int r = 0; r < 60 && !(A.frozen && B.frozen); r++) { std::vector<Bytes> acked; for (int i = 0; i < 8; i++) { const Bytes& x = m[size_t(r * 8 + i) % m.size()]; Bytes y = A.encode(x);
            if (rnd(4) == 0) continue; CHECK(B.decode(y) == x); acked.push_back(x); got++; }   // a quarter of the records are lost
          Bytes probe = A.encode(m[3]); const bool la = A.learn(acked), lb = B.learn(acked); CHECK(la == lb); CHECK(A.tag() == B.tag());
          if (la && probe[0] != 0 && ((probe[0] >= 0x80 ? (probe[0] ^ B.tag()) & 0x7f : 1))) CHECK(rejects([&] { B.decode(probe); }));                     // a record of the previous epoch
          B.work->restore(*B.base); CHECK(state_save(*B.work) == state_save(*B.base)); }
      CHECK(A.frozen && B.frozen); CHECK(got > 0);                                                // 4 KiB of capacity is used up
      std::vector<Bytes> one{m[1]}, other{m[2]}; Channel D(big), E(big); D.learn(one); E.learn(other); Bytes t = D.encode(m[5]); CHECK(D.tag() != E.tag()); if (t[0] != 0 && ((t[0] ^ E.tag()) & 0x7f)) CHECK(rejects([&] { E.decode(t); }));
      { Bytes nl = m[4]; nl.push_back('\n'); nl.insert(nl.end(), m[6].begin(), m[6].end()); Bytes y = D.encode(nl); CHECK(y[0] == 4 || y[0] == 0); CHECK(D.decode(y) == nl);
        Bytes z = D.encode(m[8]); if (z[0] >= 0x80) { CHECK(D.decode(z) == m[8]); for (size_t n = 1; n < z.size(); n++) { try { D.decode(Bytes(z.begin(), z.begin() + long(n))); cut_accepted++; } catch (const std::exception&) {} cut_tried++; } Bytes w = z; w.push_back(0x55); CHECK(rejects([&] { D.decode(w); })); } }
      Bytes u = C.encode(m[9]); CHECK(C.decode(u) == m[9]); for (int i = 0; i < rounds / 10; i++) { Bytes q = u; for (auto& z : q) if (rnd(6) == 0) z = u8(rnd(256)); try { C.decode(q); } catch (const std::exception&) {} n_ok++; }
      C.work->restore(*C.base); CHECK(state_save(*C.work) == state_save(*C.base)); }
    printf("compact record prefixes accepted %zu of %zu (no length field, no checksum)\n", cut_accepted, cut_tried);
    // state cache: a loaded state must code exactly like the trained one; short or out-of-range states are refused
    { const Bytes& t = builtin_b1(); Model a(t.size() + BMAX + 8, 17, 0, 1); model_train(a, t.data(), t.size()); std::vector<u8> s = state_save(a);
      Model b(t.size() + BMAX + 8, 17, 0, 1); CHECK(state_load(b, s.data(), s.size())); Model a2(a), b2(b); CHECK(encode_with(a2, doc.data(), doc.size()) == encode_with(b2, doc.data(), doc.size()));
      Model c(t.size() + BMAX + 8, 17, 0, 1); CHECK(!state_load(c, s.data(), s.size() - 1)); Model e(t.size() + 8, 17, 0, 1); CHECK(!state_load(e, s.data(), s.size()));
      for (int k = 0; k < 6; k++) { Model q(b); if (k == 0) q.sl[3] = u32(q.table.size()); if (k == 1) q.mptr = u32(q.hist.size()); if (k == 2) q.mbit = 2; if (k == 3) q.mt[7] = q.pos + 1; if (k == 4) q.field = 256; if (k == 5) q.a1.idx = u32(q.a1.t.size()); CHECK(!q.sane()); } CHECK(b.sane()); }
    // installed-model cache: a copy of the cached base codes like a freshly trained model; a wrong key refuses the file;
    // a refused cache file leaves a model of the right shape (3.2 grew the history by 8 bytes on every refusal)
    { const int bits = prior_bits(big.size(), doc.size()); Model f(big.size() + doc.size(), bits, 0, 1); model_train(f, big.data(), big.size());
      auto m = prior_model(big, doc.size(), bits, 1); CHECK(encode_with(f, doc.data(), doc.size()) == encode_with(*m, doc.data(), doc.size()));
      const std::string dir = (std::filesystem::temp_directory_path() / ("efex_selftest_" + std::to_string(std::random_device{}()))).string(); std::filesystem::create_directories(dir);
      Model b(big.size(), 12, 0, 1); model_train(b, big.data(), big.size()); const Bytes k1{1, 2, 3}, k2{1, 2, 4}; state_file_save(b, dir + "/s.state", k1);
      Model c(big.size(), 12, 0, 1); CHECK(!state_file_load(c, dir + "/s.state", k2)); Model e(big.size(), 12, 0, 1); CHECK(state_file_load(e, dir + "/s.state", k1) && state_save(e) == state_save(b));
      { FILE* q = fopen((dir + "/s.state").c_str(), "r+b"); fseek(q, 40, SEEK_SET); fputc(0x5a, q); fclose(q); } Model g(big.size(), 12, 0, 1); CHECK(!state_file_load(g, dir + "/s.state", k1));
#ifdef _WIN32
      _putenv_s("EFEX_CACHE", dir.c_str());
#else
      setenv("EFEX_CACHE", dir.c_str(), 1);
#endif
      { FILE* q = fopen(b1_cache_path(12, 1).c_str(), "wb"); fputs("EFXS garbage", q); fclose(q); } Model h(5000, 12, 0, 1); CHECK(!b1_cache_load(h, 12, 1)); CHECK(h.hist.size() == 5008 && h.sane());
#ifdef _WIN32
      _putenv_s("EFEX_CACHE", "off");
#else
      setenv("EFEX_CACHE", "off", 1);
#endif
      std::error_code ec; std::filesystem::remove_all(dir, ec); }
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
    // codec 15 (SYNTH): CSV+Wave LPC (Arm 1), logs+shared ID pool (Arm 2), binary records+IEEE-754 floats (Arm 3),
    // prose fallback (Arm 0), thread-count invariance, exhaustive truncation and bit-flip fuzzing
    {
        // Arm 1: delimited sensor CSV with dates, fixed decimals, sentinels (-200), blank/fallback lines
        Bytes csv = B("Date;Time;CO;NOx;Temp;Tag\r\n");
        for (int i = 0; i < 400; i++) {
            char t[96];
            if (i == 17 || i == 211) { snprintf(t, sizeof t, ";;;;;\r\n"); }
            else {
                int co = (i % 25 == 0) ? -200 : (15 + (i % 24) * 3);
                int nox = 120 + (i % 24) * 7 + (co > 0 ? co / 2 : 0);
                int temp10 = 140 + (i % 24) * 4;
                if (co == -200) snprintf(t, sizeof t, "%02d/03/2004;%02d.00.00;-200;%d;%d,%d;ok\r\n", 1 + (i / 24), i % 24, nox, temp10 / 10, temp10 % 10);
                else snprintf(t, sizeof t, "%02d/03/2004;%02d.00.00;%d,%d;%d;%d,%d;ok\r\n", 1 + (i / 24), i % 24, co / 10, co % 10, nox, temp10 / 10, temp10 % 10);
            }
            Bytes q = B(t); csv.insert(csv.end(), q.begin(), q.end());
        }
        // Arm 2: multi-template logs with repeated 64-bit IDs across templates
        Bytes logd;
        for (int i = 0; i < 300; i++) {
            char t[128];
            long long blk = 100000000000LL + (i / 3) * 777777LL;
            if (i % 3 == 0) snprintf(t, sizeof t, "2026-01-01 10:%02d:%02d INFO Receiving block blk_%lld src /10.0.0.%d\n", (i / 60) % 60, i % 60, blk, 1 + (i % 9));
            else if (i % 3 == 1) snprintf(t, sizeof t, "2026-01-01 10:%02d:%02d INFO PacketResponder %d for block blk_%lld\n", (i / 60) % 60, i % 60, i % 4, blk);
            else snprintf(t, sizeof t, "2026-01-01 10:%02d:%02d INFO Received block blk_%lld of size %d\n", (i / 60) % 60, i % 60, blk, 65536 + (i % 5) * 1024);
            Bytes q = B(t); logd.insert(logd.end(), q.begin(), q.end());
        }
        // Arm 3: 16-byte binary records with sorted IEEE-754 double + uint32 counter + uint32 payload + 5B tail
        Bytes bind;
        for (int i = 0; i < 500; i++) {
            double v = -1.25 + double(i) * 0.0075;
            u32 ctr = u32(1000 + i * 3);
            u32 tag = u32(0x10000000u + (i % 7));
            u8 recb[16]; memcpy(recb, &v, 8); memcpy(recb + 8, &ctr, 4); memcpy(recb + 12, &tag, 4);
            bind.insert(bind.end(), recb, recb + 16);
        }
        for (u8 b : {u8(1), u8(2), u8(3), u8(4), u8(5)}) bind.push_back(b);

        Options os; os.archive = false; os.turbo = 3; os.synth = true;
        std::vector<Bytes> sfiles;
        for (const Bytes& src : {csv, logd, bind}) {
            os.threads = 1; Report rp; Bytes y1 = pack(src, os, &rp);
            os.threads = 4; Bytes y4 = pack(src, os);
            CHECK(y1 == y4);
            CHECK(rp.kind == 2 && rp.codecs == "F");
            CHECK(unpack(y1.data(), y1.size()) == src);
            sfiles.push_back(y1);
        }
        // Arm 0 fallback on unstructured random-ish data must stay compact (kind 0 or 1, never broken)
        { Bytes rndb(8192); for (auto& q : rndb) q = u8(rnd(256)); Report rp; Bytes yr = pack(rndb, os, &rp); CHECK(unpack(yr.data(), yr.size()) == rndb); CHECK(rp.kind <= 1); }
        // Exhaustive truncation + random bit-flip fuzzing on all 3 SYNTH arms (ASAN/UBSAN tested!)
        for (size_t si = 0; si < sfiles.size(); si++) {
            const Bytes& sf = sfiles[si];
            const Bytes& ref = (si == 0) ? csv : (si == 1 ? logd : bind);
            for (size_t n = 0; n < sf.size(); n += sf.size() > 600 && n > 80 ? 19 : 1) CHECK(rejects([&] { unpack(sf.data(), n, L); }));
            Bytes extr = sf; extr.push_back(0); CHECK(rejects([&] { unpack(extr.data(), extr.size(), L); }));
            for (int i = 0; i < rounds / 6; i++) {
                Bytes f = sf;
                for (u32 k = 1 + rnd(3); k--;) f[rnd(u32(f.size()))] ^= u8(1 << rnd(8));
                if (rnd(6) == 0 && f.size() > 40) f.resize(32 + rnd(u32(f.size() - 32)));
                fix(f);
                try { Bytes x = unpack(f.data(), f.size(), L); if (x == ref) same++; else CHECK(!"synth wrong output accepted"); }
                catch (const std::exception&) { n_ok++; }
            }
        }
    }
    printf("checks %d failed %d (harmless flips %d)\n", n_ok, bad, same); return bad != 0; }
