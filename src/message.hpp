// Independent short messages (section 9.2, mode 3): every record starts from the same immutable primed model.
// Record: 03 | model_id:u16le | raw_len varint | payload. Falls back to 00 | raw bytes when that is not longer.
#pragma once
#include "container.hpp"
namespace efex {
constexpr size_t MSG_MAX = 65536;
struct Prior { std::unique_ptr<Model> base; u16 id = 0;
    explicit Prior(const Bytes& text) { if (text.size() < 16 || text.size() > (4u << 20)) throw Error("prior: size"); id = u16(crc32(text));
        base = std::make_unique<Model>(text.size() + MSG_MAX, Model::pick_bits(text.size())); model_train(*base, text.data(), text.size()); } };
struct Session { const Prior& pr; Model work; explicit Session(const Prior& p) : pr(p), work(*p.base) {}
    Bytes encode(const Bytes& x) { Bytes raw{0}; raw.insert(raw.end(), x.begin(), x.end()); if (x.empty() || x.size() > MSG_MAX) return raw;
        work = *pr.base; Bytes o{3, u8(pr.id), u8(pr.id >> 8)}; size_t n = x.size(); while (n >= 128) { o.push_back(u8(n | 128)); n >>= 7; } o.push_back(u8(n));
        Bytes y = encode_with(work, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); return o.size() < raw.size() ? o : raw; }
    Bytes decode(const Bytes& r) { if (r.empty()) throw Error("message: empty"); if (r[0] == 0) return Bytes(r.begin() + 1, r.end()); if (r[0] != 3) throw Error("message: mode");
        if (r.size() < 5) throw Error("message: short"); if (u16(r[1] | r[2] << 8) != pr.id) throw Error("message: unknown model"); size_t n = 0, i = 3; for (int k = 0;; k++) { if (k == 3 || i == r.size()) throw Error("message: length"); u8 c = r[i++]; n |= size_t(c & 127) << (7 * k); if (c < 128) break; }
        if (!n || n > MSG_MAX) throw Error("message: length"); work = *pr.base; return decode_with(work, r.data() + i, r.size() - i, n); } };
} // namespace efex
