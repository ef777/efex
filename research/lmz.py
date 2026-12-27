"""LMZ: lossless compression with EKİN-LM 150M as the predictor and rANS as the entropy coder.

    lmz.py c <model.pt> <tokenizer.ekt> <ag.py dir> <ekintok dir> in out
    lmz.py d <model.pt> <tokenizer.ekt> <ag.py dir> <ekintok dir> in out

Encoder and decoder walk exactly the same computation: one token at a time with a KV cache, a fixed thread count,
and a deterministic window restart (when the cache reaches the model's context, the last KEEP tokens are fed again
as one block). Probabilities are quantized to integers summing to 2^24, so the coder itself is exact; losslessness
then depends only on the network producing bit-identical logits on the decoding machine.
File: b'LMZ1' | u32 text bytes | u32 tokens | u32 crc32 | rANS words. Research code, CPU, slow.
"""
import struct, sys, time, zlib
import numpy as np
import torch

SCALE = 24
M = 1 << SCALE
L = 1 << 31
KEEP = 256
THREADS = 4


def quantize(logits):
    """float logits -> integer frequencies, each >= 1, summing to M (deterministic given identical logits)"""
    p = torch.softmax(logits.double(), -1).numpy()
    f = np.floor(p * (M - len(p))).astype(np.int64) + 1
    f[int(np.argmax(f))] += M - int(f.sum())
    return f


class Predictor:
    def __init__(s, model, bos=0):
        s.m, s.T, s.bos = model, model.ayar["T"], bos

    def reset(s):
        s.B = [[] for _ in s.m.b]; s.hist = [s.bos]; s.n = 0
        return s._step(torch.tensor([[s.bos]]))

    @torch.no_grad()
    def _step(s, x):
        l = s.m(x, bellek=s.B)[0]
        s.n += x.shape[1]
        return l

    def push(s, tok):
        """add the coded token and return the logits for the next one"""
        s.hist.append(tok)
        if s.n + 1 > s.T:  # window full: restart from the last KEEP tokens, fed as one block
            s.B = [[] for _ in s.m.b]; s.n = 0
            return s._step(torch.tensor([s.hist[-KEEP:]]))
        return s._step(torch.tensor([[tok]]))


def encode(pred, ids):
    freqs = []; l = pred.reset()
    for t in ids:
        f = quantize(l); c = int(f[:t].sum()); freqs.append((c, int(f[t]))); l = pred.push(t)
    x, out = L, []
    for c, f in reversed(freqs):  # rANS encodes backwards
        xmax = ((L >> SCALE) << 32) * f
        if x >= xmax: out.append(x & 0xFFFFFFFF); x >>= 32
        x = ((x // f) << SCALE) + (x % f) + c
    out += [x & 0xFFFFFFFF, x >> 32]
    return out[::-1], sum(-np.log2(f / M) for _, f in freqs)


def decode(pred, words, n):
    it = iter(words); hi = next(it); lo = next(it); x = hi << 32 | lo  # final encoder state comes first
    ids = []; l = pred.reset()
    for _ in range(n):
        f = quantize(l); cdf = np.cumsum(f); r = x & (M - 1)
        t = int(np.searchsorted(cdf, r, side="right")); c = int(cdf[t] - f[t])
        x = int(f[t]) * (x >> SCALE) + r - c
        if x < L: x = x << 32 | next(it)
        ids.append(t); l = pred.push(t)
    return ids


def main():
    mode, mp, tp, agd, tokd, src, dst = sys.argv[1:8]
    sys.path[:0] = [agd, tokd]
    from ag import yukle
    from ekintok import Tokenizer
    torch.set_num_threads(THREADS); torch.manual_seed(0)
    tok = Tokenizer(tp); model = yukle(mp, "cpu"); pred = Predictor(model)
    data = open(src, "rb").read(); t0 = time.time()
    if mode == "c":
        text = data.decode("utf-8")  # invalid UTF-8 is a fallback case for the container, not handled here
        ids = [int(i) for i in tok.kodla(text)]
        assert tok.coz_bayt(ids) == data
        words, ideal = encode(pred, ids)
        body = struct.pack("<4sIII", b"LMZ1", len(data), len(ids), zlib.crc32(data)) + struct.pack(f">{len(words)}I", *words)
        open(dst, "wb").write(body)
        dt = time.time() - t0
        print(f"{src}: {len(data)} -> {len(body)} bytes, {8 * len(body) / len(data):.3f} bpb (ideal {ideal / len(data):.3f}), "
              f"{len(ids)} tokens, {len(data) / dt:.0f} B/s")
    else:
        magic, n, k, crc = struct.unpack_from("<4sIII", data)
        assert magic == b"LMZ1"
        w = struct.unpack_from(f">{(len(data) - 16) // 4}I", data, 16)
        ids = decode(pred, w, k); out = tok.coz_bayt(ids)
        assert len(out) == n and zlib.crc32(out) == crc, "decode mismatch"
        open(dst, "wb").write(out); print(f"{src}: decoded {n} bytes OK, {n / (time.time() - t0):.0f} B/s")


if __name__ == "__main__":
    main()
