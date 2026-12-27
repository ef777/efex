"""Reprocess a single packet with two receivers. The new model expands one application field."""
from states import generate, sender, rows, options, label, make_basis, HEAD, B, N, check
import hashlib,random,csv,sys
def consume(packet, y, wide):
    magic,n,size,width,ver,seed,zero,goal=HEAD.unpack_from(packet)
    check((magic,n,size,width,ver,zero)==(b'S3P1',len(y),96,3,1,0))
    out=[]; queried=0
    for i,old in enumerate(rows(y)):
        tab=make_basis(seed,i)
        want=int.from_bytes(packet[56+3*i:59+3*i],'little')
        pos=old.index(b';C=')+3
        choices=list(options(old,tab))
        keep=old[pos:pos+2]
        hits=[(v,keep) for v in choices if v[0]==want]
        if not hits and wide:
            queried+=1
            # Values are the 49 permissible crew IDs used by this synthetic application.
            tags={}
            for k in range(1,50):
                code=f'{k:02}'.encode()
                if code==keep:continue
                adjust=label(tab,keep,pos)^label(tab,code,pos)
                tags.setdefault(want^adjust,[]).append(code)
            hits=[(v,code) for v in choices for code in tags.get(v[0],[])]
        if len(hits)!=1:out.append(None);continue
        ((_,vm,vt,vc,m,t,s),crew)=hits[0]
        row=bytearray(old)
        row[m:m+8]=vm;row[t:t+4]=vt;row[s:s+4]=vc;row[pos:pos+2]=crew
        check(label(tab,row)==want)
        out.append(bytes(row))
    return out,queried,goal
def measure(packet,y,wide,x):
    out,q,goal=consume(packet,y,wide)
    holes=sum(b is None for b in out)
    ok0=holes==0 and hashlib.sha256(b''.join(out)).digest()==goal
    # Same packet sizes as states.py. Only requested records enter this repair step.
    repaired=b''.join(a if a is not None else b for a,b in zip(out,rows(x)))
    fw=len(packet)+(4+B*holes if holes else 0)
    bw=4+(N+7)//8+(4 if not ok0 else 0)
    fail=hashlib.sha256(repaired).digest()!=goal
    if fail:fw+=4+len(x);bw+=4;repaired=x
    check(hashlib.sha256(repaired).digest()==goal and repaired==x)
    return q,holes,int(ok0),int(fail),fw,bw,8*(fw+bw)/len(x),1
def stale(y,seed,num,field):
    view=bytearray(y)
    for i in random.Random(9000+seed).sample(range(N),num):
        pos=i*B+view[i*B:(i+1)*B].index(field)+len(field)
        if field==b';C=':view[pos:pos+2]=f'{int(view[pos:pos+2])%49+1:02}'.encode()
        else:view[pos]=48+(view[pos]-48+1)%10
    return bytes(view)
w=csv.writer(sys.stdout,lineterminator='\n')
w.writerow('seed,packet_sha256,field,stale,wide,expanded,holes,first_complete,full_retry,forward,back,bpb,equal'.split(','))
for seed in [1,2,3]:
    x,y,_,_=generate(seed,N)
    packet=sender(x,seed,3)
    for field,num in [(b';C=',7),(b';C=',29),(b';C=',144),(b';S=',29)]:
        view=stale(y,seed,num,field)
        for wide in (False,True):
            w.writerow([seed,hashlib.sha256(packet).hexdigest(),field[1:2].decode(),num,int(wide),*measure(packet,view,wide,x)])
