#include "../src/container.hpp"
#include <cstdio>
int main(int, char** v) { const auto& b = efex::builtin_b2(); FILE* f = fopen(v[1], "wb"); fwrite(b.data(), 1, b.size(), f); fclose(f); printf("%zu\n", b.size()); }
