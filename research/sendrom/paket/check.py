"""Check result consistency, rate schedules, and exact boundaries. No user inputs needed for the checks."""
from pathlib import Path
import csv,os,subprocess,random,tempfile,statistics,sys
def check(c):
    if not c:raise RuntimeError("check failed")
def rate(j,q):return ((j+1)*q)//8-(j*q)//8
for j in range(520):
    s=[rate(j,q) for q in range(0,65,2)]
    check(s==sorted(s))
print("520 progression checks OK")
with tempfile.TemporaryDirectory() as root:
    p=Path(root)/"input.bin";r=random.Random(37)
    for n in (1,2,3,4,5,15,16,31,32,95,96,97,191,192,193,1024):
        p.write_bytes(r.randbytes(n))
        for q in (24,64):
            cmd=["./s2",str(p),"-","96","4","8","51",str(q),"8","2","1"]
            a=subprocess.check_output(cmd,text=True).strip().split(',')
            check(a[23:25]==["1","1"])
print("32 boundary/round-trip checks OK")
failures={("test_prose.md",9),("chunk20k.md",9),("chunk20k.md",10)}
original={}
packets={}
for fn,expected in [('main',10),('variants',12),('control',4),('deep',6),('fine',6),('repair',6),('stress',12),('cold',10),('versions',18),('field',12),('states',30),('replay',24),('teach',80),('independent',300),('audit',600)]:
    data=list(csv.DictReader(Path(fn+'.csv').open()))
    check(len(data)==expected)
    for item in data:
        n=int(item.get('n',13824))
        check(abs(float(item['bpb'])-8*(int(item['forward'])+int(item['back']))/n)<.000006)
        key=Path(item.get('input','')).name,int(item['seed'])
        correct='0' if fn=='fine' and key in failures else '1'
        check(item.get('equal',item.get('exact'))==correct)
        if fn=='fine':original[key]=item
        if fn=='repair':
            before=original[key]
            check(item['initial']==before['sha256_ok'] and before['per_round']==item['per_round'])
            check(int(item['forward'])==int(before['forward'])+int(item['extraF']))
            check(int(item['back'])==int(before['back'])+int(item['extraB']))
            check(int(item['patches'])==int(key in failures) and item['redo']=='0')
            if key in failures:
                m=int(item['blocks'])
                check(int(item['extraB'])==12+(m+7)//8 and int(item['extraF'])==8+m+96)
        if fn in ('teach','independent','audit'):
            check(int(item['raw'])+int(item['learned'])==int(item['holes']))
            check(int(item['forward'])==488+4*int(item['rounds'])+96*int(item['raw'])+(4+n)*int(item['full_retry'])+int(item.get('audit_fw',0)))
            check(int(item['back'])==22*max(1,int(item['rounds']))+4*int(int(item['rounds'])!=0)+4*int(item['full_retry'])+int(item.get('audit_bw',0)))
        if fn=='audit' and int(item['audit_fw']):
            check(int(item['audit_fw'])==152+96*int(item['patched']))
            check(int(item['audit_bw'])==26)
        if fn in ('teach','replay','independent','audit'):
            check(packets.setdefault(item['seed'],item['packet_sha256'])==item['packet_sha256'])
        if 'per_round' in item:
            parts=list(map(int,item["per_round"].strip('/').split('/')))
            check(len(parts)==int(item['rounds']))
            check(sum(parts)==sum(int(item[k]) for k in ['left','right','join','exact']))
            check(item['sha256_ok']==correct)
            if 'label_bits' in item:
                payload=int(item['label_bits'])+int(item['blocks'])*(24 if fn in ("fine","repair") else 32)
                slack=(int(item['forward'])-int(item.get('extraF',0))-56-4*len(parts))*8-payload
                check(0<=slack<=7*len(parts))
            left=sum(parts);bw=0
            for p in parts:
                bw+=4+(left+7)//8;left-=p
            check(bw+int(item.get('extraB',0))==int(item['back']))
    if fn in ["replay","field","teach"]:
        for i in ('1','2','3'):
            check(len({r.get("first_sha256",r.get("packet_sha256")) for r in data if r['seed']==i})==1)
    if fn in ('teach','independent','audit'):
        from collections import Counter
        nseeds={'teach':10,'independent':50,'audit':100}[fn]
        check(len(Counter(r['seed'] for r in data))==nseeds)
        check(len({(r['seed'],r['kind'],r['stale'],r['adaptive']) for r in data})==expected)
        if fn!='teach':check({r['packet_seed'] for r in data}=={'3141592653'})
    print(fn,len(data),"OK")
