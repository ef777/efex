"""3.0 Python referansı ile C++ rev1 çıktısını bayt bayt karşılaştırır. Kullanım: compat.py <deney klasörü> <efex komutu...>"""
import sys,random,subprocess,tempfile,zlib
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
sys.path.insert(0,sys.argv[1]); import deney as d
exe=sys.argv[2:-1]; doc=Path(sys.argv[-1]).read_bytes()
r=random.Random(42)
rows=b"".join((f"{i:07d};{700000000+5*i};{20+i//120:04d};{300+(i%7):03d}\r\n").encode() for i in range(12000))
u=r.randbytes(65536); noise=random.Random(1024)
log=b"".join((f"{i:07d};{700000000+5*i+noise.randrange(-2,3)};{2300+noise.randrange(-40,41):04d};{noise.randrange(1000):03d}\r\n").encode() for i in range(12000))
cases={"md":doc,"sensor":rows,"random":u,"log":log,"mix":rows[:4*d.G]+u+doc+rows[:2*d.G],"flat":bytes(range(256))*256,"abc":b"abc","one":b"\xff","seq":bytes(range(256))}
want={"md":25636,"sensor":165,"random":65568,"log":42661,"mix":94069,"flat":309}
if len(doc)!=71827: del want["md"], want["mix"]  # the recorded md/mix sizes belong to EFEX2_MIMARI.md
def one(kv):
    n,x=kv; t=Path(tempfile.mkdtemp(dir='build')); (t/'i').write_bytes(x)
    q=lambda p:p.resolve().relative_to(Path.cwd()).as_posix()
    subprocess.run(exe+['c','-rev1','-f',q(t/'i'),q(t/'o')],check=True,stdout=subprocess.DEVNULL); y=(t/'o').read_bytes()
    raw,one=d.header(0,x)+x,d.header(1,x)+d.compress(x); c=d.cm(x) if len(x)<=2*d.G else None
    best=min((raw,one,d.plan(x,2,c)),key=len)
    ok=y==best and (n not in want or len(y)==want[n])
    if len(x)<=2*d.G or y[5]!=2: ok=ok and d.check(y)==x
    (t/'p').write_bytes(best); subprocess.run(exe+['d','-f',q(t/'p'),q(t/'b')],check=True); ok=ok and (t/'b').read_bytes()==x
    return n,len(x),len(y),len(best),'AYNI' if ok else 'FARKLI'
if __name__=='__main__':
    with ProcessPoolExecutor(3) as p: R=list(p.map(one,cases.items()))
    for q in R: print(*q)
    sys.exit(any(q[-1]!='AYNI' for q in R))
