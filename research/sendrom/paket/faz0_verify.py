"""Independent encoder compatibility check for the three public SENDROM v1 examples."""
from pathlib import Path
import sys,re,math,hashlib
root=Path(sys.argv[1])
text=Path(sys.argv[2]).read_text()
mask64=(1<<64)-1
def gen(seed):
    while True:
        seed=(seed+0x9E3779B97F4A7C15)&mask64
        z=seed
        z=((z^(z>>30))*0xBF58476D1CE4E5B9)&mask64
        z=((z^(z>>27))*0x94D049BB133111EB)&mask64
        yield z^(z>>31)
def verify(t):
    msg=re.search(r'bayt\): `([^`]+)`',t).group(1).encode()
    def read(k):return int(re.search(k+r'\s*=\s*(\d+)',t).group(1))
    qn,seed,threshold=read('qn'),read('seed'),read('GEOT')
    n=len(msg)
    ofs=[0]
    for j in range(n):
        k=8 if j>=n-15 else (j+1)*qn//8-j*qn//8
        ofs.append(ofs[-1]+k)
    masks=[0]*ofs[-1]
    for j in range(n):
        rng=gen(seed^(((j+1)*0xD1B54A32D192ED03)&mask64))
        a=list(range(8))
        for u in range(7,0,-1):
            v=next(rng)%(1+u);a[u],a[v]=a[v],a[u]
        for u in range(ofs[j+1]-ofs[j]):masks[ofs[j]+u]|=1<<a[u]
        for u in range(8):
            for _ in range(3):
                for _ in range(8):
                    if threshold:
                        d=1;r=next(rng)
                        while d<14 and r%(2**32)>=threshold:
                            d+=1;r=next(rng)
                    else:d=1+next(rng)%14
                    r=next(rng);z=j+d
                    if z>=n:break
                    c=ofs[z]+r%(ofs[z+1]-ofs[z]);b=1<<(8*d+u)
                    if not masks[c]&b:masks[c]|=b;break
    history=packed=0
    for j,b in enumerate(msg):
        history=((history<<8)|b)%(1<<128)
        for i in range(ofs[j],ofs[j+1]):packed|=((masks[i]&history).bit_count()%2)<<i
    h=0xCBF29CE484222325
    for m in masks:
        for b in m.to_bytes(16,'little'):h=((h^b)*0x100000001B3)&mask64
    result=packed.to_bytes((len(masks)+7)//8,'little').hex()
    assert len(masks)==read('nck') and result in t and f'{h:016x}' in t
    assert ' '.join(map(str,ofs[:7])) in t
    for i in (0,1,2,ofs[20]):assert f'{masks[i]:032x}' in t
    print('TV-'+t[0],len(msg),len(masks),f'{h:016x}',result,'PASS')
if not __debug__:raise SystemExit("Run without -O")
for f in ['sendrom_f0.c','faz0.sh','iid_uret.py']:
    assert (root/f).read_text().strip() in text
for section in text.split('### TV-')[1:]:verify(section)
for x,ref in [('test_prose.md','prime2.md'),('chunk20k.md','prime_tr.md'),('test_prose.md','prime_tr.md')]:
    src=(root/x).read_bytes();y=(root/ref).read_bytes()
    print(x,ref,'offset',y.find(src),'common aligned-source windows',sum(src[i:i+32] in y for i in range(0,len(src)-31,32)),len(src)//32)
