"""Tek paket, iki karar. Standart Python dışında bağımlılık yok."""
from teach import generate,sender,N,change_view,measure
from hashlib import sha256
seed=1
x,y,_,_=generate(seed,N)
packet=sender(x,seed,3)
print(f'Kaynak {len(x)} bayt. İlk paket {len(packet)} bayt.')
print('Paket SHA-256',sha256(packet).hexdigest())
for kind,description in [('one','tek kural'),('two','iki kural'),('independent','bağımsız değişimler')]:
    view=change_view(y,seed,29,kind)
    print(description)
    for learn in (False,True):
        missing,raw,examples,learned,rounds,redo,f,b,bpb,equal=measure(x,packet,view,learn)
        print(f"  {'örnekle öğren' if learn else 'topluca iste':<14}  "
              f"{f+b:4d} bayt   {raw:2d} kayıt alındı   {learned:2d} ek kayıt çözüldü   "
              f"{rounds} onarım turu   {'eşleşti' if equal else 'hata'}")
