"""Açık depolardan Markdown indirir. Depolar train/dev/test'e bütün olarak ayrılır."""
import tarfile,urllib.request,ssl,certifi
from concurrent.futures import ThreadPoolExecutor as P
from pathlib import Path
R={'train':['dotnet/docs.tr-tr','rust-lang/book','kubernetes/community','github/gitignore','microsoft/TypeScript-Handbook','donnemartin/system-design-primer','reactjs/tr.react.dev','vuejs/docs'],
   'dev':['nodejs/nodejs.org','golang/wiki','MicrosoftDocs/visualstudio-docs.tr-tr','ripienaar/free-for-dev'],
   'test':['MicrosoftDocs/sql-docs.tr-tr','facebook/docusaurus','progit/progit','jlevy/the-art-of-command-line','django/deps','laravel/docs','EbookFoundation/free-programming-books']}
out=Path('corpus/dl/md'); CAP=12<<20
def one(a):
    s,r=a; n=k=0; d=[]
    for br in('HEAD',):
        try:
            q=urllib.request.urlopen(f'https://codeload.github.com/{r}/tar.gz/{br}',timeout=30,context=ssl.create_default_context(cafile=certifi.where())); t=tarfile.open(fileobj=q,mode='r|gz')
            for m in t:
                if m.isfile() and m.name.lower().endswith(('.md','.markdown','.mdx')) and 1500<m.size<200000:
                    b=t.extractfile(m).read(); d.append((m.name.split('/',1)[1],b)); n+=len(b)
                    if n>CAP: break
        except Exception as e: return f'{s} {r} HATA {e} ({n})' if not d else save(s,r,d,n)
    return save(s,r,d,n)
def save(s,r,d,n):
    o=out/s/r.replace('/','__'); o.mkdir(parents=True,exist_ok=True)
    for i,(p,b) in enumerate(d): (o/f'{i:05d}.md').write_bytes(b)
    return f'{s} {r} {len(d)} dosya {n} bayt'
with P(8) as p:
    for l in p.map(one,[(s,r) for s in R for r in R[s]]): print(l,flush=True)
