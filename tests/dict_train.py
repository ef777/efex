"""Trains zstd dictionaries on corpus/train only (Markdown files plus Turkish text cut into 4 KiB samples), then checks
them once on the held-out sets with the same rivals as tests/dict_tier.py."""
import sys, glob, time, lzma, zstandard as z, brotli, pyppmd
S = [open(f, 'rb').read() for f in sorted(glob.glob('corpus/train/md/*'))]
for f in ('corpus/train/tr_wikipedia.txt', 'corpus/train/tr_wikisource.txt'):
    x = open(f, 'rb').read(); S += [x[i:i + 4096] for i in range(0, min(len(x), 8 << 20), 4096)]
print('ornek', len(S), sum(map(len, S)))
DS = {}
for kb in (112, 256):
    d = z.train_dictionary(kb << 10, S, level=19, threads=2); DS[f'zstd19+egitim{kb}K'] = d; open(f'build/dict_{kb}k.bin', 'wb').write(d.as_bytes())
b2 = z.ZstdCompressionDict(open('build/b2_prior.bin', 'rb').read(), dict_type=z.DICT_TYPE_RAWCONTENT)
for d in sys.argv[1:]:
    fs = sorted(glob.glob(d + '/*')); X = [open(f, 'rb').read() for f in fs]; N = sum(map(len, X)); print(d, len(fs), 'dosya', N, 'bayt')
    C = {k: (lambda x, D=D: z.ZstdCompressor(level=19, dict_data=D).compress(x), lambda y, D=D: z.ZstdDecompressor(dict_data=D).decompress(y)) for k, D in DS.items()}
    C['zstd19+B2'] = (lambda x: z.ZstdCompressor(level=19, dict_data=b2).compress(x), lambda y: z.ZstdDecompressor(dict_data=b2).decompress(y))
    C['brotli11'] = (lambda x: brotli.compress(x, quality=11), brotli.decompress)
    for k, (f, g) in C.items():
        Y = [f(x) for x in X]; best = 1e9
        for _ in range(3):
            s = time.perf_counter(); O = [g(y) for y in Y]; best = min(best, time.perf_counter() - s)
        assert O == X; print(f'  {k:18s} {sum(map(len, Y)):9d}  {N / best / 1e6:8.1f} MB/s', flush=True)
