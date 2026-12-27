"""S3 finite telemetry hypotheses. No secret data, no cryptographic protocol."""
import csv,hashlib,random,struct,sys
from field import generate
N=144
B=96
HEAD=struct.Struct('<4sIHBBQI32s')
assert HEAD.size==56
def check(x):
    if not x:raise RuntimeError('invariant')
def rows(x):return [x[i:i+B] for i in range(0,len(x),B)]
def make_basis(seed,i):
    r=random.Random(seed*1000003+i)
    return [[r.getrandbits(24) for _ in range(8)] for _ in range(B)]
def label(tab,part,start=0):
    a=0
    for j,b in enumerate(part,start):
        while b:
            a^=tab[j][(b&-b).bit_length()-1]
            b&=b-1
    return a
def sender(x,seed,width):
    msg=bytearray(HEAD.pack(b'S3P1',len(x),B,width,1,seed,0,hashlib.sha256(x).digest()))
    for i,b in enumerate(rows(x)):
        tag=label(make_basis(seed,i),b)
        msg+=tag.to_bytes(3,'little')[:width]
    return bytes(msg)
def options(y,tab):
    # All parameters below belong to the receiver. Sender has no schema.
    m=y.index(b'M=')+2;t=y.index(b'T=')+2;s=y.index(b'STATE=')+6
    M=int(y[m:m+8]);T=int(y[t:t+4])
    groups=[(m,[f'{M+j:08}'.encode() for j in range(1,31)]),
            (t,[f'{T+j:04}'.encode() for j in range(-8,9)]),
            (s,[b'OPEN',b'PLAN',b'DONE'])]
    base=label(tab,y)
    def deltas(k,vals):
        return [(label(tab,y[k:k+len(b)],k)^label(tab,b,k),b) for b in vals]
    a,b,c=[deltas(*g) for g in groups]
    for am,vm in a:
        for at,vt in b:
            for ac,vc in c:
                yield base^am^at^ac,vm,vt,vc,m,t,s
def decode(first,y):
    magic,n,size,width,ver,seed,zero,goal=HEAD.unpack_from(first)
    check((magic,size,ver,zero)==(b'S3P1',B,1,0) and len(y)==n and len(first)==56+n//B*width)
    result=[];n0=multi=0
    for i,old in enumerate(rows(y)):
        off=56+i*width
        want=int.from_bytes(first[off:off+width],'little')
        mask=(1<<(8*width))-1
        hits=[a for a in options(old,make_basis(seed,i)) if a[0]&mask==want]
        if len(hits)!=1:
            result.append(None);n0+=not hits;multi+=len(hits)>1
        else:
            _,vm,vt,vc,m,t,s=hits[0]
            row=bytearray(old)
            row[m:m+8]=vm; row[t:t+4]=vt; row[s:s+4]=vc
            result.append(bytes(row))
    return goal,result,n0,multi
def transaction(x,y,seed,width):
    first=sender(x,seed,width)
    goal,recv,empty,multi=decode(first,y)
    req=sum(1<<i for i,b in enumerate(recv) if b is None)
    ask=b'ASK1'+req.to_bytes((len(recv)+7)//8,'little')
    fw,bw=len(first),len(ask)
    req_recv=int.from_bytes(ask[4:],'little')
    if req_recv:
        reply=b'RAW1'+b''.join(v for i,v in enumerate(rows(x)) if (req_recv>>i)&1)
        fw+=len(reply)
        answers=iter(rows(reply[4:]))
        recv=[b if b is not None else next(answers) for b in recv]
    out=b''.join(recv)
    fail=hashlib.sha256(out).digest()!=goal
    if req_recv or fail: bw+=4 # OK or ALL
    if fail:
        reply=b'ALL1'+x
        fw+=len(reply);out=reply[4:];bw+=4
    check(hashlib.sha256(out).digest()==goal and out==x)
    return empty,multi,int(fail),fw,bw,round(8*(fw+bw)/len(x),6),1
def main():
    import zstandard as z
    w=csv.writer(sys.stdout,lineterminator='\n')
    w.writerow("seed,prior_outliers,width_bits,empty,multi,full_retry,forward,back,bpb,exact,zstd19,zstd19_with_Y".split(','))
    for seed in [1,2,3]:
        x,y,_,_=generate(seed,N)
        for miss in [0,1,7,29,144]:
            yy=bytearray(y)
            for i in random.Random(seed+211).sample(range(N),miss):
                # Stale crew identifier outside the receiver's update rules.
                pos=i*B+yy[i*B:(i+1)*B].index(b';C=')+3
                yy[pos:pos+2]=b'99'
            yy=bytes(yy)
            zd=z.ZstdCompressionDict(yy,dict_type=z.DICT_TYPE_RAWCONTENT)
            z1=z.ZstdCompressor(level=19).compress(x)
            z2=z.ZstdCompressor(level=19,dict_data=zd).compress(x)
            check(z.ZstdDecompressor(dict_data=zd).decompress(z2)==x)
            for width in (2,3):
                w.writerow([seed,miss,width*8,*transaction(x,yy,seed,width),len(z1),len(z2)])
if __name__=='__main__':main()
