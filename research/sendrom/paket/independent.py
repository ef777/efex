"""Vary simulated input sources, keep a single public projection seed. No fitting."""
from teach import change_view, measure, sender, N, generate
import csv,sys,hashlib
repair=sys.argv[1:]==["--repair"]
w=csv.writer(sys.stdout,lineterminator='\n')
w.writerow('seed,packet_sha256,kind,stale,adaptive,holes,raw,examples,learned,rounds,full_retry,forward,back,bpb,equal'.split(',')+(['audit_fw','audit_bw','patched'] if repair else [])+['packet_seed'])
packet_seed=3141592653
for seed in range(101,201 if repair else 151):
    x,y,_,_=generate(seed,N)
    packet=sender(x,packet_seed,3)
    for kind in ('one','two','independent'):
        prior=change_view(y,seed,29,kind)
        for policy in [0,1]:
            w.writerow([seed,hashlib.sha256(packet).hexdigest(),kind,29,policy,*measure(x,packet,prior,policy,repair),packet_seed])
