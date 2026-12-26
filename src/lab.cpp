// Tuning tool (dev set only). lab [-t index=value]... files...
#define EFEX_TUNE
#include "cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <atomic>
using namespace efex;
int main(int c, char** v) {
    std::vector<std::string> f; bool rt = false; 
    for (int i = 1; i < c; i++) { std::string s = v[i]; if (s == "-t") { std::string a = v[++i]; auto q = a.find('='); tune.v[stoi(a.substr(0, q))] = (int)strtol(a.c_str() + q + 1, 0, 0); } else if (s == "-r") rt = true; else f.push_back(s); }
    struct R { size_t n, z; double e, d; bool ok; }; std::vector<R> r(f.size()); std::atomic<size_t> nx{0};
    auto work = [&] { for (size_t i; (i = nx++) < f.size();) { std::ifstream s(f[i], std::ios::binary); Bytes x((std::istreambuf_iterator<char>(s)), {});
        auto a = std::chrono::steady_clock::now(); Bytes y = cmx_encode(x); auto b = std::chrono::steady_clock::now(); bool ok = true; double d = 0;
        if (rt) { ok = cmx_decode(y.data(), y.size(), x.size()) == x; d = std::chrono::duration<double>(std::chrono::steady_clock::now() - b).count(); }
        r[i] = {x.size(), y.size(), std::chrono::duration<double>(b - a).count(), d, ok}; } };
    std::vector<std::thread> t; for (int i = 0; i < 4; i++) t.emplace_back(work); for (auto& x : t) x.join();
    size_t N = 0, Z = 0; double g = 0;
    for (size_t i = 0; i < f.size(); i++) { auto& q = r[i]; N += q.n; Z += q.z; g += 8.0 * q.z / q.n; printf("%-18s %8zu %8zu %.4f %s %.2f MB/s\n", f[i].substr(f[i].rfind('/') + 1).c_str(), q.n, q.z, 8.0 * q.z / q.n, q.ok ? "" : "FAIL", q.n / 1e6 / q.e); }
    printf("TOTAL %zu %zu mean-bpc %.4f\n", N, Z, g / f.size());
}
