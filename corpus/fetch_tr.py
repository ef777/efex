import json,sys,urllib.request,urllib.parse,time
from concurrent.futures import ThreadPoolExecutor as P
def rows(ds,cfg,off):
    q=urllib.parse.urlencode(dict(dataset=ds,config=cfg,split='train',offset=off,length=100))
    for k in range(4):
        try:
            with urllib.request.urlopen('https://datasets-server.huggingface.co/rows?'+q,timeout=40) as f:
                return [r['row'] for r in json.load(f)['rows'] if not r.get('truncated_cells')]
        except Exception as e: err=e; time.sleep(1.5*(k+1))
    print('FAIL',cfg,off,err,file=sys.stderr); return []
jobs=[('wikimedia/wikipedia','20231101.tr',o) for o in range(0,520000,13000)]+\
     [('wikimedia/wikisource','20231201.tr',o) for o in range(0,4400,220)]
with P(6) as p: res=list(p.map(lambda a:rows(*a),jobs))
for name in ('wikipedia','wikisource'):
    d=[r for j,b in zip(jobs,res) if j[0].endswith(name) for r in b]
    json.dump(d,open(f'hf/{name}.json','w',encoding='utf-8'),ensure_ascii=False)
    print(name,len(d),sum(len(r['text'].encode()) for r in d))
