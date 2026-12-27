// Shim: zlib-compatible crc32 (reflected 0xEDB88320), the only zlib call s2.cpp uses.
#pragma once
#include <cstddef>
inline unsigned long crc32(unsigned long c, const unsigned char* p, unsigned n) {
    static unsigned long t[256]; static bool init = false;
    if (!init) { for (unsigned i = 0; i < 256; i++) { unsigned long k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320ul ^ (k >> 1) : k >> 1; t[i] = k; } init = true; }
    if (!p) return 0;
    c ^= 0xFFFFFFFFul; for (unsigned i = 0; i < n; i++) c = t[(c ^ p[i]) & 255] ^ (c >> 8); return c ^ 0xFFFFFFFFul; }
