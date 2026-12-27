"""License-clean synthetic message prior: word and word-pair statistics of corpus/train/msgs.txt sampled into short lines.
No line of the training text is copied (sampled lines that occur in it are dropped). Usage: synth_msg.py <KiB> <out> [seed]"""
import collections,random,re,sys
from pathlib import Path
src=Path('corpus/train/msgs.txt').read_text('utf-8').split('\n'); seen=set(src)
n=int(sys.argv[1])<<10; r=random.Random(int(sys.argv[3]) if len(sys.argv)>3 else 7)
tok=lambda s: re.findall(r"[^\W\d_]+(?:'[^\W\d_]+)?|[.,;:!?\"]",s)
start=collections.Counter(); G=collections.defaultdict(collections.Counter); lens=[]
for l in src:
    t=tok(l)
    if not t: continue
    lens.append(len(t)); start[t[0]]+=1
    for a,b in zip(t,t[1:]+['\n']): G[a][b]+=1
S=[w for w,c in start.most_common(400)]; SW=[start[w] for w in S]
def line():
    w=r.choices(S,weights=SW)[0]; out=[w]; m=r.choice(lens)+2
    while len(out)<m:
        nx=G.get(w)
        if not nx: break
        w=r.choices(list(nx),weights=list(nx.values()))[0]
        if w=='\n': break
        out.append(w)
    s=''
    for i,x in enumerate(out): s+=x if (i==0 or x in '.,;:!?' or (x=='"' and s.endswith(' '))) else ' '+x
    if s[-1] not in '.!?': s+='.'
    return s
out=[]; size=0
while size<n:
    s=line()
    if s in seen or len(s)<4: continue
    out.append(s); size+=len(s.encode())+1
Path(sys.argv[2]).write_text(('\n'.join(out)+'\n').encode()[:n].decode('utf-8','ignore'),'utf-8',newline='\n')
print(sys.argv[2],len(out),'lines')
