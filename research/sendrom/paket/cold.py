from pathlib import Path
import concurrent.futures,os,subprocess,sys
data=Path(sys.argv[1])
def run(c):
    x,a=c
    cmd=["./s2",str(data/x),"-","96","4","32","1","24","8","2","2"]
    r=subprocess.run(cmd,env=dict(os.environ,S2_ANCHOR=str(a)),check=True,capture_output=True,text=True)
    return r.stdout.strip()+","+str(a)
print("input,prime,n,block,w,L,seed,start8,step8,mode,learn,blocks,label_bits,forward,back,rounds,left,right,join,exact,retry,bpb,seconds,sha256_ok,equal,per_round,anchor",flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=int(sys.argv[2]) if len(sys.argv)>2 else 1) as p:
    for row in p.map(run,[(x,a) for x in ("test_prose.md","chunk20k.md") for a in (0,32,16,8,4)]):print(row,flush=True)
