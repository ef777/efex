"""Long-range dedup pre-pass: replace repeats of >= MIN bytes found anywhere earlier in the file by references.
Writes <out>.lit (literal stream) and <out>.ref (varint triples: literal gap, distance, length). dedup.py in out MIN"""
import sys
x=open(sys.argv[1],'rb').read(); MIN=int(sys.argv[3]); P=int(sys.argv[4])<<10 if len(sys.argv)>4 else 1<<62; A=32  # anchors: every position whose 32-byte window hash is 0 mod 8
H={}; lit=bytearray(); refs=[]; i=0; last=0; n=len(x)
def h(p): return hash(x[p:p+A])
step=4
while i+A<=n:
    k=x[i:i+A]; j=H.get(k)
    if j is not None and x[j:j+A]==k:
        # extend backwards and forwards
        b=0
        while b<i-last and j-b>0 and x[i-b-1]==x[j-b-1]: b+=1
        L=A
        while i+L<n and x[j+L]==x[i+L]: L+=1
        s,src,L=i-b,j-b,L+b
        if L>=MIN and src//P < s//P:  # only repeats whose source lies in an earlier part
            lit+=x[last:s]; refs.append((s-last,s-src,L)); 
            for q in range(s,s+L-A+1,step): H.setdefault(x[q:q+A],q)
            i=last=s+L; continue
    if i%step==0: H.setdefault(k,i)
    i+=1
lit+=x[last:]
def vi(v):
    o=bytearray()
    while v>=128: o.append(v&127|128); v>>=7
    o.append(v); return o
r=bytearray(); [r.extend(vi(a)+vi(b)+vi(c)) for a,b,c in refs]
open(sys.argv[2]+'.lit','wb').write(lit); open(sys.argv[2]+'.ref','wb').write(r)
print(f"{sys.argv[1]}: {n} -> literal {len(lit)} ({100*len(lit)/n:.1f}%), {len(refs)} ref, ref akisi {len(r)} bayt")
