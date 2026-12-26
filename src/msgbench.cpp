// msgbench prior.txt [-w whole files...] | [-l lines.txt [step]]
#include "message.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
static Bytes load(const char* p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { Prior p(load(v[1])); Session a(p), b(p); std::vector<Bytes> m; std::string k = v[2];
    if (k == "-w") for (int i = 3; i < c; i++) m.push_back(load(v[i])); else { Bytes t = load(v[3]), l; size_t step = c > 4 ? atoi(v[4]) : 1, n = 0; for (u8 x : t) if (x == '\n') { if (n++ % step == 0) m.push_back(l); l.clear(); } else l.push_back(x); }
    size_t N = 0, Z = 0, R = 0; auto t0 = std::chrono::steady_clock::now(); for (auto& x : m) { Bytes y = a.encode(x); if (b.decode(y) != x) { puts("FAIL"); return 1; } N += x.size(); Z += y.size(); R += y[0] == 0; if (k == "-w") printf("%zu %zu\n", x.size(), y.size()); }
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); printf("%s n %zu raw %zu coded %zu rawmode %zu ms/msg(enc+dec) %.2f\n", v[1], m.size(), N, Z, R, s * 1000 / m.size()); }
