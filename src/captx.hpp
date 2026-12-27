// EFEX capital transform for text parts: an upper-case letter becomes 0x01 + its lower case, a run of two or more
// upper-case letters becomes 0x02 + the lower-case run, and the bytes 0x01-0x03 are written as 0x03 + byte. Letters are
// ASCII, the Latin-1 block of UTF-8 (C3 80-9E except C3 97) and Turkish Ğ and Ş; İ and ı are left alone, since their case
// pairs depend on the language. A 0x02 run is followed only by the end or an ASCII byte that is not a lower-case letter, so
// the inverse is exact and a decoder can tell from the bytes so far how long the output is (Count). With word_start, only a
// capital at the start of a word (after a byte that is not a letter, digit or UTF-8 byte) is transformed.
#pragma once
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace efex::captx {
using Bytes = std::vector<uint8_t>;
// length of the letter at p (1 or 2 bytes) if it is a mappable upper-case (up) or lower-case (!up) letter, else 0
inline int letter(const uint8_t* p, size_t n, bool up) {
    const uint8_t c = p[0];
    if (c < 0x80) return up ? (c >= 'A' && c <= 'Z') : (c >= 'a' && c <= 'z');
    if (n < 2) return 0;
    const uint8_t d = p[1];
    if (c == 0xC3) return up ? (d >= 0x80 && d <= 0x9E && d != 0x97) * 2 : (d >= 0xA0 && d <= 0xBE && d != 0xB7) * 2;
    if (c == 0xC4 || c == 0xC5) return (d == (up ? 0x9E : 0x9F)) * 2;
    return 0;
}
inline void put_case(Bytes& o, const uint8_t* p, int k, bool to_lower) {
    if (k == 1) { o.push_back(uint8_t(to_lower ? p[0] + 32 : p[0] - 32)); return; }
    o.push_back(p[0]);
    o.push_back(p[0] == 0xC3 ? uint8_t(to_lower ? p[1] + 0x20 : p[1] - 0x20) : uint8_t(to_lower ? p[1] + 1 : p[1] - 1));
}
inline bool word_char(uint8_t c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80; }
inline Bytes forward(const uint8_t* s, size_t n, bool word_start = false) {
    Bytes o; o.reserve(n + n / 16 + 16); size_t i = 0;
    while (i < n) {
        const uint8_t c = s[i];
        if (c >= 1 && c <= 3) { o.push_back(3); o.push_back(c); i++; continue; }
        int k = letter(s + i, n - i, true);
        if (!k || (word_start && i && word_char(s[i - 1]))) { o.push_back(c); i++; continue; }
        size_t j = i, cnt = 0; while (j < n) { const int q = letter(s + j, n - j, true); if (!q) break; j += size_t(q); cnt++; }
        if (cnt >= 2 && (j == n || (s[j] < 0x80 && !letter(s + j, n - j, false)))) {
            o.push_back(2); for (size_t t = i; t < j;) { const int q = letter(s + t, n - t, true); put_case(o, s + t, q, true); t += size_t(q); }
            i = j; continue; }
        o.push_back(1); put_case(o, s + i, k, true); i += size_t(k);
    }
    return o;
}
inline Bytes inverse(const uint8_t* s, size_t n, size_t limit, bool word_start = false) {
    Bytes o; o.reserve(limit); size_t i = 0;
    while (i < n) {
        if (o.size() > limit) throw std::runtime_error("captx: too long");
        const uint8_t c = s[i];
        if (c == 3) { if (i + 1 >= n || s[i + 1] < 1 || s[i + 1] > 3) throw std::runtime_error("captx: escape"); o.push_back(s[i + 1]); i += 2; continue; }
        if (c == 1) { const int k = i + 1 < n ? letter(s + i + 1, n - i - 1, false) : 0; if (!k) throw std::runtime_error("captx: letter");
            put_case(o, s + i + 1, k, false); i += 1 + size_t(k); continue; }
        if (c == 2) { size_t j = i + 1, cnt = 0; while (j < n) { const int q = letter(s + j, n - j, false); if (!q) break; put_case(o, s + j, q, false); j += size_t(q); cnt++; }
            if (cnt < 2 || (j < n && s[j] >= 0x80)) throw std::runtime_error("captx: run"); i = j; continue; }
        if (!word_start && letter(s + i, n - i, true)) throw std::runtime_error("captx: raw capital");
        o.push_back(c); i++;
    }
    if (o.size() != limit) throw std::runtime_error("captx: length");
    return o;
}
// Output length of a transformed stream read one byte at a time; done() when the stream may end here.
struct Count {
    size_t out = 0; int st = 0; uint8_t lead = 0;  // st: 0 plain, 1 after 0x01, 2 lead after 0x01, 3 after 0x03, 4 in a run (complete), 5 lead in a run, 6 after 0x02
    static bool lower2(uint8_t a, uint8_t b) { const uint8_t p[2] = {a, b}; return letter(p, 2, false) == 2; }
    void feed(uint8_t b) {
        switch (st) {
        case 0: if (b == 1) st = 1; else if (b == 2) st = 6; else if (b == 3) st = 3; else out++; return;
        case 3: if (b < 1 || b > 3) throw std::runtime_error("captx: escape"); out++; st = 0; return;
        case 1: if (b >= 'a' && b <= 'z') { out++; st = 0; } else if (b >= 0xC3 && b <= 0xC5) { lead = b; st = 2; } else throw std::runtime_error("captx: letter"); return;
        case 2: if (!lower2(lead, b)) throw std::runtime_error("captx: letter"); out += 2; st = 0; return;
        case 6: case 4: case 5:
            if (st == 5) { if (!lower2(lead, b)) throw std::runtime_error("captx: run"); out += 2; st = 4; runlen++; return; }
            if (b >= 'a' && b <= 'z') { out++; st = 4; runlen++; return; }
            if (b >= 0x80) { if (b < 0xC3 || b > 0xC5) throw std::runtime_error("captx: run"); lead = b; st = 5; return; }
            if (st == 6 || runlen < 2) throw std::runtime_error("captx: run"); st = 0; runlen = 0; feed(b); return;
        }
    }
    size_t runlen = 0;
    bool done(size_t n) const { return out == n && (st == 0 || (st == 4 && runlen >= 2)); }
};
} // namespace efex::captx
