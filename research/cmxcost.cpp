// cmxcost prior.txt|- file out.bin : CMX (flags 9, table sized for prior + file) trained on the prior text, then the
// probability CMX gives to each actual byte of the file (product of its 8 bit probabilities), written as float64.
#include "../src/cmx.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace efex;
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
int main(int, char** v) { const Bytes pr = std::string(v[1]) == "-" ? Bytes{} : load(v[1]), x = load(v[2]); const size_t n = pr.size() + x.size();
    Model m(n + 8, Model::pick_bits(n, Model::WIDE), 0, 9); model_train(m, pr.data(), pr.size());
    std::vector<double> P(x.size()); double bits = 0;
    for (size_t i = 0; i < x.size(); i++) { double p = 1; for (int k = 7; k >= 0; k--) { const int y = x[i] >> k & 1; const double q = m.pr / 65536.0; p *= y ? q : 1 - q; m.update(y); } P[i] = p; bits -= std::log2(p); }
    FILE* f = fopen(v[3], "wb"); fwrite(P.data(), 8, P.size(), f); fclose(f); printf("%s cmx %.0f bayt\n", v[2], bits / 8); }
