"""Küçük dosyalarda tüm olası bölünmeleri sayarak planlayıcıyı sınar."""
import random
from functools import lru_cache
import deney as d

def exhaustive(x):
    n = (len(x)+d.G-1)//d.G
    @lru_cache(maxsize=None)
    def cost(i,j):
        v = x[i*d.G:j*d.G]
        return 24+min(len(v),len(d.compress(v)),
                      len(d.compress(d.numbers(v,1))),
                      len(d.compress(d.numbers(v,2))))
    best, paths = 10**30, 0
    # Her iç sınırı var/yok olarak seç. İzinli olmayan atlamaları sona bırakma.
    for m in range(1<<(n-1)):
        cuts = [0]+[i for i in range(1,n) if m & (1<<(i-1))]+[n]
        edges = list(zip(cuts,cuts[1:]))
        if any(j-i not in {1,2,4,8,16} and j != n for i,j in edges):
            continue
        best = min(best,32+sum(cost(i,j) for i,j in edges))
        paths += 1
    return best, paths

def run():
    if not __debug__:
        raise SystemExit("Test için -O seçeneğini kaldırın.")
    r = random.Random(17)
    old = d.G
    d.G = 128
    cases = paths = 0
    try:
        for n in range(1,11):
            for v in (b"009\n010\n011\n", b"ABCD", b"\xff0\n"):
                x = (v*200)[:(n-1)*128]+r.randbytes(1+n*3)
                expect, p = exhaustive(x)
                enc = d.plan(x)
                assert len(enc) == expect and d.check(enc) == x
                paths += p
                cases += 1
    finally:
        d.G = old
    print("plans", cases, "paths", paths, "OK")
    for n in (1,2,3,255,256,257,65535,65536,65537,131071,131072,131073):
        x = (b"0009\xff\x00\r\n"+bytes(range(256)))*(1+n//264)
        x = x[:n]
        assert len(x)==n and d.check(d.plan(x))==x
    print("boundaries",12,"OK")

if __name__ == "__main__":
    run()
