import json,random
from pathlib import Path
import importlib.util,hashlib
fam=lambda t:int(hashlib.sha256(t.encode()).hexdigest(),16)%100
o=Path('corpus/test/docs'); o.mkdir(exist_ok=True); r=random.Random(3)
for n in('wikipedia','wikisource'):
    d=[x for x in json.load(open(f'corpus/dl/hf/{n}.json',encoding='utf-8')) if fam(x['title'].split('/')[0].split('(')[0].strip())<20 and 1500<len(x['text'].encode())<60000]
    fams={}
    for x in d: fams.setdefault(x['title'].split('/')[0].split('(')[0].strip(),x)   # aile başına tek belge
    k=sorted(fams); r.shuffle(k); print(n,len(k))
    for i,t in enumerate(k[:100]): (o/f'{n}_{i:03d}.txt').write_bytes(fams[t]['text'].encode())
