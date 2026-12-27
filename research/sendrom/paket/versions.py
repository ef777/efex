"""Synthetic references Y. Sender processes the original X; Y never enters Tx."""
from pathlib import Path
import csv, subprocess, sys, random, tempfile, concurrent.futures
import zstandard as z
data=Path(sys.argv[1])
jobs=int(sys.argv[2]) if len(sys.argv)>2 else 1
pairs=[("test_prose.md","prime2.md"),("chunk20k.md","prime_tr.md")]
def make(x,idx):
    r=random.Random(500+idx)
    y=bytearray(x)
    # One byte replaced in each nonempty 16-byte group. No clean 96-byte records.
    for start in range(0,len(y),16):
        k=r.randrange(start,min(start+16,len(y)))
        y[k]^=r.randrange(1,256)
    return bytes(y)
def shifted(y):
    # A mock old version has 8 inserts at boundaries not tied to the protocol's 96-byte grid.
    out=bytearray(y)
    for j in range(8,0,-1):
        i=(len(y)*j)//9
        out[i:i]=b'old!'
    return bytes(out)
def trial(args):
    f,p,s,case,radius,root=args
    x=(data/f).read_bytes()
    y=make(x,s)
    if case.startswith("shift"): y=shifted(y)
    if case=="wrong":y=(data/p).read_bytes()
    path=Path(root)/f"{s}-{case}-{f}"
    path.write_bytes(y)
    cmd=["./s2",str(data/f),str(data/p),"96","4","16",str(s),"12","8","2","1"]
    if case!="none":cmd+=[str(path),str(radius)]
    proc=subprocess.run(cmd,capture_output=True,text=True,check=True)
    a=proc.stdout.strip().split(',')[:26]
    a.extend([case,str(radius)])
    zc=z.ZstdCompressor(level=19)
    a.append(str(len(zc.compress(x))))
    if case!="none":
        d=z.ZstdCompressionDict(y,dict_type=z.DICT_TYPE_RAWCONTENT)
        c=z.ZstdCompressor(level=19,dict_data=d).compress(x)
        assert z.ZstdDecompressor(dict_data=d).decompress(c)==x
        a.append(str(len(c)))
    else:a.append('-')
    return ','.join(a)
print("input,prime,n,block,w,L,seed,start8,step8,mode,learn,blocks,label_bits,forward,back,rounds,left,right,join,exact,retry,bpb,seconds,sha256_ok,equal,per_round,case,radius,zstd19,zstd19_with_Y",flush=True)
with tempfile.TemporaryDirectory() as root, concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
    cases=[(f,p,s,case,radius,root) for f,p in pairs for s in [1,2,3] for case,radius in
           ([("sub",0),("shift0",0),("shift40",40),("none",0),("wrong",40)] if s==1 else [("sub",0),("shift40",40)])]
    for row in pool.map(trial,cases):print(row,flush=True)
