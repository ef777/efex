import csv, sys, statistics as S
from collections import defaultdict
for fn in sys.argv[1:]:
    R = list(csv.DictReader(open(fn)))
    g = defaultdict(list)
    for r in R: g[(r['kind'], r['width'])].append(r)
    print(f"\n{fn}: {len(R)} aktarim")
    print(f"{'kosul':12} bit  n    P0      P1      J    J-ekbitsiz J-ortaksiz  J<P1  J>P1 audit full maks_J")
    for (k, w), rs in sorted(g.items(), key=lambda a: (a[0][0], -int(a[0][1]))):
        f = lambda c: f"{S.mean(int(r[c]) for r in rs):7.1f}" if rs[0][c] else "      -"
        better = sum(int(r['J']) < int(r['P1']) for r in rs) if rs[0]['P1'] else '-'
        worse = sum(int(r['J']) > int(r['P1']) for r in rs) if rs[0]['P1'] else '-'
        print(f"{k:12} {w:3} {len(rs):3} {f('P0')} {f('P1')} {f('J')}   {f('Jnoext')}    {f('Jnojoint')}  {better:>4} {worse:>5} {sum(int(r['audit'])>0 for r in rs):4} {sum(int(r['full']) for r in rs):4} {max(int(r['J']) for r in rs):6}")
