// msgadapt prior.txt lines.txt K... : messages coded independently from a shared base that, every K messages,
// is trained further on all messages acknowledged so far (K = 0: fixed base, the current message mode).
#include "../src/message.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace efex;
static Bytes load(const char* p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) { Bytes t = load(v[1]), all = load(v[2]); std::vector<Bytes> m; Bytes l; for (u8 x : all) if (x == '\n') { m.push_back(l); l.clear(); } else l.push_back(x);
    for (int a = 3; a < c; a++) { const size_t K = size_t(atoi(v[a])); auto t0 = std::chrono::steady_clock::now();
        const int B = getenv("BITS") ? atoi(getenv("BITS")) : Model::pick_bits(t.size() + all.size()); Model base(t.size() + all.size() + MSG_MAX + 16, B, 0, getenv("FLAGS") ? u32(atoi(getenv("FLAGS"))) : 0u); model_train(base, t.data(), t.size()); Model work(base); work.start_journal();
        size_t Z = 0, trained = 0;
        for (size_t i = 0; i < m.size(); i++) {
            if (K && i % K == 0) { for (; trained < i; trained++) { Bytes q = m[trained]; q.push_back('\n'); model_train(base, q.data(), q.size()); } work = base; work.start_journal(); }
            work.restore(base); Bytes y = encode_with(work, m[i].data(), m[i].size()); Z += std::min(y.size() + 3, m[i].size() + 1) + 1; }
        printf("K=%zu toplam %zu bayt, %.2f s\n", K, Z, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); fflush(stdout); } }
