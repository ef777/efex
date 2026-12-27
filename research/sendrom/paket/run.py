"""Run plain-byte S2 trials. Provide paths to the original Phase 0 inputs."""
import argparse,subprocess,sys,csv,concurrent.futures,pathlib
p=argparse.ArgumentParser()
p.add_argument("data",type=pathlib.Path)
p.add_argument("series",choices=["main","variants","control","stress","deep","fine","repair"])
p.add_argument("--jobs",type=int,default=1)
a=p.parse_args()
cases=[("test_prose.md","prime2.md"),("chunk20k.md","prime_tr.md")]
def tasks():
    for x,pr in cases:
        if a.series=="main":
            for seed in (1,2,3,4,5):
                yield (x,pr,96,4,32,seed,24,8,2,2)
        if a.series=="variants":
            for m,l in [(0,1),(1,1),(2,1),(2,0),(0,2),(1,2)]:
                yield (x,pr,96,4,32,1,24,8,m,l)
        if a.series=="control":
            yield (x,"-",96,4,32,1,24,8,2,2)
            yield (x,pr,96,4,32,1,64,8,2,2)
        if a.series in ("fine","repair"):
            for seed in (9,10,11):
                yield (x,pr,96,2,192,seed,20,2,2,2)
        if a.series=="deep":
            for seed in (6,7,8):
                yield (x,pr,96,2,128,seed,20,4,2,2)
        if a.series=="stress":
            for size,w,L in [(48,4,32),(128,4,32),(96,2,32),(96,6,32),(96,4,8),(96,4,128)]:
                yield (x,pr,size,w,L,1,24,8,2,2)
def run(c):
    x,pr,*params=c
    cmd=["./s2",str(a.data/x),str(a.data/pr) if pr!="-" else "-",*map(str,params)]
    import os
    environment=dict(os.environ,S2_REPAIR="1" if a.series=="repair" else "0",S2_CHECK="24" if a.series in ("fine","repair") else "32",S2_ANCHOR="0")
    environment.pop("S2_ALT",None)
    r=subprocess.run(cmd,env=environment,stdout=subprocess.PIPE,text=True)
    if r.returncode==2 and a.series=="fine":
        print("Rejected by final integrity check:",cmd,file=sys.stderr)
    else:
        r.check_returncode()
    return r.stdout.strip()
print("input,prime,n,block,w,L,seed,start8,step8,mode,learn,blocks,label_bits,forward,back,rounds,left,right,join,exact,retry,bpb,seconds,sha256_ok,equal,per_round"+(",initial,patches,redo,extraF,extraB" if a.series=="repair" else ""),flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
    for line in pool.map(run,tasks()):print(line,flush=True)
