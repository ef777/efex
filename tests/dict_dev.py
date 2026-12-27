"""Dev only: zstd dictionary size and level for the fast tier on corpus/dev/md, against brotli-11 and PPMd6."""
import glob, time, zstandard as z, brotli, pyppmd
def chunks(x, k, lim): return [x[i:i + k] for i in range(0, min(len(x), lim), k)]
tr_md = open('corpus/train/md_all.md', 'rb').read(); print('egitim md', len(tr_md))
X = [open(f, 'rb').read() for f in sorted(glob.glob('corpus/dev/md/*'))]; N = sum(map(len, X)); print('dev md', len(X), N)
def run(k, f, g):
    Y = [f(x) for x in X]; s = time.perf_counter(); O = [g(y) for y in Y]; t = time.perf_counter() - s; assert O == X; print(f'  {k:28s} {sum(map(len, Y)):9d} {N / t / 1e6:7.1f} MB/s', flush=True)
run('brotli11', lambda x: brotli.compress(x, quality=11), brotli.decompress)
run('ppmd6', lambda x: pyppmd.compress(x, max_order=6, mem_size=16 << 20), lambda y: pyppmd.decompress(y, max_order=6, mem_size=16 << 20))
for kb in (256, 1024, 2048):
    for ck in (1024, 4096):
        try: d = z.train_dictionary(kb << 10, chunks(tr_md, ck, 16 << 20), level=19, threads=2)
        except Exception as e: print('  egitim hatasi', kb, ck, e); continue
        for lv in (19, 22): run(f'zstd{lv} egitim {kb}K ornek{ck}', lambda x, d=d, lv=lv: z.ZstdCompressor(level=lv, dict_data=d).compress(x), lambda y, d=d: z.ZstdDecompressor(dict_data=d).decompress(y))
    raw = z.ZstdCompressionDict(tr_md[-(kb << 10):], dict_type=z.DICT_TYPE_RAWCONTENT)
    run(f'zstd19 ham {kb}K', lambda x: z.ZstdCompressor(level=19, dict_data=raw).compress(x), lambda y: z.ZstdDecompressor(dict_data=raw).decompress(y))
