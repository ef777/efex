"""Test sonuçlarını özetler; belge düzeyinde eşlenmiş yeniden örneklemeyle %95 güven aralığı verir."""
import random
def rd(p): return {l.split()[0]:[int(v) if v.isdigit() else v for v in l.split()[1:]] for l in open(p) if l.strip()}
riv=rd('results/test_rakipler.txt'); a=rd('results/test_varsayilan.txt'); a.update(rd('results/test_secici_duzeltme.txt'))
print('dosya ham zstd19 brotli11 xz9e EFEX3.1 en_iyi_rakibe_gore'); S=[0]*5
for k in sorted(a):
    n,z,b,l,_=riv[k]; e=a[k][1]; print(k,n,z,b,l,e,f'%{100*(1-e/min(z,b,l)):.1f}'); S=[x+y for x,y in zip(S,(n,z,b,l,e))]
print('TOPLAM',*S,f'%{100*(1-S[4]/min(S[1:4])):.1f}')
def ci(num,den):
    r=random.Random(5); n=len(num); v=[]
    for _ in range(4000):
        i=[r.randrange(n) for _ in range(n)]; v.append(100*(1-sum(num[j] for j in i)/sum(den[j] for j in i)))
    v.sort(); return f'%{100*(1-sum(num)/sum(den)):.1f} [{v[100]:.1f}, {v[3899]:.1f}]'
c=rd('results/test_belge_cmx.txt'); m=rd('results/test_belge_model.txt')
for g in('wikipedia','wikisource',''):
    K=[k for k in c if k.startswith(g)]; R=lambda i:[riv[k][i] for k in K]; C=[c[k][1] for k in K]; M=[m[k][1] for k in K]
    B=[min(riv[k][1:4]) for k in K]
    print(g or 'hepsi','belge',len(K),'ham',sum(R(0)),'zstd',sum(R(1)),'brotli',sum(R(2)),'xz',sum(R(3)),'zstd+256K metin',sum(R(4)),'CMX',sum(C),'CMX+model',sum(M))
    print('  CMX / belge basina en iyi klasik',ci(C,B),'| CMX+model / en iyi klasik',ci(M,B),'| CMX+model / zstd+ayni metin',ci(M,R(4)),'kayip belge',sum(x>=y for x,y in zip(C,B)))
