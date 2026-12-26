# Korpusu kaynak/belge ailesi bazında ayırır: train (model), dev (ayar), test (dondurulmuş).
import json,bz2,hashlib,os,sys
from pathlib import Path
R=Path(sys.argv[1]); D=R/'dl'
for s in('train','dev','test'): (R/s).mkdir(exist_ok=True)
def fam(t): return int(hashlib.sha256(t.encode()).hexdigest(),16)%100
def where(t): f=fam(t); return 'test' if f<20 else 'dev' if f<35 else 'train'
M=1<<20
def put(s,n,b): (R/s/n).write_bytes(b)
for name,key in(('wikipedia','title'),('wikisource','title')):
    rows=json.load(open(D/'hf'/f'{name}.json',encoding='utf-8'))
    b={'train':[],'dev':[],'test':[]}; seen=set()
    for r in rows:
        t=r['text'].strip(); h=hash(t[:300])
        if len(t)<200 or h in seen: continue
        seen.add(h); 
        t=t.encode()[:60000].decode('utf-8','ignore')     # tek eser kümeyi ele geçirmesin
        b[where(r[key].split('/')[0].split('(')[0].strip())].append(r[key]+'\n\n'+t+'\n\n')
    for s in b:
        x=''.join(b[s]).encode(); print(name,s,len(b[s]),len(x))
        put(s,f'tr_{name}.txt',x[:M] if s!='train' else x[:4*M])
    small=[t.encode() for t in b['test'] if 3000<len(t)<20000][:8]
    if name=='wikipedia':
        for i,x in enumerate(small): put('test',f'trdoc_{i}.txt',x)
        for i,x in enumerate([t.encode() for t in b['dev'] if 3000<len(t)<20000][:4]): put('dev',f'trdoc_{i}.txt',x)
raw=bz2.BZ2File(D/'tur_tatoeba.tsv.bz2'); ms={'train':[],'dev':[],'test':[]}
for i,l in enumerate(raw):
    p=l.decode('utf-8').rstrip('\n').split('\t')
    if len(p)<3: continue
    w=p[2].split(); ms[where(' '.join(w[:2]).lower())].append(p[2])   # aynı başlangıçlı cümleler aynı kümede
for s,k in(('train',10**9),('dev',2000),('test',3000)):
    v=ms[s]; st=max(1,len(v)//k) if k<10**9 else 8
    v=v[::st][:k]; put(s,'msgs.txt',('\n'.join(v)+'\n').encode()); print('msgs',s,len(v))
for s,L in(('dev',('Apache','HDFS','Linux')),('test',('OpenSSH','Android','Zookeeper'))):
    for l in L: put(s,f'log_{l}.log',(D/f'{l}_2k.log').read_bytes())
put('dev','num_air.csv',(R/'airq/AirQualityUCI.csv').read_bytes())
with open(R/'power/household_power_consumption.txt','rb') as f: f.seek(40*M); f.readline(); put('test','num_power.csv',f.read(M))
for s,L in(('dev',('dickens','samba','ooffice','sao')),('test',('mozilla','mr','nci','osdb','reymont','webster','x-ray','xml'))):
    for l in L:
        with open(R/'silesia'/l,'rb') as f: f.seek(os.path.getsize(R/'silesia'/l)//2); put(s,f'sil_{l}',f.read(M))
