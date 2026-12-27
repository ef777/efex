"""Builds tr_sozluk_256k.zdict, the zstd dictionary for codec 14, from corpus/train only: the first 8 MiB of
tr_wikipedia.txt followed by tr_wikisource.txt, cut into 4 KiB samples, trained by zstd (level 19, two threads; the
result was checked to repeat byte for byte). Usage: make_zdict.py out.zdict"""
import sys, zstandard as z
x = open('corpus/train/tr_wikipedia.txt', 'rb').read() + open('corpus/train/tr_wikisource.txt', 'rb').read()
S = [x[i:i + 4096] for i in range(0, min(len(x), 8 << 20), 4096)]
d = z.train_dictionary(256 << 10, S, level=19, threads=2)
open(sys.argv[1], 'wb').write(d.as_bytes()); print(len(S), 'ornek ->', len(d.as_bytes()), 'bayt, id', d.dict_id())
