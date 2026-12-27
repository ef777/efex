// age v1 file encryption (https://age-encryption.org/v1) on libsodium primitives.
// X25519 and post-quantum mlkem768x25519 (X-Wing, via HPKE) recipients and scrypt passphrases. No armor. The format is interoperable with the reference age tool;
// nothing here is a new cryptographic design.
#pragma once
#include <sodium.h>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace efex::age {
using Bytes = std::vector<uint8_t>;
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
struct NoMatch : Error { using Error::Error; };
struct HeaderError : Error { using Error::Error; };
struct PayloadError : Error { using Error::Error; };
constexpr size_t CHUNK = 65536, TAG = 16;
inline int max_work_factor = 20; // 2^20 * 1 KiB = 1 GiB of scrypt memory when decrypting

inline void init() { if (sodium_init() < 0) throw Error("libsodium init failed"); }

// ---------- base64, standard alphabet, no padding, canonical only ----------
inline std::string b64(const uint8_t* p, size_t n) {
    static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string s;
    for (size_t i = 0; i < n; i += 3) { uint32_t v = uint32_t(p[i]) << 16 | (i + 1 < n ? uint32_t(p[i + 1]) << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        s += A[v >> 18]; s += A[v >> 12 & 63]; if (i + 1 < n) s += A[v >> 6 & 63]; if (i + 2 < n) s += A[v & 63]; }
    return s; }
inline Bytes unb64(const std::string& s) {
    if (s.size() % 4 == 1) throw HeaderError("base64 length"); Bytes o; uint32_t acc = 0; int bits = 0;
    for (char c : s) { int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (v < 0) throw HeaderError("base64 character"); acc = acc << 6 | uint32_t(v); bits += 6; if (bits >= 8) { bits -= 8; o.push_back(uint8_t(acc >> bits)); } }
    if (acc & ((1u << bits) - 1)) throw HeaderError("non-canonical base64"); return o; }

// ---------- bech32 (BIP 173) for age1... and AGE-SECRET-KEY-1... ----------
inline uint32_t polymod(const std::vector<uint8_t>& v) { static const uint32_t G[] = {0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3}; uint32_t c = 1;
    for (uint8_t x : v) { uint8_t b = uint8_t(c >> 25); c = (c & 0x1ffffff) << 5 ^ x; for (int i = 0; i < 5; i++) if (b >> i & 1) c ^= G[i]; } return c; }
inline std::vector<uint8_t> expand(const std::string& h) { std::vector<uint8_t> v; for (char c : h) v.push_back(uint8_t(c) >> 5); v.push_back(0); for (char c : h) v.push_back(uint8_t(c) & 31); return v; }
inline const char* CS = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
inline std::string bech32(const std::string& hrp, const uint8_t* d, size_t n, bool upper) {
    std::vector<uint8_t> v; uint32_t acc = 0; int bits = 0; for (size_t i = 0; i < n; i++) { acc = acc << 8 | d[i]; bits += 8; while (bits >= 5) { bits -= 5; v.push_back(uint8_t(acc >> bits & 31)); } } if (bits) v.push_back(uint8_t(acc << (5 - bits) & 31));
    auto e = expand(hrp); e.insert(e.end(), v.begin(), v.end()); e.insert(e.end(), 6, 0); uint32_t m = polymod(e) ^ 1;
    std::string s = hrp + "1"; for (uint8_t x : v) s += CS[x]; for (int i = 0; i < 6; i++) s += CS[m >> (5 * (5 - i)) & 31];
    if (upper) for (auto& c : s) c = char(toupper(c)); return s; }
inline Bytes unbech32(std::string s, const std::string& hrp) {
    bool lo = false, up = false; for (char c : s) { if (c < 33 || c > 126) throw Error("bech32 character"); lo |= c >= 'a' && c <= 'z'; up |= c >= 'A' && c <= 'Z'; }
    if (lo && up) throw Error("bech32 mixed case"); for (auto& c : s) c = char(tolower(c));
    size_t k = s.rfind('1'); if (k == std::string::npos || s.substr(0, k) != hrp || s.size() - k < 7) throw Error("bech32 prefix");
    std::vector<uint8_t> v; for (size_t i = k + 1; i < s.size(); i++) { const char* p = strchr(CS, s[i]); if (!p || !*p) throw Error("bech32 character"); v.push_back(uint8_t(p - CS)); }
    auto e = expand(hrp); e.insert(e.end(), v.begin(), v.end()); if (polymod(e) != 1) throw Error("bech32 checksum"); v.resize(v.size() - 6);
    Bytes o; uint32_t acc = 0; int bits = 0; for (uint8_t x : v) { acc = acc << 5 | x; bits += 5; if (bits >= 8) { bits -= 8; o.push_back(uint8_t(acc >> bits)); } }
    if (bits >= 5 || (acc & ((1u << bits) - 1))) throw Error("bech32 padding"); return o; }

// ---------- primitives ----------
inline Bytes hmac(const Bytes& key, const Bytes& msg) { crypto_auth_hmacsha256_state st; Bytes o(32);
    crypto_auth_hmacsha256_init(&st, key.data(), key.size()); crypto_auth_hmacsha256_update(&st, msg.data(), msg.size()); crypto_auth_hmacsha256_final(&st, o.data()); sodium_memzero(&st, sizeof st); return o; }
inline Bytes hkdf(const Bytes& ikm, const Bytes& salt, const std::string& info) { // 32 bytes of output
    Bytes prk = hmac(salt, ikm), m(info.begin(), info.end()); m.push_back(1); Bytes o = hmac(prk, m); sodium_memzero(prk.data(), prk.size()); return o; }
inline Bytes seal(const Bytes& key, const uint8_t* nonce12, const uint8_t* p, size_t n) { Bytes o(n + TAG); unsigned long long l = 0;
    crypto_aead_chacha20poly1305_ietf_encrypt(o.data(), &l, p, n, nullptr, 0, nullptr, nonce12, key.data()); return o; }
inline bool open(const Bytes& key, const uint8_t* nonce12, const uint8_t* c, size_t n, uint8_t* out) { unsigned long long l = 0;
    return n >= TAG && crypto_aead_chacha20poly1305_ietf_decrypt(out, &l, nullptr, c, n, nullptr, 0, nonce12, key.data()) == 0; }
inline Bytes random(size_t n) { Bytes b(n); randombytes_buf(b.data(), n); return b; }

// ---------- HPKE (RFC 9180) base mode for the mlkem768x25519 recipient: KEM X-Wing (0x647a), HKDF-SHA256, ChaCha20-Poly1305 ----------
inline Bytes cat(std::initializer_list<Bytes> v) { Bytes o; for (auto& b : v) o.insert(o.end(), b.begin(), b.end()); return o; }
inline Bytes str(const std::string& t) { return Bytes(t.begin(), t.end()); }
inline const Bytes& hpke_suite() { static const Bytes s{'H', 'P', 'K', 'E', 0x64, 0x7a, 0x00, 0x01, 0x00, 0x03}; return s; }
inline Bytes labeled_extract(const Bytes& salt, const std::string& label, const Bytes& ikm) { return hmac(salt, cat({str("HPKE-v1"), hpke_suite(), str(label), ikm})); }
inline Bytes labeled_expand(const Bytes& prk, const std::string& label, const Bytes& info, size_t L) { // L <= 32: one HMAC block
    Bytes m = cat({Bytes{uint8_t(L >> 8), uint8_t(L)}, str("HPKE-v1"), hpke_suite(), str(label), info}); m.push_back(1); Bytes o = hmac(prk, m); o.resize(L); return o; }
inline void hpke_key_schedule(const Bytes& shared, const std::string& info, Bytes& key, Bytes& nonce) {
    const Bytes ctx = cat({Bytes{0}, labeled_extract({}, "psk_id_hash", {}), labeled_extract({}, "info_hash", str(info))});
    Bytes secret = labeled_extract(shared, "secret", {}); key = labeled_expand(secret, "key", ctx, 32); nonce = labeled_expand(secret, "base_nonce", ctx, 12); sodium_memzero(secret.data(), secret.size()); }
constexpr const char* PQ_INFO = "age-encryption.org/mlkem768x25519";
static const uint8_t ZERO12[12] = {};

struct Stanza { std::vector<std::string> args; Bytes body; };
inline void write_stanza(std::string& h, const Stanza& s) { h += "->"; for (auto& a : s.args) h += " " + a; h += "\n"; std::string b = b64(s.body.data(), s.body.size());
    for (size_t i = 0; i <= b.size(); i += 64) h += b.substr(i, 64) + "\n"; }

// ---------- identities and recipients ----------
// A key is either X25519 (pq = false, 32-byte public key) or the X-Wing hybrid (pq = true, 32-byte seed, 1216-byte public key).
struct X25519 { Bytes pub, sec; bool pq = false; };
inline X25519 keygen(bool pq = false) { X25519 k{Bytes(pq ? crypto_kem_xwing_PUBLICKEYBYTES : 32), random(32), pq};
    if (!pq) { crypto_scalarmult_base(k.pub.data(), k.sec.data()); return k; }
    Bytes sk(crypto_kem_xwing_SECRETKEYBYTES); crypto_kem_xwing_seed_keypair(k.pub.data(), sk.data(), k.sec.data()); k.sec = sk; return k; }
inline std::string public_string(const X25519& k) { return k.pq ? bech32("age1pq", k.pub.data(), k.pub.size(), false) : bech32("age", k.pub.data(), 32, false); }
inline std::string secret_string(const X25519& k) { return bech32(k.pq ? "age-secret-key-pq-" : "age-secret-key-", k.sec.data(), 32, true); }
struct Recipient { Bytes pub; bool pq = false; };
inline Recipient parse_recipient(const std::string& s) {
    if (s.rfind("age1pq1", 0) == 0) { Bytes p = unbech32(s, "age1pq"); if (p.size() != crypto_kem_xwing_PUBLICKEYBYTES) throw Error("recipient length"); return {p, true}; }
    Bytes p = unbech32(s, "age"); if (p.size() != 32) throw Error("recipient length"); return {p, false}; }
inline X25519 parse_identity(const std::string& s) {
    std::string l = s; for (auto& c : l) c = char(tolower(c));
    if (l.rfind("age-secret-key-pq-1", 0) == 0) { Bytes seed = unbech32(s, "age-secret-key-pq-"); if (seed.size() != 32) throw Error("identity length");
        X25519 k{Bytes(crypto_kem_xwing_PUBLICKEYBYTES), Bytes(crypto_kem_xwing_SECRETKEYBYTES), true}; crypto_kem_xwing_seed_keypair(k.pub.data(), k.sec.data(), seed.data()); sodium_memzero(seed.data(), 32); return k; }
    X25519 k{Bytes(32), unbech32(s, "age-secret-key-")}; if (k.sec.size() != 32) throw Error("identity length"); crypto_scalarmult_base(k.pub.data(), k.sec.data()); return k; }

inline Stanza wrap_x25519(const Bytes& file_key, const Bytes& to) {
    Bytes e = random(32), E(32), shared(32); crypto_scalarmult_base(E.data(), e.data());
    if (crypto_scalarmult(shared.data(), e.data(), to.data()) != 0) throw Error("bad recipient");
    Bytes salt = E; salt.insert(salt.end(), to.begin(), to.end()); Bytes k = hkdf(shared, salt, "age-encryption.org/v1/X25519");
    sodium_memzero(e.data(), 32); return {{"X25519", b64(E.data(), 32)}, seal(k, ZERO12, file_key.data(), file_key.size())}; }
inline Stanza wrap_pq(const Bytes& file_key, const Bytes& to) {
    Bytes ct(crypto_kem_xwing_CIPHERTEXTBYTES), ss(32), key, nonce; if (crypto_kem_xwing_enc(ct.data(), ss.data(), to.data()) != 0) throw Error("X-Wing encapsulation");
    hpke_key_schedule(ss, PQ_INFO, key, nonce); sodium_memzero(ss.data(), 32); Bytes body = seal(key, nonce.data(), file_key.data(), file_key.size()); sodium_memzero(key.data(), 32);
    return {{"mlkem768x25519", b64(ct.data(), ct.size())}, body}; }
inline Stanza wrap_scrypt(const Bytes& file_key, const std::string& pass, int logn) {
    Bytes salt = random(16), s(std::string("age-encryption.org/v1/scrypt").size()); memcpy(s.data(), "age-encryption.org/v1/scrypt", s.size()); s.insert(s.end(), salt.begin(), salt.end());
    Bytes k(32); if (crypto_pwhash_scryptsalsa208sha256_ll((const uint8_t*)pass.data(), pass.size(), s.data(), s.size(), uint64_t(1) << logn, 8, 1, k.data(), 32) != 0) throw Error("scrypt");
    return {{"scrypt", b64(salt.data(), 16), std::to_string(logn)}, seal(k, ZERO12, file_key.data(), file_key.size())}; }

// ---------- header ----------
struct Header { std::vector<Stanza> st; size_t mac_end = 0, end = 0; Bytes mac; };
inline Header parse_header(const Bytes& f) {
    Header h; size_t p = 0;
    auto line = [&](std::string& out) { size_t q = p; while (q < f.size() && f[q] != '\n') { if (q - p > 4096) throw HeaderError("line too long"); q++; } if (q == f.size()) throw HeaderError("unexpected end of header"); out.assign(f.begin() + long(p), f.begin() + long(q)); p = q + 1; };
    std::string l; line(l); if (l != "age-encryption.org/v1") throw HeaderError("unknown version");
    for (;;) {
        size_t start = p; line(l);
        if (l.rfind("---", 0) == 0) { if (l.size() < 4 || l[3] != ' ') throw HeaderError("bad mac line"); h.mac_end = start + 3; h.mac = unb64(l.substr(4)); if (h.mac.size() != 32) throw HeaderError("mac length"); h.end = p; break; }
        if (l.rfind("-> ", 0) != 0) throw HeaderError("bad stanza line");
        Stanza s; size_t i = 3; while (true) { size_t j = l.find(' ', i); std::string a = l.substr(i, j == std::string::npos ? std::string::npos : j - i); if (a.empty()) throw HeaderError("empty argument");
            for (char c : a) if (c < 33 || c > 126) throw HeaderError("argument character"); s.args.push_back(a); if (j == std::string::npos) break; i = j + 1; }
        std::string b; while (true) { line(l); if (l.size() > 64) throw HeaderError("body line too long"); b += l; if (l.size() < 64) break; }
        s.body = unb64(b); h.st.push_back(std::move(s)); if (h.st.size() > 1024) throw HeaderError("too many stanzas");
    }
    if (h.st.empty()) throw HeaderError("no recipients"); return h; }

// ---------- payload ----------
inline Bytes encrypt_payload(const Bytes& file_key, const Bytes& x) {
    Bytes nonce = random(16), out = nonce, key = hkdf(file_key, nonce, "payload"); uint8_t n[12] = {}; uint64_t ctr = 0; size_t i = 0;
    do { const size_t m = std::min(CHUNK, x.size() - i); const bool last = i + m == x.size(); for (int k = 0; k < 8; k++) n[3 + k] = uint8_t(ctr >> (56 - 8 * k)); n[11] = last;
        Bytes c = seal(key, n, x.data() + i, m); out.insert(out.end(), c.begin(), c.end()); i += m; ctr++; } while (i < x.size());
    sodium_memzero(key.data(), key.size()); return out; }
inline Bytes decrypt_payload(const Bytes& file_key, const uint8_t* d, size_t len) {
    if (len < 16) throw PayloadError("missing payload nonce"); Bytes nonce(d, d + 16), key = hkdf(file_key, nonce, "payload"), out; uint8_t n[12] = {}; uint64_t ctr = 0; size_t i = 16;
    if (i == len) throw PayloadError("missing final chunk");
    while (i < len) { const size_t m = std::min(CHUNK + TAG, len - i); const bool last = i + m == len; if (m < TAG) throw PayloadError("short chunk");
        if (last && m == TAG && ctr > 0) throw PayloadError("empty final chunk");
        for (int k = 0; k < 8; k++) n[3 + k] = uint8_t(ctr >> (56 - 8 * k)); n[11] = last; size_t o = out.size(); out.resize(o + m - TAG);
        if (!open(key, n, d + i, m, out.data() + o)) throw PayloadError("payload authentication failed"); i += m; ctr++; }
    sodium_memzero(key.data(), key.size()); return out; }

// ---------- whole files ----------
inline std::string mac_of(const Bytes& file_key, const uint8_t* h, size_t n) { Bytes k = hkdf(file_key, {}, "header"); Bytes m = hmac(k, Bytes(h, h + n)); return b64(m.data(), 32); }
inline Bytes encrypt(const Bytes& x, const std::vector<Recipient>& to, const std::string* pass, int logn = 18) {
    init(); if (to.empty() == !pass) throw Error("give recipients or a passphrase, not both");
    size_t npq = 0; for (auto& r : to) npq += r.pq; if (npq && npq != to.size()) throw Error("post-quantum and X25519 recipients in one file would undo the post-quantum protection");
    Bytes fk = random(16);
    std::string h = "age-encryption.org/v1\n"; if (pass) write_stanza(h, wrap_scrypt(fk, *pass, logn)); for (auto& r : to) write_stanza(h, r.pq ? wrap_pq(fk, r.pub) : wrap_x25519(fk, r.pub));
    h += "---"; h += " " + mac_of(fk, (const uint8_t*)h.data(), h.size()) + "\n"; Bytes out(h.begin(), h.end()), p = encrypt_payload(fk, x); out.insert(out.end(), p.begin(), p.end()); sodium_memzero(fk.data(), 16); return out; }

inline Bytes decrypt(const Bytes& f, const std::vector<X25519>& ids, const std::string* pass) {
    init(); Header h = parse_header(f); Bytes fk;
    bool has_scrypt = false; for (auto& s : h.st) has_scrypt |= !s.args.empty() && s.args[0] == "scrypt";
    for (auto& s : h.st) { // well-formedness of known stanza types is checked even when they are not ours
        if (s.args[0] == "X25519" && (s.args.size() != 2 || s.body.size() != 32 || unb64(s.args[1]).size() != 32)) throw HeaderError("malformed X25519 stanza");
        if (s.args[0] == "mlkem768x25519" && (s.args.size() != 2 || s.body.size() != 32 || unb64(s.args[1]).size() != crypto_kem_xwing_CIPHERTEXTBYTES)) throw HeaderError("malformed mlkem768x25519 stanza");
        if (s.args[0] == "scrypt") { if (s.args.size() != 3 || s.body.size() != 32 || unb64(s.args[1]).size() != 16) throw HeaderError("malformed scrypt stanza");
            const std::string& w = s.args[2]; if (w.empty() || w.size() > 2 || w[0] == '0') throw HeaderError("scrypt work factor"); for (char c : w) if (c < '0' || c > '9') throw HeaderError("scrypt work factor"); } }
    if (has_scrypt && h.st.size() != 1) throw HeaderError("scrypt stanza must be alone");
    if (pass && has_scrypt) { const Stanza& s = h.st[0]; const int logn = std::stoi(s.args[2]); if (logn > max_work_factor) throw HeaderError("scrypt work factor too large");
        Bytes salt = unb64(s.args[1]), m(std::string("age-encryption.org/v1/scrypt").size()); memcpy(m.data(), "age-encryption.org/v1/scrypt", m.size()); m.insert(m.end(), salt.begin(), salt.end());
        Bytes k(32); if (crypto_pwhash_scryptsalsa208sha256_ll((const uint8_t*)pass->data(), pass->size(), m.data(), m.size(), uint64_t(1) << logn, 8, 1, k.data(), 32) != 0) throw Error("scrypt");
        Bytes key(16); if (!open(k, ZERO12, s.body.data(), 32, key.data())) throw NoMatch("incorrect passphrase"); fk = key; }
    for (auto& id : ids) { if (!fk.empty() || !id.pq) continue; for (auto& s : h.st) { if (s.args[0] != "mlkem768x25519") continue;
        Bytes ct = unb64(s.args[1]), ss(32), key, nonce, out(16); if (crypto_kem_xwing_dec(ss.data(), ct.data(), id.sec.data()) != 0) continue;
        hpke_key_schedule(ss, PQ_INFO, key, nonce); sodium_memzero(ss.data(), 32); const bool ok = open(key, nonce.data(), s.body.data(), 32, out.data()); sodium_memzero(key.data(), 32);
        if (ok) { fk = out; break; } } }
    for (auto& id : ids) { if (!fk.empty() || id.pq) continue; for (auto& s : h.st) { if (s.args[0] != "X25519") continue;
        Bytes E = unb64(s.args[1]), shared(32); if (crypto_scalarmult(shared.data(), id.sec.data(), E.data()) != 0) throw HeaderError("low-order X25519 share");
        Bytes salt = E; salt.insert(salt.end(), id.pub.begin(), id.pub.end()); Bytes k = hkdf(shared, salt, "age-encryption.org/v1/X25519"), key(16);
        if (open(k, ZERO12, s.body.data(), 32, key.data())) { fk = key; break; } } }
    if (fk.empty()) throw NoMatch("no identity matched any recipient");
    { Bytes k = hkdf(fk, {}, "header"), m = hmac(k, Bytes(f.begin(), f.begin() + long(h.mac_end))); if (sodium_memcmp(m.data(), h.mac.data(), 32) != 0) throw HeaderError("header MAC mismatch"); }
    Bytes x = decrypt_payload(fk, f.data() + h.end, f.size() - h.end); sodium_memzero(fk.data(), fk.size()); return x; }
inline bool is_age(const Bytes& f) { static const char m[] = "age-encryption.org/v1\n"; return f.size() >= sizeof m - 1 && !memcmp(f.data(), m, sizeof m - 1); }
} // namespace efex::age
