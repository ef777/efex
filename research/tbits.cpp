// tbits bits... -- files : CMX decode speed and size against the slot-table size (memory-latency check).
#include "../src/cmx.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int c, char** v) { std::vector<int> B; int a = 1; for (; std::string(v[a]) != "--"; a++) B.push_back(atoi(v[a])); a++;
  printf("Slot %zu bayt\n", sizeof(Slot));
  for (; a < c; a++) { const Bytes x = load(v[a]); const size_t n = x.size(); printf("%-24s", std::string(v[a]).substr(std::string(v[a]).rfind('/') + 1).c_str());
    for (int b : B) { Bytes y; { Model m(n + 8, b, 0, 9); y = encode_with(m, x.data(), n); } double t = now(); Bytes z; { Model m(n + 8, b, 0, 9); z = decode_with(m, y.data(), y.size(), n); } const double d = now() - t;
      if (z != x) return 1; printf(" | b%d %3zuMiB %7zu %.2fMB/s", b, (sizeof(Slot) << b) >> 20, y.size(), n / d / 1e6); } printf("\n"); } }
