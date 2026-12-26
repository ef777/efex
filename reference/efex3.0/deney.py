# Python 3.12, zstandard==0.25.0. Yalnızca kendi ürettiği örnekler için.
# Kullanım: python deney.py EFEX2_MIMARI.md [--native ./cm7]
# Bu bir ölçüm aracı. Güvenilmeyen arşivleri açmak için kullanmayın.
import argparse
import hashlib
import math
import random
import re
import struct
import subprocess
import sys
import zlib
from pathlib import Path
import zstandard as z
from bisect import bisect_right


# Tamsayı olasılık tabloları. Ölçüm sonundaki H0 hesabı kodlama yoluna girmez.
def lg(n):
    return (n**256).bit_length()-1

L = [lg(2*n+1) for n in range(256)]
T = [lg(2*k+1)-lg(8191-2*k) for k in range(1,4095)]
S = [1+bisect_right(T, z) for z in range(-3072,3073)]
U = (1<<32)-1

def cm(src, n=None):
    """n verilirse çöz, aksi takdirde kodla. Küçük test girdileri içindir."""
    enc = n is None
    if enc:
        n = len(src)
    assert enc or len(src) >= 4
    lo, hi, code, pos = 0, U, int.from_bytes(src[:4],"big"), 4
    out = bytearray()
    hist = 0
    masks = [(1 << (8*d))-1 for d in (0,1,2,3,4,6,8)]
    tabs = [{} for _ in masks]
    w = [600]*len(masks)
    for i in range(n):
        base = [hist & m for m in masks]
        hashes = [v*0x9e3779b97f4a7c15 for v in base]

        pfx = 1
        for k in range(7,-1,-1):
            keys = [(v<<8)+pfx for v in base]
            off = pfx*0xd6e8feb86659fd93
            idx = keys[:2]+[((v+off)>>46)&262143 for v in hashes[2:]]
            states = []
            for j, t in enumerate(tabs):
                tag, a, b = t.get(idx[j], (-1,0,0))
                states.append((a,b) if tag == keys[j] else (0,0))
            z = [L[b]-L[a] for a,b in states]
            logit = sum(x*y for x,y in zip(z,w))//4096
            q = S[min(6144, max(0, logit+3072))]
            mid = lo + (((hi-lo)*q) >> 12)
            y = ((src[i]>>k)&1) if enc else int(code<=mid)
            if y:
                hi = mid
            else:
                lo = mid+1
            while (lo^hi) < 1<<24:
                if enc:
                    out.append(lo>>24)
                else:
                    code = ((code<<8)&U) | src[pos]
                    pos += 1
                lo, hi = (lo<<8)&U, ((hi<<8)&U)|255
            err = 4096*y-q
            for j,(a,b) in enumerate(states):
                a, b = a+1-y, b+y
                if max(a,b) == 256:
                    a,b = (a+1)//2,(b+1)//2
                tabs[j][idx[j]] = keys[j],a,b
                w[j] = min(32768,max(-32768,w[j]+((err*z[j]+8192)//16384)))
            pfx = pfx*2+y
        hist = ((hist<<8) | (pfx-256)) & masks[-1]
        if not enc:
            out.append(pfx-256)
    if enc:
        out.extend(lo.to_bytes(4,"big"))
    else:
        assert pos==len(src) and code==lo
    return bytes(out)


G = 65536
H = struct.Struct("<4sBBHQIIII")
E = struct.Struct("<QQIB3s")
crc = zlib.crc32
compress = z.ZstdCompressor(level=19, write_checksum=False,
                             write_content_size=True, threads=0).compress
decompress = z.ZstdDecompressor().decompress

def numbers(x, order=2):
    s, r = bytearray(), bytearray()
    a, b = [0]*64, [0]*64
    j = pos = 0
    for m in re.finditer(rb"[0-9]+|\xff|\n", x):
        s.extend(x[pos:m.start()])
        t, pos = m.group(), m.end()
        if t == b"\n":
            j = 0
            s.extend(t)
        elif t == b"\xff":
            s.extend(b"\xff\x00")
        elif len(t) > 9 or j == 64:
            s.extend(t)
        else:
            s.extend((255, len(t)))
            v = int(t)
            e = v - b[j] - (order-1)*(b[j]-a[j])
            a[j], b[j] = b[j], v
            j += 1
            u = 2*e if e >= 0 else -2*e-1
            while u >= 128:
                r.append(128 | (u & 127))
                u >>= 7
            r.append(u)
    s.extend(x[pos:])
    return struct.pack("<I", len(s)) + s + r

def restore(t, order=2):
    end = 4 + struct.unpack_from("<I", t)[0]
    x = bytearray()
    a, b = [0]*64, [0]*64
    j, i, p = 0, 4, end
    while i < end:
        c = t[i]
        i += 1
        if c != 255:
            x.append(c)
            if c == 10:
                j = 0
            continue
        w = t[i]
        i += 1
        if w == 0:
            x.append(255)
            continue
        u = 0
        for k in range(5):
            c = t[p]
            p += 1
            u |= (c & 127) << (7*k)
            if c < 128:
                break
        v = b[j] + (order-1)*(b[j]-a[j]) + ((u >> 1) ^ -(u & 1))
        a[j], b[j] = b[j], v
        j += 1
        x.extend(str(v).zfill(w).encode("ascii"))
    assert i == end and p == len(t)
    return bytes(x)

def header(kind, x, idx=b""):
    h = H.pack(b"EFX3", 1, kind, 0, len(x), len(idx)//E.size,
               crc(x), crc(idx), 0)
    return h[:28] + struct.pack("<I", crc(h[:28]))

def plan(x, order=2, cm_full=None):
    n = (len(x) + G-1)//G
    assert n > 0
    dp, pred = [0] + [10**30]*n, [None]*(n+1)
    for i in range(n):
        for k in (1, 2, 4, 8, 16):
            j = min(i+k, n)
            v = x[i*G:j*G]
            opts = [v, compress(v)]
            if order:
                opts.append(compress(numbers(v, 1)))
            if order == 2:
                opts.append(compress(numbers(v, 2)))
            if cm_full is not None and i == 0 and j == n and k <= 16:
                assert len(opts) == 4
                opts.append(cm_full)
            mode, body = min(enumerate(opts), key=lambda m: len(m[1]))
            cost = dp[i] + E.size + len(body)
            if cost < dp[j]:
                dp[j], pred[j] = cost, (i, mode, body, crc(v))
            if j == n:
                break
    path = []
    while n:
        n, mode, body, check = pred[n]
        path.append((n*G, mode, body, check))
    idx, payload = bytearray(), bytearray()
    for start, mode, body, check in reversed(path):
        idx.extend(E.pack(start, len(payload), check, mode, bytes(3)))
        payload.extend(body)
    assert len(idx)+len(payload) == dp[-1]
    return header(2, x, idx)+idx+payload

def check(y):
    """Kendi oluşturduğumuz akışları geri oku. Üretim ayrıştırıcısı değildir."""
    magic, ver, kind, flags, size, n, cs, ic, hc = H.unpack_from(y)
    assert (magic, ver, flags) == (b"EFX3", 1, 0) and crc(y[:28]) == hc
    idx, data = y[32:32+24*n], y[32+24*n:]
    assert crc(idx) == ic
    if kind == 2:
        x = bytearray()
        rows = list(E.iter_unpack(idx))
        for i, (start, p, ck, m, _) in enumerate(rows):
            q = rows[i+1][1] if i+1 < n else len(data)
            v = data[p:q]
            if m == 4:
                assert n == 1
                v = cm(v, size)
            elif m:
                v = decompress(v, allow_extra_data=False)
                if m in (2, 3):
                    v = restore(v, m-1)
            assert len(x) == start and crc(v) == ck
            x.extend(v)
    else:
        x = data if kind == 0 else decompress(data, allow_extra_data=False)
    assert len(x) == size and crc(x) == cs
    return bytes(x)

native = None

def checked_cm(x):
    y = cm(x)
    if native:
        other = subprocess.run([native], input=x, stdout=subprocess.PIPE,
                               timeout=60, check=True).stdout
        assert y == other, "C++ ve Python baytları ayrıştı"
    return y

def report(name, x):
    raw, one = header(0, x)+x, header(1, x)+compress(x)
    c = checked_cm(x) if len(x) <= 2*G else None
    if c is not None:
        print("cm bytes", len(c), "crc", hex(crc(c)), flush=True)
    a, b = plan(x, 0), plan(x, 2, c)
    for f in (raw, one, a, b):
        assert check(f) == x
    best = min((raw, one, b), key=len)
    assert len(b) <= len(a)
    assert len(best) <= 32+min(len(x),len(one)-32)
    print(name, len(x), len(one)-32, len(a), len(b), len(best), best[5],
          [m for _,_,_,m,_ in E.iter_unpack(b[32:32+24*H.unpack_from(b)[5]])])

def main():
    global native
    if not __debug__:
        raise SystemExit("Testleri etkinleştirmek için -O seçeneğini kaldırın.")
    cli = argparse.ArgumentParser(description="EFEX 3 sıkıştırma deneyi")
    cli.add_argument("dosya", type=Path, help="1 B ile 1 MiB arası yerel girdi")
    cli.add_argument("--native", type=Path, help="Derlediğiniz cm7 programı")
    opts = cli.parse_args()
    native = str(opts.native.resolve()) if opts.native else None
    with opts.dosya.open("rb") as f:
        doc = f.read((1<<20)+1)
    if not 1 <= len(doc) <= (1<<20):
        raise SystemExit("1 B ile 1 MiB arası bir girdi seçin.")
    print("Python", sys.version.split()[0], "Girdi SHA-256", hashlib.sha256(doc).hexdigest())
    print("ad N zstd19 dizin-0 dizin-tam seçilen tür dizin-kipleri")
    r = random.Random(42)
    rows = b"".join((f"{i:07d};{700000000+5*i};{20+i//120:04d};"
                     f"{300+(i%7):03d}\r\n").encode() for i in range(12000))
    u = r.randbytes(65536)
    mix = rows[:4*G] + u + doc + rows[:2*G]
    noise = random.Random(1024)
    log = b"".join((f"{i:07d};{700000000+5*i+noise.randrange(-2,3)};"
                    f"{2300+noise.randrange(-40,41):04d};"
                    f"{noise.randrange(1000):03d}\r\n").encode()
                    for i in range(12000))
    for name, x in [("md", doc), ("sensor", rows), ("random", u), ("log", log),
                    ("mix", mix), ("flat", bytes(range(256))*256)]:
        report(name, x)
        parts = [numbers(x, d) for d in (1, 2)]
        assert all(restore(t, d) == x for d,t in enumerate(parts, 1))
        print("one segment payload z/d1/d2", len(compress(x)),
              *(len(compress(t)) for t in parts))
    dup = r.randbytes(1<<20)
    z1, z2 = len(compress(dup)), len(compress(dup*2))
    print("repeat", 2*z1, z2, 2*z1-z2)
    for x in [b"", b"\xff009\r\n001\n", b"9 "*65, b"1234567890",
              bytes(range(256)), rows, doc]:
        for d in (1,2):
            assert restore(numbers(x,d),d) == x
    for i in range(2000):
        x = r.randbytes(i % 513)
        for d in (1,2):
            assert restore(numbers(x,d),d) == x
    print("D1, D2 ok", 2007, "each")
    vals = {min(32767,x+1) for x in range(-32768,32768)}
    print("sat", len(vals), "of", 65536)
    print("wrap", len({(x+1) % 65536 for x in range(65536)}))
    print("vec", numbers(b"007\n009\n011\n").hex(), header(0,b"abc").hex())
    print("H0", -sum((1/256)*math.log2(1/256) for _ in range(256)))
    print("zstd", z.__version__, z.ZSTD_VERSION)
    for x in [b"", b"abc", b"\xff", bytes(range(256)),
              "Çınar, ısı ve İŞ".encode(), r.randbytes(4096)]:
        y = checked_cm(x)
        assert cm(y, len(x)) == x
        print("CM", len(x), len(y), hex(crc(y)), y[:12].hex())

    print("OK", "Python + C++" if native else "Python")

if __name__ == "__main__":
    main()
