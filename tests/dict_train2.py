"""Second look (method changed after the first look: Markdown added to the dictionary samples). Dictionaries from
corpus/train only; held-out files whose 32-byte shingles overlap the training text by more than 5% are reported apart."""
import sys, glob, time, lzma, zstandard as z, brotli, pyppmd
def chunks(x, k=4096, lim=8 << 20): return [x[i:i + k] for i in range(0, min(len(x), lim), k)]
tr_tr = open('corpus/train/tr_wikipedia.txt', 'rb').read() + open('corpus/train/tr_wikisource.txt', 'rb').read(); tr_md = open('corpus/train/md_all.md', 'rb').read()
D = {'tr': z.train_dictionary(256 << 10, chunks(tr_tr), level=19, threads=2), 'md': z.train_dictionary(256 << 10, chunks(tr_md), level=19, threads=2),
     'tr+md': z.train_dictionary(256 << 10, chunks(tr_tr, lim=4 << 20) + chunks(tr_md, lim=4 << 20), level=19, threads=2)}
for k, d in D.items(): open(f'build/dict_{k}.bin', 'wb').write(d.as_bytes())
H = {'docs': set(hash(tr_tr[i:i + 32]) for i in range(len(tr_tr) - 32)), 'md': set(hash(tr_md[i:i + 32]) for i in range(len(tr_md) - 32))}
def ov(x, h): n = hh = 0
for d in sys.argv[1:]:
    key = 'docs' if d.endswith('docs') else 'md'; fs = sorted(glob.glob(d + '/*')); X = [open(f, 'rb').read() for f in fs]
    def olap(x):
        n = sum(1 for i in range(0, len(x) - 32, 16)); h = sum(hash(x[i:i + 32]) in H[key] for i in range(0, len(x) - 32, 16)); return h / max(n, 1)
    clean = [olap(x) <= 0.05 for x in X]
    C = {f'zstd19+{k}': (lambda x, q=q: z.ZstdCompressor(level=19, dict_data=q).compress(x), lambda y, q=q: z.ZstdDecompressor(dict_data=q).decompress(y)) for k, q in D.items()}
    C.update({'zstd19': (lambda x: z.ZstdCompressor(level=19).compress(x), lambda y: z.ZstdDecompressor().decompress(y)),
              'brotli11': (lambda x: brotli.compress(x, quality=11), brotli.decompress),
              'xz9e': (lambda x: lzma.compress(x, preset=9 | lzma.PRESET_EXTREME), lzma.decompress),
              'ppmd6': (lambda x: pyppmd.compress(x, max_order=6, mem_size=16 << 20), lambda y: pyppmd.decompress(y, max_order=6, mem_size=16 << 20))})
    print(d, len(X), 'dosya,', sum(clean), 'temiz;', sum(map(len, X)), 'bayt;', sum(len(x) for x, c in zip(X, clean) if c), 'temiz bayt')
    for k, (f, g) in C.items():
        Y = [f(x) for x in X]; best = 1e9
        for _ in range(1 if k == 'ppmd6' else 3):
            s = time.perf_counter(); O = [g(y) for y in Y]; best = min(best, time.perf_counter() - s)
        assert O == X; print(f'  {k:14s} hepsi {sum(map(len, Y)):9d}  temiz {sum(len(y) for y, c in zip(Y, clean) if c):9d}  {sum(map(len, X)) / best / 1e6:7.1f} MB/s', flush=True)
