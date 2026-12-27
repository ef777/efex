"""Dev only: Markdown dictionary training choices (sample length, COVER vs fastCOVER, sample budget) against brotli-11."""
import glob, zstandard as z, brotli
tr = open('corpus/train/md_all.md', 'rb').read()
X = [open(f, 'rb').read() for f in sorted(glob.glob('corpus/dev/md/*'))]
print('brotli11', sum(len(brotli.compress(x, quality=11)) for x in X), flush=True)
def ev(name, d): print(f'{name:40s}', sum(len(z.ZstdCompressor(level=19, dict_data=d).compress(x)) for x in X), flush=True)
def ch(k, lim): return [tr[i:i + k] for i in range(0, min(len(tr), lim), k)]
for k in (2048, 16384, 65536):
    ev(f'fastcover 1M parca{k}', z.train_dictionary(1 << 20, ch(k, 9 << 20), level=19, threads=2))
for k in (4096,):
    ev(f'cover k=1024 d=8 1M parca{k}', z.train_dictionary(1 << 20, ch(k, 9 << 20), k=1024, d=8, level=19, threads=2))
    ev(f'cover opt 1M parca{k}', z.train_dictionary(1 << 20, ch(k, 4 << 20), steps=8, level=19, threads=2))
