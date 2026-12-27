"""Bilingual prior: half Turkish (Wikipedia/Wikisource paragraphs + messages), half English Markdown, from corpus/train only."""
import random,re
from pathlib import Path
T=Path('corpus/train'); r=random.Random(7); n=256<<10
docs=[p for f in('tr_wikipedia.txt','tr_wikisource.txt') for p in (T/f).read_text('utf-8').split('\n\n') if 80<len(p)<1200]; r.shuffle(docs)
msgs=(T/'msgs.txt').read_text('utf-8').split('\n'); r.shuffle(msgs)
md=[b for b in re.split(r'\n(?=#)', (T/'md_all.md').read_text('utf-8','ignore')) if 200<len(b)<4000 and not re.search('[çğıöşüÇĞİÖŞÜ]',b)]; r.shuffle(md)
def take(src,k,sep):
    o=[];s=0
    for x in src:
        b=len((x+sep).encode())
        if s+b>k: break
        o.append(x);s+=b
    return sep.join(o)+sep
out=take(docs,n*3//8,'\n')+take(msgs,n//8,'\n')+take(md,n//2,'\n')
Path('models/trn_en_256k.txt').write_text(out,'utf-8',newline='\n'); print(len(out.encode()),'bayt, ingilizce md blok',len(md))
