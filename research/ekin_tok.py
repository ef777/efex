"""EKİN tokenizer 2 as a lossless pre-transform for CMX. Usage: ekin_tok.py <ekintok2 dir> <size> files...
Token ids are ranked by frequency on corpus/train (Turkish) and written as 1-3 byte prefix codes."""
import sys,collections,time,struct
from pathlib import Path
sys.path.insert(0,sys.argv[1]); from ekintok import Tokenizer
t=Tokenizer(sys.argv[2]); out=Path('build/tok'); out.mkdir(parents=True,exist_ok=True)
tr=Path('corpus/train/tr_wikipedia.txt').read_bytes()[:3<<20].decode('utf-8','ignore')+Path('corpus/train/md_all.md').read_bytes()[:1<<20].decode('utf-8','ignore')
cnt=collections.Counter(int(i) for i in t.kodla(tr)); order=[i for i,_ in cnt.most_common()]; seen=set(order); order+=[i for i in range(t.boy) if i not in seen]
rank={i:r for r,i in enumerate(order)}
def code(ids):
    b=bytearray()
    for i in ids:
        r=rank[int(i)]
        if r<176: b.append(r)
        elif r<16560: r-=176; b+=bytes((176+(r>>8),r&255))
        else: r-=16560; b+=bytes((240+(r>>16),r>>8&255,r&255))
    return bytes(b)
tot=collections.Counter()
for f in sys.argv[3:]:
    x=Path(f).read_bytes(); x=x[:len(x.decode('utf-8','ignore').encode())]  # last whole character; invalid UTF-8 would fall back to plain CMX
    (out/(Path(f).name+'.raw')).write_bytes(x); a=time.perf_counter(); ids=t.kodla(x.decode('utf-8')); b=time.perf_counter()
    assert t.coz_bayt(list(ids))==x, 'kayipsiz degil: '+f
    y=code(ids); (out/(Path(f).name+'.tok')).write_bytes(y)
    print(f'{Path(f).name} bayt {len(x)} parca {len(ids)} kod {len(y)} ({len(y)/len(x):.2f}x)  tokenize {len(x)/1e6/(b-a):.1f} MB/s',flush=True)
