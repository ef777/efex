import random
from pathlib import Path
T=Path('corpus/train'); out=Path('models'); out.mkdir(exist_ok=True); r=random.Random(7)
msgs=(T/'msgs.txt').read_text('utf-8').split('\n'); r.shuffle(msgs)
docs=[p for f in('tr_wikipedia.txt','tr_wikisource.txt') for p in (T/f).read_text('utf-8').split('\n\n') if 80<len(p)<1200]; r.shuffle(docs)
def take(src,n,sep):
    o=[];k=0
    for s in src:
        b=len((s+sep).encode())
        if k+b>n: break
        o.append(s);k+=b
    return sep.join(o)+sep
for kb in(16,64,256):
    n=kb<<10
    (out/f'msg_{kb}k.txt').write_text(take(msgs,n,'\n'),'utf-8',newline='\n')
    (out/f'mix_{kb}k.txt').write_text(take(docs,n//2,'\n')+take(msgs,n//2,'\n'),'utf-8',newline='\n')
