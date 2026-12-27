"""Fast tier check on the held-out small-file sets: zstd-19 with the EFEX built-in prior B2 as a raw-content dictionary,
against plain zstd-19, brotli-11 (built-in dictionary), xz-9e and PPMd6. Sums of compressed sizes; decode MB/s over the set."""
import sys, glob, time, lzma, zstandard as z, brotli, pyppmd
D = z.ZstdCompressionDict(open(sys.argv[1], 'rb').read(), dict_type=z.DICT_TYPE_RAWCONTENT)
for d in sys.argv[2:]:
    fs = sorted(glob.glob(d + '/*')); X = [open(f, 'rb').read() for f in fs]; N = sum(map(len, X))
    C = {'zstd19+B2': (lambda x: z.ZstdCompressor(level=19, dict_data=D).compress(x), lambda y: z.ZstdDecompressor(dict_data=D).decompress(y)),
         'zstd19': (lambda x: z.ZstdCompressor(level=19).compress(x), lambda y: z.ZstdDecompressor().decompress(y)),
         'brotli11': (lambda x: brotli.compress(x, quality=11), brotli.decompress),
         'xz9e': (lambda x: lzma.compress(x, preset=9 | lzma.PRESET_EXTREME), lzma.decompress),
         'ppmd6': (lambda x: pyppmd.compress(x, max_order=6, mem_size=16 << 20), lambda y: pyppmd.decompress(y, max_order=6, mem_size=16 << 20))}
    print(d, len(fs), 'dosya', N, 'bayt')
    for k, (f, g) in C.items():
        Y = [f(x) for x in X]; best = 1e9
        for _ in range(3):
            s = time.perf_counter(); O = [g(y) for y in Y]; best = min(best, time.perf_counter() - s)
        assert O == X; print(f'  {k:10s} {sum(map(len, Y)):9d}  {N / best / 1e6:8.1f} MB/s')
