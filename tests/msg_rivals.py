import sys,zstandard as z,brotli
from pathlib import Path
step=int(sys.argv[2]); L=[l.encode() for l in Path(sys.argv[1]).read_text('utf-8').split('\n')[:-1]][::step]
tr=[l.encode() for l in Path('corpus/train/msgs.txt').read_text('utf-8').split('\n')][:20000]
print('n',len(L),'ham',sum(map(len,L)),'ham+kip',sum(len(l)+1 for l in L))
print('brotli-11 + 1 bayt',sum(1+min(len(l),len(brotli.compress(l,mode=brotli.MODE_TEXT))) for l in L))
for kb in(16,64,256):
    d=z.train_dictionary(kb<<10,tr,level=19); d.precompute_compress(level=19)
    raw=z.ZstdCompressionDict(Path(f'models/msg_{kb}k.txt').read_bytes(),dict_type=z.DICT_TYPE_RAWCONTENT)
    for nm,dd in(('egitilmis',d),('ham-icerik',raw)):
        p=z.ZstdCompressionParameters.from_level(19,format=z.FORMAT_ZSTD1_MAGICLESS,write_content_size=False,write_dict_id=False,write_checksum=False,dict_size=kb<<10)
        c=z.ZstdCompressor(compression_params=p,dict_data=dd); print(f'zstd-19 sozluk {kb}K {nm}, magicless + 3 bayt',sum(min(len(l)+1,3+len(c.compress(l))) for l in L))
