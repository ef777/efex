"""Stale-history generators. one/two/independent come unchanged from teach.change_view. The others are new
conditions the joint receiver was not designed on: other fields, a common new value, mixed groups, carries, and
changes outside its family (two fields at once, a non-digit change)."""
import random
from teach import change_view
from states import B, N


def field_pos(row, key):
    return row.index(key) + len(key)


def other_view(y, seed, kind, count=29):
    if kind in ('one', 'two', 'independent'):
        return change_view(y, seed, count, kind)
    r = random.Random(77000 + seed); sel = r.sample(range(N), count); d = bytearray(y)
    dig = lambda n: [r.randrange(10) for _ in range(n)]

    def shift(i, key, n, delta):
        p = i * B + field_pos(d[i * B:i * B + B], key)
        for j in range(n):
            d[p + j] = 48 + (d[p + j] - 48 + delta[j]) % 10

    if kind == 'one_P':      # common per-digit shift of the 3-digit slot
        dl = dig(3); dl[0] = dl[0] or 1
        for i in sel: shift(i, b';P=', 3, dl)
    elif kind == 'one_D':    # common shift of the 2-digit day
        dl = [r.randrange(1, 10), r.randrange(10)]
        for i in sel: shift(i, b';D=', 2, dl)
    elif kind == 'set_S':    # site merge: all stale records had their site code replaced by the same value
        v = f'{r.randrange(100000):05d}'.encode()
        for i in sel:
            p = i * B + field_pos(d[i * B:i * B + B], b';S='); d[p:p + 5] = v
    elif kind == 'mix':      # three shared shifts of sizes 12, 8, 5 and 4 independent ones
        groups = [dig(5) for _ in range(3)]
        for k, i in enumerate(sel):
            g = 0 if k < 12 else 1 if k < 20 else 2 if k < 25 else None
            shift(i, b';S=', 5, groups[g] if g is not None else dig(5))
    elif kind == 'arith':    # common arithmetic offset with carries: per-digit shifts differ between records
        k0 = r.randrange(1, 5000)
        for i in sel:
            p = i * B + field_pos(d[i * B:i * B + B], b';S=')
            d[p:p + 5] = f'{(int(d[p:p + 5]) + k0) % 100000:05d}'.encode()
    elif kind == 'two_fields':  # one shared change spanning S and P: outside the one-window family
        a, b = dig(5), dig(3); a[0] = a[0] or 1; b[0] = b[0] or 1
        for i in sel: shift(i, b';S=', 5, a); shift(i, b';P=', 3, b)
    elif kind == 'hex':      # a hex unit id letter changed: not a digit change at all
        for i in sel:
            p = i * B + field_pos(d[i * B:i * B + B], b'U=')
            d[p] = ord('A') + (d[p] - ord('A') + 1) % 6 if d[p] >= ord('A') else ord('A')
    else:
        raise ValueError(kind)
    return bytes(d)
