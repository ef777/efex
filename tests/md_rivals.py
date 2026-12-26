import glob,lzma,zstandard as z,brotli,pyppmd
from concurrent.futures import ProcessPoolExecutor as P
def f(p):
    x=open(p,'rb').read()
    return p.replace('\\','/').split('/')[-1],len(x),len(z.ZstdCompressor(level=19).compress(x)),len(brotli.compress(x,quality=11,lgwin=24)),len(lzma.compress(x,preset=9|lzma.PRESET_EXTREME)),len(pyppmd.compress(x,max_order=6,mem_size=256<<20))
if __name__=='__main__':
    fs=sorted(glob.glob('corpus/test/md/*')+glob.glob('corpus/test/mdcat_*')+glob.glob('corpus/test/tr_*')+glob.glob('corpus/test/log_*')+glob.glob('corpus/test/num_*')+glob.glob('corpus/test/sil_*'))
    with P(3) as p, open('results/test_md_rakipler.txt','w') as o:
        for r in p.map(f,fs): print(*r,file=o)
