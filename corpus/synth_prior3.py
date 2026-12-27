"""Research variant of synth_prior.py: word triples (trigram statistics) instead of pairs drive the sentences. To stay
license-clean, a sentence is dropped when it contains any run of 6 words that occurs in the source text.
Usage: synth_prior3.py <KiB> <out> [vocab] [md share]"""
import collections,random,re,sys
from pathlib import Path
T=Path('corpus/train'); r=random.Random(11); n=int(sys.argv[1])<<10
def freq(text,k):
    c=collections.Counter(re.findall(r"[^\W\d_]+(?:'[^\W\d_]+)?",text)); return [w for w,_ in c.most_common(k)]
tr=(T/'tr_wikipedia.txt').read_text('utf-8')[:6_000_000]+(T/'msgs.txt').read_text('utf-8')
en=re.sub(r'```.*?```','',(T/'md_all.md').read_text('utf-8','ignore')[:8_000_000],flags=re.S)
TW,EW=freq(tr,int(sys.argv[3]) if len(sys.argv)>3 else 6000),freq(en,6000)
# bigram transition counts over the frequent vocabulary only (statistics, not text)
def bigr(text,V):
    s=set(V); toks=re.findall(r"[^\W\d_]+|[.,;:!?]",text); g=collections.defaultdict(collections.Counter)
    for a,b in zip(toks,toks[1:]):
        if (a in s or a in '.,;:!?') and (b in s or b in '.,;:!?'): g[a][b]+=1
    return g
TG,EG=bigr(tr,TW),bigr(en,EW)
def trig(text,V):
    s=set(V); toks=re.findall(r"[^\W\d_]+|[.,;:!?]",text); g=collections.defaultdict(collections.Counter); sh=set()
    for i in range(len(toks)-2):
        a,b,c=toks[i:i+3]
        if all(t in s or t in '.,;:!?' for t in (a,b,c)): g[(a,b)][c]+=1
    w=[t for t in toks if t not in '.,;:!?']
    for i in range(len(w)-5): sh.add(hash(tuple(w[i:i+6])))
    return g,sh
(TT,TS),(ET,ES)=trig(tr,TW),trig(en,EW)
def sentence(V,G):
    T,S=(TT,TS) if G is TG else (ET,ES)
    while True:
        w=r.choice(V[:300]); prev=None; out=[w.capitalize()]; words=[w]
        for _ in range(r.randint(6,22)):
            nx=T.get((prev,w)) if prev else None
            if nx and r.random()<0.85: nw=r.choices(list(nx),weights=list(nx.values()))[0]
            else:
                nx=G.get(w)
                if nx and r.random()<0.85: nw=r.choices(list(nx),weights=list(nx.values()))[0]
                else: nw=r.choice(V[:int(len(V)*r.random()**2)+1])
            prev,w=w,nw
            if w in '.!?': break
            out.append(w if w in ',;:' else ' '+w)
            if w not in ',;:': words.append(w)
        if not any(hash(tuple(words[i:i+6])) in S for i in range(len(words)-5)): break
    return ''.join(out).replace(' ,',',')+'.'
def para(V,G,k): return ' '.join(sentence(V,G) for _ in range(k))
code=['```bash\nnpm install --save-dev\nnpm run build\n```','```go\nfunc main() {\n\tfmt.Println("hello")\n}\n```','```python\nimport os\n\ndef main():\n    return 0\n```',
      '```js\nconst x = require("path");\nmodule.exports = { x };\n```','```json\n{\n  "name": "example",\n  "version": "1.0.0"\n}\n```','```sh\n$ go get -u ./...\n```']
def md_doc():
    o=[f"# {sentence(EW,EG)[:-1]}\n"]
    for _ in range(r.randint(2,5)):
        o.append(f"\n## {' '.join(r.choice(EW[:800]) for _ in range(r.randint(1,4))).capitalize()}\n\n{para(EW,EG,r.randint(1,4))}\n")
        k=r.random()
        if k<0.3: o.append('\n'+''.join(f"- [{r.choice(EW[:2000]).capitalize()}](https://github.com/{r.choice(EW[:3000])}/{r.choice(EW[:3000])}) - {sentence(EW,EG)}\n" for _ in range(r.randint(2,6))))
        elif k<0.5: o.append('\n'+r.choice(code)+'\n')
        elif k<0.65: o.append('\n| '+' | '.join(w.capitalize() for w in r.sample(EW[:500],3))+' |\n| --- | --- | --- |\n'+''.join('| '+' | '.join(f'`{r.choice(EW[:3000])}`' if j==0 else r.choice(EW[:3000]) for j in range(3))+' |\n' for _ in range(r.randint(2,5))))
        elif k<0.8: o.append('\n'+''.join(f"{i+1}. {sentence(EW,EG)}\n" for i in range(r.randint(2,5))))
        else: o.append(f"\n> **Note:** {sentence(EW,EG)}\n")
    return ''.join(o)
def tr_doc():
    o=[]
    if r.random()<0.4: o.append(f"## {' '.join(r.choice(TW[:800]) for _ in range(r.randint(1,4))).capitalize()}\n\n")
    o.append(para(TW,TG,r.randint(2,7))+'\n')
    if r.random()<0.3: o.append(''.join(f"- {sentence(TW,TG)}\n" for _ in range(r.randint(2,4))))
    return ''.join(o)
out=[];size=0
while size<n:
    x=(md_doc() if r.random()<(float(sys.argv[4]) if len(sys.argv)>4 else 0.5) else tr_doc())+'\n'; out.append(x); size+=len(x.encode())
s=''.join(out).encode()[:n]; s=s[:len(s.decode('utf-8','ignore').encode())]
Path(sys.argv[2]).write_bytes(s); print(len(s),'bayt')
