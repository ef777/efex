// efex: command line tool for EFX3 files.
#include "container.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace efex; namespace fs = std::filesystem;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); if (!f || fs::is_directory(p)) throw Error("cannot read " + p); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static void save(const std::string& p, const Bytes& b, bool force) { // publish only complete files
    if (fs::exists(p) && !force) throw Error("output exists (use -f): " + p); std::string t = p + ".efextmp"; { std::ofstream f(t, std::ios::binary); f.write((const char*)b.data(), std::streamsize(b.size())); f.close(); if (!f) { fs::remove(t); throw Error("write failed"); } } fs::rename(t, p); }
static int usage() { std::cerr << "efex c [-fast|-full|-rev1|-exact] [-m model.efx] [-j N] [-f] in out\nefex d [-m model.efx] [-j N] [-f] in out\nefex t file...     (verify)\nefex l file        (list parts)\nefex b file...     (benchmark, no output)\n"; return 2; }
int main(int c, char** v) { try {
    if (c < 3) return usage(); std::string cmd = v[1]; Options o; Limits L; bool force = false; Bytes prior; std::vector<std::string> a;
    for (int i = 2; i < c; i++) { std::string s = v[i]; if (s == "-fast") o.archive = false; else if (s == "-full") o.full = true; else if (s == "-rev1") o.rev = 1, o.exact = true; else if (s == "-exact") o.exact = true; else if (s == "-f") force = true; else if (s == "-m" && i + 1 < c) { // text, or the same text stored as EFX3
            prior = load(v[++i]); if (prior.size() > 4 && !memcmp(prior.data(), "EFX3", 4)) prior = unpack(prior.data(), prior.size()); if (prior.empty() || prior.size() > PRIOR_MAX) throw Error("model size"); o.prior = L.prior = &prior; } else if (s == "-j" && i + 1 < c) o.threads = L.threads = unsigned(std::max(1, atoi(v[++i]))); else a.push_back(s); }
    auto now = [] { return std::chrono::steady_clock::now(); }; auto sec = [](auto d) { return std::chrono::duration<double>(d).count(); };
    if (cmd == "c" && a.size() == 2) { Bytes x = load(a[0]); Report r; Bytes y = pack(x, o, &r); if (unpack(y.data(), y.size(), L) != x) throw Error("self check failed"); save(a[1], y, force); std::cout << x.size() << " -> " << y.size() << " kind " << r.kind << " codecs " << r.codecs << "\n"; return 0; }
    if (cmd == "d" && a.size() == 2) { Bytes y = load(a[0]); save(a[1], unpack(y.data(), y.size(), L), force); return 0; }
    if (cmd == "t") { for (auto& f : a) { Bytes y = load(f); std::cout << f << " OK " << unpack(y.data(), y.size(), L).size() << "\n"; } return 0; }
    if (cmd == "l" && a.size() == 1) { Bytes y = load(a[0]); Parsed p = parse(y.data(), y.size(), L); std::cout << "rev " << p.rev << " kind " << p.kind << " raw " << p.raw << "\n"; for (auto& r : p.rows) std::cout << r.off << " " << r.poff << " codec " << int(r.codec) << "\n"; return 0; }
    if (cmd == "b") { for (auto& f : a) { Bytes x = load(f); Report r; auto t0 = now(); Bytes y = pack(x, o, &r); auto t1 = now(); bool ok = unpack(y.data(), y.size(), L) == x; auto t2 = now();
        printf("%s %zu %zu %s %.3f %.3f %zu %s\n", f.substr(f.find_last_of("/\\") + 1).c_str(), x.size(), y.size(), r.kind == 2 ? r.codecs.c_str() : r.kind ? "Z" : "R", sec(t1 - t0), sec(t2 - t1), r.tried, ok ? "ok" : "FAIL"); fflush(stdout); if (!ok) return 1; } return 0; }
    return usage(); } catch (const std::exception& e) { std::cerr << "efex: " << e.what() << "\n"; return 1; } }
