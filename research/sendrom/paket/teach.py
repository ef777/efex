"""Estimate a shared per-digit shift from requested example rows. No access to Tx rules or hidden X in Learner."""
from states import generate, sender, B, N, label, make_basis, HEAD, options, check, rows
import hashlib,csv,random,sys

def change_view(y,seed,count,kind):
    r=random.Random(41888+seed)
    selected=r.sample(range(N),count)
    def draw():
        u=r.randrange(1,100000)
        return [int(a) for a in f'{u:05}']
    shared=[draw(),draw()]
    data=bytearray(y)
    for k,i in enumerate(selected):
        p=i*B+data[i*B:i*B+B].index(b';S=')+3
        delta=shared[0] if kind=='one' else shared[k%2] if kind=='two' else draw()
        for j,d in enumerate(delta):data[p+j]=48+(data[p+j]-48+d)%10
    return bytes(data)

def shift_rule(old,observed):
    # Know only the three volatile fields in the base model. Compare all other bytes.
    free=set()
    for key,n in [(b';M=',8),(b';T=',4),(b';STATE=',4)]:
        k=old.index(key)+len(key)
        free.update(range(k,k+n))
    rule=[]
    for i,(a,b) in enumerate(zip(old,observed)):
        if i in free or a==b:continue
        if not (48<=a<=57 and 48<=b<=57):return ()
        rule.append((i,(b-a)%10))
    return tuple(rule)

class Learner:
    def __init__(self,packet,prior):
        magic,n,b,width,v,self.seed,zero,self.goal=HEAD.unpack_from(packet)
        check((magic,n,b,width,v,zero)==(b'S3P1',len(prior),B,3,1,0))
        check(len(packet)==56+N*3)
        self.old=rows(prior)
        self.want=[int.from_bytes(packet[56+3*i:59+3*i],'little') for i in range(N)]
        self.out=[None]*N
        self.try_rule(())
    def missing(self):return [i for i,x in enumerate(self.out) if x is None]
    def try_rule(self,rule):
        for i in self.missing():
            tab=make_basis(self.seed,i)
            row=bytearray(self.old[i])
            for k,d in rule:row[k]=48+(row[k]-48+d)%10
            hits=[a for a in options(bytes(row),tab) if a[0]==self.want[i]]
            if len(hits)==1:
                _,vm,vt,vc,m,t,s=hits[0]
                row[m:m+8]=vm;row[t:t+4]=vt;row[s:s+4]=vc
                check(label(tab,row)==self.want[i]);self.out[i]=bytes(row)
    def accept(self,ids,msg,learn):
        check(msg[:4]==b'RAW1' and len(msg)==4+B*len(ids))
        for i,raw in zip(ids,rows(msg[4:])):
            check(label(make_basis(self.seed,i),raw)==self.want[i])
            self.out[i]=raw
        if learn:
            rule=shift_rule(self.old[ids[0]],self.out[ids[0]])
            if rule:self.try_rule(rule)
    def ok(self):
        return not self.missing() and hashlib.sha256(b''.join(self.out)).digest()==self.goal

def measure(x,packet,prior,adaptive,localize=False):
    learner=Learner(packet,prior)
    source=rows(x)
    fw=len(packet);bw=0;asked=0;examples=0;rounds=0;found=0
    holes=len(learner.missing())
    can_learn=adaptive
    while learner.missing():
        old=learner.missing()
        active=can_learn and examples<2 and len(old)>1
        ids=old[:1] if active else old
        mask=b'ASK1'+sum(1<<i for i in ids).to_bytes((N+7)//8,'little')
        request=int.from_bytes(mask[4:],'little')
        reply=b'RAW1'+b''.join(s for i,s in enumerate(source) if request>>i&1)
        fw+=len(reply);bw+=len(mask);asked+=len(ids);rounds+=1
        learner.accept(ids,reply,active)
        gain=len(old)-len(ids)-len(learner.missing())
        found+=gain
        if active:examples+=1
        can_learn=can_learn and gain>=2
    if rounds==0:bw+=4+(N+7)//8
    fail=not learner.ok()
    if rounds or fail:bw+=4
    audit_fw=audit_bw=patched=0
    if fail and localize:
        # The previous four-byte response requests a check byte per row.
        from zlib import crc32
        checks=b'CHK1'+bytes(crc32(s)&255 for s in source)
        audit_fw+=len(checks)
        ids=[i for i,proposal in enumerate(learner.out)
             if (crc32(proposal)&255)!=checks[4+i]]
        ask=b'FIX1'+sum(1<<i for i in ids).to_bytes((N+7)//8,'little')
        audit_bw+=len(ask)
        bitmap=int.from_bytes(ask[4:],'little')
        reply=b'RAW1'+b''.join(s for i,s in enumerate(source) if bitmap>>i&1)
        audit_fw+=len(reply)
        learner.accept(ids,reply,False)
        patched=len(ids)
        fail=not learner.ok()
        audit_bw+=4 # OK or request complete file
        fw+=audit_fw;bw+=audit_bw
    if fail:fw+=4+len(x);bw+=4;learner.out=rows(x)
    check(learner.ok() and b''.join(learner.out)==x)
    result=(holes,asked,examples,found,rounds,int(fail),fw,bw,8*(fw+bw)/len(x),1)
    return result+(audit_fw,audit_bw,patched) if localize else result

if __name__=="__main__":
    w=csv.writer(sys.stdout,lineterminator='\n')
    w.writerow('seed,packet_sha256,kind,stale,adaptive,holes,raw,examples,learned,rounds,full_retry,forward,back,bpb,equal'.split(','))
    for seed in range(1,11):
        x,y,_,_=generate(seed,N)
        packet=sender(x,seed,3)
        for kind,num in [('one',29),('two',29),('independent',29),('one',144)]:
            prior=change_view(y,seed,num,kind)
            for policy in [0,1]:
                w.writerow([seed,hashlib.sha256(packet).hexdigest(),kind,num,policy,*measure(x,packet,prior,policy)])
