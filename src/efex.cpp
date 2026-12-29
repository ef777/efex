// efex: command line tool for EFX3 files, optionally inside an age v1 encrypted file.
#include "container.hpp"
#include "message.hpp"
#ifdef EFEX_AGE
#include "age.hpp"
#endif
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif
using namespace efex; namespace fs = std::filesystem;
static Bytes load(const std::string& p) { std::error_code ec; if (fs::is_directory(p, ec)) throw Error("cannot read " + p);
    FILE* f = fopen(p.c_str(), "rb"); if (!f) throw Error("cannot read " + p); Bytes b; u8 buf[1 << 16]; const auto sz = fs::file_size(p, ec); if (!ec) b.reserve(size_t(sz));
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) b.insert(b.end(), buf, buf + n); const bool bad = ferror(f); fclose(f); if (bad) throw Error("cannot read " + p); return b; }
static void save(const std::string& p, const Bytes& b, bool force) { // publish only complete files
    if (fs::exists(p) && !force) throw Error("output exists (use -f): " + p); std::string t = p + ".efextmp"; { std::ofstream f(t, std::ios::binary); f.write((const char*)b.data(), std::streamsize(b.size())); f.close(); if (!f) { fs::remove(t); throw Error("write failed"); } } fs::rename(t, p); }
static int usage() { std::cerr <<
    "efex c [-turbo|-synth|-fast|-mid|-full|-solid|-nodedup|-rev1|-exact] [-level N] [-m model.efx] [-s store] [-j N] [-f] [-r age1...] [-R recipients.txt] [-p] in out\n"
    "efex d [-m model.efx] [-s store] [-j N] [-f] [-i identity.txt] [-p] in out\n"
    "efex keygen [-classic] identity.txt  (post-quantum ML-KEM-768 + X25519 key, or X25519 with -classic; prints the public key)\n"
    "efex t file... | efex l file | efex b file...\n"
    "efex version\n"
    "efex s store files...   (add documents to a shared store)\n"
    "efex mc [-m model.efx] [-k K] lines.txt out.efm | efex mx [-m model.efx] in.efm lines.txt\n"
    "  each line is a message; -k K: both ends learn every K messages (adaptive, records name their epoch)\n"
    "-m also takes a zstd dictionary (zstd --train); parts may then use zstd-19 with it (codec 14), also with -fast.\n"
    "-turbo: production profile, one zstd pass on all threads (level 3; -level N for 1..19); with -m dictionary.zdict, 1 MiB parts use it.\n"
    "-synth: fast-mode zero-schema structural transform (CSV/TSV+Wave LPC, logs, binary records; codec 15, combines with -level N and -solid).\n"
    "-mid: six-context model, about twice as fast. -solid: one CMX part up to 16 MiB (default 1 MiB parts decode in parallel).\n"
    "Files over one part: long repeats across parts become references first (-nodedup turns this off).\n"
    "-p reads the passphrase from EFEX_PASSPHRASE or asks on the terminal. Encrypted output is a standard age v1 file.\n"; return 2; }
static std::string ask_passphrase(const char* prompt) {
    if (const char* e = getenv("EFEX_PASSPHRASE")) return e;
    std::string s; std::cerr << prompt << std::flush;
#ifdef _WIN32
    for (int ch; (ch = _getch()) != '\r' && ch != '\n';) { if (ch == 3) throw Error("cancelled"); if (ch == 8) { if (!s.empty()) s.pop_back(); } else s += char(ch); }
#else
    termios old{}; const bool tty = tcgetattr(STDIN_FILENO, &old) == 0; if (tty) { termios t = old; t.c_lflag &= ~tcflag_t(ECHO); tcsetattr(STDIN_FILENO, TCSANOW, &t); }
    std::getline(std::cin, s); if (tty) tcsetattr(STDIN_FILENO, TCSANOW, &old);
#endif
    std::cerr << "\n"; if (s.empty()) throw Error("empty passphrase"); return s; }
static std::vector<std::string> key_lines(const std::string& p) { std::vector<std::string> o; std::string t; std::ifstream f(p); if (!f) throw Error("cannot read " + p);
    while (std::getline(f, t)) { while (!t.empty() && (t.back() == '\r' || t.back() == ' ')) t.pop_back(); if (!t.empty() && t[0] != '#') o.push_back(t); } return o; }

constexpr const char* EFEX_VERSION = "3.7";
int main(int c, char** v) { try {
    if (c == 2 && (std::string(v[1]) == "version" || std::string(v[1]) == "--version")) { std::cout << "efex " << EFEX_VERSION << "\n"; return 0; }
    if (c < 3) return usage(); std::string cmd = v[1]; Options o; Limits L; bool force = false, pass = false, classic = false; size_t kk = 0; Bytes prior, zdict; std::vector<std::string> a, rec, ids; std::unique_ptr<Store> store;
    for (int i = 2; i < c; i++) { std::string s = v[i]; const bool more = i + 1 < c;
        if (s == "-fast") o.archive = false; else if (s == "-turbo") { o.archive = false; if (!o.turbo) o.turbo = 3; } else if (s == "-synth") { o.synth = true; o.archive = false; if (!o.turbo) o.turbo = 3; } else if (s == "-level" && more) o.turbo = std::clamp(atoi(v[++i]), 1, 19), o.archive = false; else if (s == "-mid") o.mid = true; else if (s == "-solid") o.part = PART2; else if (s == "-nodedup") o.dedup = false; else if (s == "-part" && more) o.part = size_t(std::clamp(atoi(v[++i]), 64, 16384)) * 1024 / GRID * GRID; else if (s == "-full") o.full = true; else if (s == "-rev1") o.rev = 1, o.exact = true; else if (s == "-exact") o.exact = true; else if (s == "-f") force = true;
        else if (s == "-m" && more) { Bytes f = load(v[++i]); if (is_zdict(f)) { if (f.size() > PRIOR_MAX) throw Error("dictionary size"); zdict = std::move(f); o.zdict = L.zdict = &zdict; }
            else { prior = unpack_model(f); if (prior.empty() || prior.size() > PRIOR_MAX) throw Error("model size"); o.prior = L.prior = &prior; } }
        else if (s == "-s" && more) { store = std::make_unique<Store>(v[++i]); o.store = L.store = store.get(); }
        else if (s == "-j" && more) o.threads = L.threads = unsigned(std::max(1, atoi(v[++i])));
        else if (s == "-r" && more) rec.push_back(v[++i]); else if (s == "-R" && more) { for (auto& k : key_lines(v[++i])) rec.push_back(k); }
        else if (s == "-i" && more) { for (auto& k : key_lines(v[++i])) ids.push_back(k); } else if (s == "-p") pass = true; else if (s == "-classic") classic = true; else if (s == "-k" && more) kk = size_t(std::clamp(atoi(v[++i]), 1, 1000000)); else a.push_back(s); }
    auto now = [] { return std::chrono::steady_clock::now(); }; auto sec = [](auto d) { return std::chrono::duration<double>(d).count(); };
#ifdef EFEX_AGE
    auto seal = [&](const Bytes& y) { if (rec.empty() && !pass) return y; std::vector<age::Recipient> to; for (auto& r : rec) to.push_back(age::parse_recipient(r));
        std::string p; if (pass) { if (!rec.empty()) throw Error("use -p or -r, not both"); p = ask_passphrase("Parola: "); if (!getenv("EFEX_PASSPHRASE") && ask_passphrase("Parola (tekrar): ") != p) throw Error("passphrases differ"); }
        return age::encrypt(y, to, pass ? &p : nullptr); };
    auto unseal = [&](const Bytes& y) { if (!age::is_age(y)) return y; std::vector<age::X25519> k; for (auto& s : ids) k.push_back(age::parse_identity(s)); std::string p; if (pass) p = ask_passphrase("Parola: ");
        if (k.empty() && !pass) throw Error("encrypted file: give -i identity.txt or -p"); return age::decrypt(y, k, pass ? &p : nullptr); };
    if (cmd == "keygen" && a.size() == 1) { auto k = age::keygen(!classic); std::string pub = age::public_string(k);
        Bytes t; std::string s = std::string("# efex/age ") + (classic ? "X25519" : "post-quantum (ML-KEM-768 + X25519)") + " identity\n# public key: " + pub + "\n" + age::secret_string(k) + "\n"; t.assign(s.begin(), s.end()); save(a[0], t, force);
        std::error_code ec; fs::permissions(a[0], fs::perms::owner_read | fs::perms::owner_write, ec); std::cout << pub << "\n"; return 0; }
    if (cmd == "ae" && a.size() == 2) { save(a[1], seal(load(a[0])), force); return 0; }   // plain age encrypt / decrypt, for interop tests
    if (cmd == "ad" && a.size() == 2) { Bytes y = load(a[0]); if (!age::is_age(y)) throw Error("not an age file"); save(a[1], unseal(y), force); return 0; }
#else
    if (!rec.empty() || pass || !ids.empty()) throw Error("this build has no encryption (build with libsodium)");
    auto seal = [](const Bytes& y) { return y; }; auto unseal = [](const Bytes& y) { if (y.size() > 21 && !memcmp(y.data(), "age-encryption.org/v1", 21)) throw Error("encrypted file: this build has no encryption"); return y; };
#endif
    // -s folder: the shared store (codec 13). c and d add the plain file to it afterwards, so both stores grow alike.
    if (cmd == "s" && a.size() >= 1) { Store st(a[0]); size_t added = 0; for (size_t i = 1; i < a.size(); i++) added += st.add(load(a[i])); std::cout << added << " added, " << st.docs.size() << " documents in " << a[0] << "\n"; return 0; }
    if (cmd == "c" && a.size() == 2) { Bytes x = load(a[0]); Report r; Bytes y = pack(x, o, &r); if (unpack(y.data(), y.size(), L) != x) throw Error("self check failed"); Bytes z = seal(y); save(a[1], z, force);
        if (store) store->add(x);
        std::cout << x.size() << " -> " << z.size() << " kind " << r.kind << " codecs " << r.codecs << (z.size() != y.size() ? " (age)" : "") << "\n"; return 0; }
    if (cmd == "d" && a.size() == 2) { Bytes y = unseal(load(a[0])); Bytes x = unpack(y.data(), y.size(), L); save(a[1], x, force); if (store) store->add(x); return 0; }
    if (cmd == "t") { for (auto& f : a) { Bytes y = unseal(load(f)); std::cout << f << " OK " << unpack(y.data(), y.size(), L).size() << "\n"; } return 0; }
    if (cmd == "l" && a.size() == 1) { Bytes y = unseal(load(a[0])); Parsed p = parse(y.data(), y.size(), L); std::cout << "rev " << p.rev << " kind " << p.kind << " raw " << p.raw << "\n"; for (auto& r : p.rows) std::cout << r.off << " " << r.poff << " codec " << int(r.codec) << "\n"; return 0; }
    if ((cmd == "mc" || cmd == "mx") && a.size() == 2) { // message mode: every line is one record
        // file: "EFXM" 1, records of fixed-model messages (mode 3, read only); or "EFXM" 2 model_id:u16le K, channel records,
        // where both ends learn every K messages in file order (K = 0: never). Each record is a varint length and the record.
        // Without -m, mc uses the built-in B2 (since 3.3); mx picks B2 or B1 by the model id of a version 2 file, and B1 for version 1.
        Bytes x = load(a[0]), out;
        auto put = [&](size_t n) { while (n >= 128) { out.push_back(u8(n | 128)); n >>= 7; } out.push_back(u8(n)); };
        auto varint = [](const Bytes& b, size_t& i) { size_t n = 0; for (int k = 0;; k++) { if (k == 4 || i == b.size()) throw Error("message file: length"); u8 c = b[i++]; n |= size_t(c & 127) << (7 * k); if (c < 128) return n; } };
        std::unique_ptr<Prior> pr; std::unique_ptr<Session> ss; std::unique_ptr<Channel> ch; std::vector<Bytes> recent;
        auto open_model = [&](int ver, const Bytes& text) { if (ver == 2) ch = std::make_unique<Channel>(text); else { pr = std::make_unique<Prior>(text); ss = std::make_unique<Session>(*pr); } };
        auto enc = [&](const Bytes& m) { return ch ? ch->encode(m) : ss->encode(m); }; auto dec = [&](const Bytes& r) { return ch ? ch->decode(r) : ss->decode(r); };
        auto after = [&](const Bytes& m, size_t k) { if (!ch || !k) return; recent.push_back(m); if (recent.size() == k) { ch->learn(recent); recent.clear(); } };
        if (cmd == "mc") { open_model(2, prior.empty() ? builtin_b2() : prior); out = {'E', 'F', 'X', 'M', 2, u8(ch->id), u8(ch->id >> 8)}; put(kk); size_t msgs = 0, i = 0;
            while (i < x.size()) { size_t j = i; while (j < x.size() && x[j] != '\n') j++; Bytes m(x.begin() + long(i), x.begin() + long(j)), y = enc(m);
                if (dec(y) != m) throw Error("self check failed"); put(y.size()); out.insert(out.end(), y.begin(), y.end()); after(m, kk); msgs++; i = j + 1; }
            if (!x.empty() && x.back() != '\n') out.push_back(0); // marks a last line without a line end
            save(a[1], seal(out), force); std::cout << msgs << " messages, " << x.size() << " -> " << out.size() << " bytes" << (kk ? ", learning every " + std::to_string(kk) + " messages" : std::string()) << "\n"; return 0; }
        x = unseal(x); if (x.size() < 5 || memcmp(x.data(), "EFXM", 4) || (x[4] != 1 && x[4] != 2)) throw Error("not an EFEX message file");
        const bool b2 = x[4] == 2 && x.size() >= 7 && u16(x[5] | x[6] << 8) == u16(B2_CRC);
        size_t i = 5, k = 0; open_model(x[4], !prior.empty() ? prior : b2 ? builtin_b2() : builtin_b1()); if (x[4] == 2) { if (x.size() < 8 || u16(x[5] | x[6] << 8) != ch->id) throw Error("message file: made with another model"); i = 7; k = varint(x, i); if (k > 1000000) throw Error("message file: interval"); } bool noeol = false;
        while (i < x.size()) { if (i + 1 == x.size() && x[i] == 0) { noeol = true; break; }
            const size_t n = varint(x, i); if (!n || n > x.size() - i) throw Error("message file: truncated"); Bytes m = dec(Bytes(x.begin() + long(i), x.begin() + long(i + n))); i += n;
            out.insert(out.end(), m.begin(), m.end()); out.push_back('\n'); after(m, k); }
        if (noeol && !out.empty()) out.pop_back(); save(a[1], out, force); return 0; }
    if (cmd == "b") { for (auto& f : a) { Bytes x = load(f); Report r; auto t0 = now(); Bytes y = pack(x, o, &r); auto t1 = now(); bool ok = unpack(y.data(), y.size(), L) == x; auto t2 = now();
        printf("%s %zu %zu %s %.6f %.6f %zu %s\n", f.substr(f.find_last_of("/\\") + 1).c_str(), x.size(), y.size(), r.kind >= 2 ? r.codecs.c_str() : r.kind ? "Z" : "R", sec(t1 - t0), sec(t2 - t1), r.tried, ok ? "ok" : "FAIL"); fflush(stdout); if (!ok) return 1; } return 0; }
    return usage(); } catch (const std::exception& e) { std::cerr << "efex: " << e.what() << "\n"; return 1; } }
