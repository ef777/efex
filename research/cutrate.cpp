// cutrate prior.txt lines.txt : how often a truncated or bit-flipped compact record still decodes (and to what)
#include "../src/message.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
static Bytes load(const char* p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int, char** v) { Bytes t = load(v[1]), all = load(v[2]); std::vector<Bytes> m; Bytes l; for (u8 x : all) if (x == '\n') { m.push_back(l); l.clear(); } else l.push_back(x);
    Channel ch(t); size_t ct = 0, ca = 0, ft = 0, fa = 0, fs = 0; u32 s = 1;
    for (size_t i = 0; i < m.size() && i < 600; i++) { Bytes z = ch.encode(m[i]); if (z[0] < 0x80) continue;
        for (size_t n = 1; n < z.size(); n++) { ct++; try { ch.decode(Bytes(z.begin(), z.begin() + long(n))); ca++; } catch (const std::exception&) {} }
        for (int k = 0; k < 8; k++) { Bytes q = z; s = s * 1103515245u + 12345u; size_t at = 1 + (s >> 8) % (q.size() - 1); q[at] ^= u8(1 << (s >> 4 & 7)); ft++;
            try { Bytes o = ch.decode(q); fa++; fs += o == m[i]; } catch (const std::exception&) {} } }
    printf("kesik onek: %zu / %zu kabul edildi; tek bit hatasi: %zu / %zu kabul edildi (%zu tanesi yine dogru metin)\n", ca, ct, fa, ft, fs); }
