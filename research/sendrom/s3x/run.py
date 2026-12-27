"""python run.py PKG seeds kinds widths -> CSV on stdout. Compares teach.measure (P0 bulk, P1 one example) with the
joint receiver on the same first packet. PKG is the folder with the original experiment code."""
import csv, sys, hashlib
from concurrent.futures import ProcessPoolExecutor
PKG = sys.argv[1]; sys.path.insert(0, PKG)
import joint  # noqa
from teach import measure, sender, generate  # noqa
from views import other_view  # noqa
PSEED = 3141592653


def one(a):
    seed, kind, width, stale = a
    x, y, _, _ = generate(seed, 144)
    prior = y if stale == 0 else other_view(y, seed, kind, stale)
    packet = sender(x, PSEED, width)
    row = dict(seed=seed, kind=kind, stale=stale, width=width * 8, packet=hashlib.sha256(packet).hexdigest()[:16])
    if width == 3:
        for pol in (0, 1):
            m = measure(x, packet, prior, pol, True)
            row[f'P{pol}'] = m[6] + m[7]
    for name, kw in (('J', {}), ('Jnoext', dict(ext=False)), ('Jnojoint', dict(joint=False))):
        st = joint.receive(x, packet, prior, **kw)
        row[name] = st['total']
        if name == 'J':
            row.update({k: st.get(k, 0) for k in ('base', 'joint', 'groups', 'ext_rows', 'ext_bytes', 'ext_solved', 'raw', 'recheck',
                                           'learned', 'rounds', 'audit', 'full')})
    return row


if __name__ == '__main__':
    lo, hi = map(int, sys.argv[2].split('-')); kinds = sys.argv[3].split(','); widths = [int(w) for w in sys.argv[4].split(',')]
    jobs = [(s, k, w, 0 if k == 'clean' else 29) for s in range(lo, hi + 1) for k in kinds for w in widths]
    keys = ['seed', 'kind', 'stale', 'width', 'packet', 'P0', 'P1', 'J', 'Jnoext', 'Jnojoint', 'base', 'joint', 'groups',
            'ext_rows', 'ext_bytes', 'ext_solved', 'raw', 'recheck', 'learned', 'rounds', 'audit', 'full']
    w = csv.DictWriter(sys.stdout, keys, lineterminator='\n'); w.writeheader()
    with ProcessPoolExecutor(int(sys.argv[5]) if len(sys.argv) > 5 else 2) as ex:
        for r in ex.map(one, jobs):
            w.writerow(r); sys.stdout.flush()
