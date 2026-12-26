import sys,glob,lzma,zstandard as z,brotli
from concurrent.futures import ProcessPoolExecutor as P
prior=open('models/mix_256k.txt','rb').read()
def f(p):
    x=open(p,'rb').read(); q=z.ZstdCompressor(level=19); s=q.compress(x); b=brotli.compress(x,quality=11,lgwin=24); l=lzma.compress(x,preset=9|lzma.PRESET_EXTREME)
    d=z.ZstdCompressor(level=19,dict_data=z.ZstdCompressionDict(prior,dict_type=z.DICT_TYPE_RAWCONTENT)).compress(x)
    assert z.ZstdDecompressor().decompress(s)==x and brotli.decompress(b)==x and lzma.decompress(l)==x
    return p.replace('\\','/').split('/')[-1],len(x),len(s),len(b),len(l),len(d)
if __name__=='__main__':
    with P(3) as p, open('results/test_rakipler.txt','w') as o:
        for r in p.map(f,[q for q in sorted(glob.glob('corpus/test/*_*')+glob.glob('corpus/test/docs/*'))]): print(*r,file=o)
