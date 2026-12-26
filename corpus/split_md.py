import random
from pathlib import Path
D=Path('corpus/dl/md'); r=random.Random(5)
for s in('train','dev','test'):
    o=Path(f'corpus/{s}/md'); o.mkdir(parents=True,exist_ok=True); allb=[]
    for repo in sorted((D/s).iterdir()):
        f=sorted(repo.glob('*.md')); r.shuffle(f); b=[p.read_bytes() for p in f]; allb.append((repo.name,b))
        if s!='train':
            for i,x in enumerate([x for x in b if 2000<len(x)<60000][:(30 if s=='test' else 12)]): (o/f'{repo.name}_{i:02d}.md').write_bytes(x)
    if s=='train':
        x=b''.join(y for _,b in allb for y in b[:150]); Path('corpus/train/md_all.md').write_bytes(x); print('train',len(x))
    else:
        for n,b in allb:
            x=b''.join(b)[:1<<20]
            if len(x)>200000: Path(f'corpus/{s}/mdcat_{n}.md').write_bytes(x)
    print(s,len(list(o.iterdir())))
