import sys, time, lzma, zlib, zstandard as z, brotli, pyppmd
def t(f, d, x, r=3):
    y = f(x); best = 1e9
    for _ in range(r):
        s = time.perf_counter(); o = d(y); best = min(best, time.perf_counter() - s)
    assert o == x; return len(y), len(x) / best / 1e6
for p in sys.argv[1:]:
    x = open(p, 'rb').read(); out = [p, str(len(x))]
    C = {'zstd19': (lambda x: z.ZstdCompressor(level=19).compress(x), lambda y: z.ZstdDecompressor().decompress(y)),
         'zstd3': (lambda x: z.ZstdCompressor(level=3).compress(x), lambda y: z.ZstdDecompressor().decompress(y)),
         'brotli11': (lambda x: brotli.compress(x, quality=11), brotli.decompress),
         'xz9e': (lambda x: lzma.compress(x, preset=9 | lzma.PRESET_EXTREME), lzma.decompress),
         'ppmd6': (lambda x: pyppmd.compress(x, max_order=6, mem_size=16 << 20), lambda y: pyppmd.decompress(y, max_order=6, mem_size=16 << 20))}
    for k, (f, d) in C.items():
        s, v = t(f, d, x, 1 if k == 'ppmd6' else 3); out += [k, str(s), f'{v:.3f}']
    print(*out, flush=True)
