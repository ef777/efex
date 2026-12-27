// Independent short messages (section 9.2, mode 3): every record starts from the same immutable primed model.
// Record: 03 | model_id:u16le | raw_len varint | payload. Falls back to 00 | raw bytes when that is not longer.
#pragma once
#include "container.hpp"
namespace efex {
constexpr size_t MSG_MAX = 65536;
struct Prior { std::unique_ptr<Model> base; u16 id = 0;
    explicit Prior(const Bytes& text) { if (text.size() < 16 || text.size() > (4u << 20)) throw Error("prior: size"); id = u16(crc32(text));
        const int bits = Model::pick_bits(text.size()); base = std::make_unique<Model>(text.size() + MSG_MAX, bits);
        // only the fixed built-in texts are cached: their states can never be confused with another prior's
        const bool builtin = &text == &builtin_b1() || &text == &builtin_b2(); const u32 crc = &text == &builtin_b2() ? B2_CRC : B1_CRC;
        if (builtin && b1_cache_load(*base, bits, 0, "m1", crc)) return; model_train(*base, text.data(), text.size()); if (builtin) b1_cache_save(*base, bits, 0, "m1", crc); } };
struct Session { const Prior& pr; Model work; explicit Session(const Prior& p) : pr(p), work(*p.base) { work.start_journal(); }
    Bytes encode(const Bytes& x) { Bytes raw{0}; raw.insert(raw.end(), x.begin(), x.end()); if (x.empty() || x.size() > MSG_MAX) return raw;
        work.restore(*pr.base); Bytes o{3, u8(pr.id), u8(pr.id >> 8)}; size_t n = x.size(); while (n >= 128) { o.push_back(u8(n | 128)); n >>= 7; } o.push_back(u8(n));
        Bytes y = encode_with(work, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); return o.size() < raw.size() ? o : raw; }
    Bytes decode(const Bytes& r) { if (r.empty()) throw Error("message: empty"); if (r[0] == 0) return Bytes(r.begin() + 1, r.end()); if (r[0] != 3) throw Error("message: mode");
        if (r.size() < 5) throw Error("message: short"); if (u16(r[1] | r[2] << 8) != pr.id) throw Error("message: unknown model"); size_t n = 0, i = 3; for (int k = 0;; k++) { if (k == 3 || i == r.size()) throw Error("message: length"); u8 c = r[i++]; n |= size_t(c & 127) << (7 * k); if (c < 128) break; }
        if (!n || n > MSG_MAX) throw Error("message: length"); work.restore(*pr.base); return decode_with(work, r.data() + i, r.size() - i, n); } };

// Adaptive messages (mode 4). Both ends keep an identical Channel. learn() takes messages that both ends hold, in the
// same order (for instance those the receiver acknowledged), and moves the shared model to the next epoch. A lost message
// is simply never learnt, so the two models stay identical. Every record names the epoch by a 16-bit tag of the CRC
// chain over all learnt messages: a record from another epoch, or from a diverged channel, is refused instead of
// decoding to wrong text. Learning stops for good, on both ends alike, once `cap` bytes have been learnt.
// Records, the shortest of:
//   80+t | payload of the message and a closing '\n'   (compact; t = 7 bits of the epoch tag; messages without '\n')
//   04 | model_id:u16le | epoch_tag:u16le | raw_len varint | payload   (any message)
//   00 | raw bytes
// The compact form leaves out the model id, which the two ends agree on once, and its 7-bit tag catches records of other
// epochs only 127 times in 128: to confirm that two ends learnt the same messages, compare chain (returned by learn) in the
// acknowledgements.
constexpr int CH_BITS = 18; constexpr size_t CH_CAP = size_t(1) << 20;
struct Channel { std::unique_ptr<Model> base, work; u16 id = 0; u32 chain = 0; size_t cap, learnt = 0; u64 epoch = 0; bool frozen = false;
    explicit Channel(const Bytes& text, size_t cap_ = CH_CAP) : cap(cap_) {
        if (text.size() < 16 || text.size() > (4u << 20)) throw Error("prior: size"); if (cap > (size_t(64) << 20)) throw Error("channel: capacity");
        id = u16(crc32(text)); chain = crc32(text) ^ 0x4D534734u; base = std::make_unique<Model>(text.size() + cap + MSG_MAX + 8, CH_BITS);
        const bool builtin = (&text == &builtin_b1() || &text == &builtin_b2()) && cap == CH_CAP; // the cached state must have the same shape
        const u32 crc = &text == &builtin_b2() ? B2_CRC : B1_CRC;
        if (!(builtin && b1_cache_load(*base, CH_BITS, 0, "c1", crc))) { model_train(*base, text.data(), text.size()); if (builtin) b1_cache_save(*base, CH_BITS, 0, "c1", crc); }
        work = std::make_unique<Model>(*base); work->start_journal(); }
    u16 tag() const { return u16(chain ^ chain >> 16); }
    // learn: true = next epoch; false = capacity reached, the model stays as it is from now on
    bool learn(const std::vector<Bytes>& msgs) { if (frozen) return false; size_t n = 0; for (auto& m : msgs) n += m.size() + 1;
        if (learnt + n > cap) { frozen = true; return false; }
        Bytes c{u8(chain), u8(chain >> 8), u8(chain >> 16), u8(chain >> 24)};
        for (auto& m : msgs) { Bytes q = m; q.push_back('\n'); model_train(*base, q.data(), q.size()); size_t k = m.size(); while (k >= 128) { c.push_back(u8(k | 128)); k >>= 7; } c.push_back(u8(k)); c.insert(c.end(), m.begin(), m.end()); }
        chain = crc32(c); learnt += n; epoch++; *work = *base; work->start_journal(); return true; }
    Bytes encode(const Bytes& x) { Bytes raw{0}; raw.insert(raw.end(), x.begin(), x.end()); if (x.empty() || x.size() >= MSG_MAX) return raw;
        const u16 t = tag(); Bytes o;
        if (std::find(x.begin(), x.end(), u8('\n')) == x.end()) { Bytes q = x; q.push_back('\n'); work->restore(*base); o = {u8(0x80 | (t & 0x7f))}; Bytes y = encode_with(*work, q.data(), q.size()); o.insert(o.end(), y.begin(), y.end()); }
        else { o = {4, u8(id), u8(id >> 8), u8(t), u8(t >> 8)}; size_t n = x.size(); while (n >= 128) { o.push_back(u8(n | 128)); n >>= 7; } o.push_back(u8(n));
            work->restore(*base); Bytes y = encode_with(*work, x.data(), x.size()); o.insert(o.end(), y.begin(), y.end()); }
        return o.size() < raw.size() ? o : raw; }
    Bytes decode(const Bytes& r) { if (r.empty()) throw Error("message: empty"); if (r[0] == 0) return Bytes(r.begin() + 1, r.end());
        if (r[0] >= 0x80) { if ((r[0] & 0x7f) != (tag() & 0x7f)) throw Error("message: model epoch mismatch"); work->restore(*base); Bytes o; Decoder e(r.data() + 1, r.data() + r.size());
            for (;;) { int c = 0; for (int k = 0; k < 8; k++) { int y = e.bit(u32(work->pr)); work->update(y); c = c << 1 | y; } if (e.over > 4) throw Error("message: truncated");
                if (c == '\n') break; if (o.size() + 1 >= MSG_MAX) throw Error("message: length"); o.push_back(u8(c)); }
            if (o.empty() || !e.canonical(r.size() - 1)) throw Error("message: bad termination"); return o; }
        if (r[0] != 4) throw Error("message: mode");
        if (r.size() < 7) throw Error("message: short"); if (u16(r[1] | r[2] << 8) != id) throw Error("message: unknown model"); if (u16(r[3] | r[4] << 8) != tag()) throw Error("message: model epoch mismatch");
        size_t n = 0, i = 5; for (int k = 0;; k++) { if (k == 3 || i == r.size()) throw Error("message: length"); u8 c = r[i++]; n |= size_t(c & 127) << (7 * k); if (c < 128) break; }
        if (!n || n > MSG_MAX) throw Error("message: length"); work->restore(*base); return decode_with(*work, r.data() + i, r.size() - i, n); } };
} // namespace efex
