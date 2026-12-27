"""Forward simulation: generate state Y first, then an independent update to X."""
import random, subprocess, os, tempfile, sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
def generate(seed,n):
    master=random.Random(seed)
    event=random.Random(seed+12345)
    src,old,viewA,viewB=map(bytearray,[b'']*4)
    for i in range(n):
        unit=master.getrandbits(48)
        job=master.getrandbits(36)
        site=master.randrange(100000)
        meter=master.randrange(1000000,9000000)
        temp=master.randrange(1500,3500)
        crew=master.randrange(1,50)
        day=master.randrange(10,24)
        slot=master.randrange(1000)
        def row(m,t,status):
            rec=(f"U={unit:012X};J={job:09X};S={site:05d};M={m:08d};T={t:04d};"
                 f"C={crew:02d};D={day:02d};P={slot:03d};STATE={status};").encode()
            return rec.ljust(95,b' ')+b'\n'
        prev=row(meter,temp,"PLAN")
        now=row(meter+event.randrange(1,31),temp+event.randrange(-8,9),event.choice(["OPEN","PLAN","DONE"]))
        assert len(prev)==len(now)==96 and now!=prev
        old+=prev
        src+=now
        viewA+=prev if i%2==0 else bytes(96)
        viewB+=prev if i%2==1 else bytes(96)
    return list(map(bytes,[src,old,viewA,viewB]))
def trial(args):
    import zstandard as z
    seed,view=args
    src,old,a,b=generate(seed,144)
    prime=generate(982,144)[0]
    assert src not in prime
    with tempfile.TemporaryDirectory() as tmp:
        t=Path(tmp)
        for key,content in zip(['x','y','a','b','p'],[src,old,a,b,prime]):(t/key).write_bytes(content)
        env={**os.environ,"S2_ANCHOR":"0","S2_TRACE":"1"}
        env.pop("S2_ALT",None)
        cmd=['./s2',str(t/'x'),str(t/'p'),'96','4','16',str(seed),'8','8','2','1']
        if view!='none':cmd.extend([str(t/('y' if view=='old' else 'a')),"0"])
        if view=='both':env['S2_ALT']=str(t/'b')
        r=subprocess.run(cmd,capture_output=True,text=True,check=True,env=env)
        vals=r.stdout.strip().split(',')
        first,h=r.stderr.strip().split()
        size=len(z.ZstdCompressor(level=19).compress(src))
        d=z.ZstdCompressionDict(old,dict_type=z.DICT_TYPE_RAWCONTENT)
        c=z.ZstdCompressor(level=19,dict_data=d).compress(src)
        assert z.ZstdDecompressor(dict_data=d).decompress(c)==src
        return [seed,view,len(src),sum(i!=j for i,j in zip(src,old)),first,h,*vals[13:22],*vals[23:26],size,len(c)]
if __name__=="__main__":
    print("seed,receiver,n,changes,first_bytes,first_sha256,forward,back,rounds,left,right,join,exact,retry,bpb,sha256_ok,equal,per_round,zstd19,zstd19_with_Y",flush=True)
    with ThreadPoolExecutor(max_workers=int(sys.argv[1]) if len(sys.argv)>1 else 1) as pool:
        results=list(pool.map(trial,[(seed,case) for seed in [1,2,3] for case in ['none','A','both','old']]))
    for seed in [1,2,3]:
        assert len({r[5] for r in results if r[0]==seed})==1
    for r in results:print(','.join(map(str,r)),flush=True)
