# Dev documents for tuning (families 20-34, as in split.py): 40 Wikipedia and 40 Wikisource texts of 1.5-60 KB, one per family.
# The held-out set (testdocs.py) uses families 0-19, so the two never share a document family.
import json,random,hashlib
from pathlib import Path
fam=lambda t:int(hashlib.sha256(t.encode()).hexdigest(),16)%100
o=Path('corpus/dev/docs'); o.mkdir(exist_ok=True); r=random.Random(5)
for n in('wikipedia','wikisource'):
    d=[x for x in json.load(open(f'corpus/dl/hf/{n}.json',encoding='utf-8')) if 20<=fam(x['title'].split('/')[0].split('(')[0].strip())<35 and 1500<len(x['text'].encode())<60000]
    fams={}
    for x in d: fams.setdefault(x['title'].split('/')[0].split('(')[0].strip(),x)
    k=sorted(fams); r.shuffle(k); print(n,len(k))
    for i,t in enumerate(k[:40]): (o/f'{n}_{i:03d}.txt').write_bytes(fams[t]['text'].encode())
