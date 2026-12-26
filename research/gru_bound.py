"""Çınar-Z3 için üst sınır deneyi: bayt başına güncellenen kayan noktalı GRU'yu yalnız train kümesinde eğitir,
dev dosyaları için bit başına logit yazar. Kullanım: gru_bound.py <gizli> <gömme> <saniye> <çıktı klasörü>"""
import sys,time,numpy as np,torch,torch.nn as nn
from pathlib import Path
H,E,T,out=int(sys.argv[1]),int(sys.argv[2]),float(sys.argv[3]),Path(sys.argv[4]); out.mkdir(parents=True,exist_ok=True)
torch.set_num_threads(2); torch.manual_seed(1)
tr=np.concatenate([np.fromfile(f'corpus/train/{f}',np.uint8) for f in('tr_wikipedia.txt','tr_wikisource.txt','msgs.txt')]); tr=torch.from_numpy(tr.copy()).long()
class N(nn.Module):
    def __init__(s): super().__init__(); s.e=nn.Embedding(256,E); s.g=nn.GRU(E,H,batch_first=True); s.o=nn.Linear(H,255)
    def forward(s,x,h=None): y,h=s.g(s.e(x),h); return s.o(y),h
m=N(); npar=sum(p.numel() for p in m.parameters()); opt=torch.optim.Adam(m.parameters(),4e-3)
sh=torch.arange(7,-1,-1)
def path(t): bits=(t[...,None]>>sh)&1; node=((t[...,None]|256)>>(sh+1))-1; return node,bits.float()     # ikili ağaçtaki 8 düğüm
B,L=64,96; pos=torch.randint(0,len(tr)-1,(B,)); h=None; t0=time.time(); k=0; av=None
while (el:=time.time()-t0)<T:
    for g in opt.param_groups: g['lr']=4e-3*(1-el/T)+1e-4
    if k%40==0: pos=torch.randint(0,len(tr)-41*L,(B,)); h=None
    x=torch.stack([tr[p:p+L+1] for p in pos]); pos+=L
    y,h=m(x[:,:-1],h); h=h.detach(); node,bits=path(x[:,1:])
    loss=nn.functional.binary_cross_entropy_with_logits(y.gather(2,node),bits)*8
    opt.zero_grad(); loss.backward(); nn.utils.clip_grad_norm_(m.parameters(),1.); opt.step(); v=loss.item()/np.log(2); av=v if av is None else .98*av+.02*v; k+=1
print(f'H {H} parametre {npar} adim {k} egitim bit/bayt {av:.3f}',flush=True)
with torch.no_grad():
    for f in sys.argv[5:]:
        d=torch.from_numpy(np.fromfile(f,np.uint8).copy()).long()[:262144]; x=torch.cat([torch.tensor([10]),d[:-1]]); z=[];h=None
        for a in range(0,len(x),4096):
            y,h=m(x[None,a:a+4096],h); node,bits=path(d[a:a+4096]); z.append(y[0].gather(1,node))
        z=torch.cat(z); _,b=path(d); bpc=nn.functional.binary_cross_entropy_with_logits(z,b).item()*8/np.log(2)
        (z*256).round().clamp(-2047,2047).short().numpy().tofile(out/(Path(f).name+'.ext')); print(Path(f).name,len(d),f'yalniz GRU bit/bayt {bpc:.3f}',flush=True)
