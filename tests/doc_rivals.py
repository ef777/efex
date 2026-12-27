# Rivals on the 170 held-out Turkish documents, without dictionaries: zstd-19, Brotli-11, xz-9e, PPMd o6.
import glob,lzma,zstandard as z,brotli,pyppmd
from concurrent.futures import ProcessPoolExecutor as P
def f(p):
    x=open(p,'rb').read()
    return p.replace('\\','/').split('/')[-1],len(x),len(z.ZstdCompressor(level=19).compress(x)),len(brotli.compress(x,quality=11,lgwin=24)),len(lzma.compress(x,preset=9|lzma.PRESET_EXTREME)),len(pyppmd.compress(x,max_order=6,mem_size=256<<20))
if __name__=='__main__':
    with P(2) as p, open('results/test_belge_rakipler.txt','w',newline='\n') as o:
        for r in p.map(f,sorted(glob.glob('corpus/test/docs/*'))): print(*r,file=o)
