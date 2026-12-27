"""S3 receiver that solves shared changes from the first packet instead of asking for an example record.

Idea. Each S3 label is a GF(2)-linear function of the record bytes. The receiver's unknown per record is only about
log2(1530) = 10.6 bits (meter, temperature, state), so a 24-bit label leaves about 13 spare bits per record. A change
shared by many stale records (a common per-digit shift, or a common new value, in one digit field) costs only ~17 bits
once, so the spare bits of a few records already pin it down: the receiver searches for it jointly, with no request.
Records that no shared change explains get a few more label bytes (not a 96-byte raw record), enough to make a
per-record search over the same change family unique. Only what is still unexplained is fetched raw, with the
example-learning step of teach.py as the last resort. A final SHA-256 check, then the per-row CRC audit of
independent.py, then a full resend guard every delivery.

The receiver never sees X. Its prior knowledge: the volatile fields (M, T, STATE) and their candidate sets, as in
states.options, plus one change family: inside one run of decimal digits of the old record, a window of at most 5
digits changes. It does not know which field, which records, how many groups or what values.
"""
import hashlib, math, random, sys, zlib
from collections import defaultdict
import numpy as np

sys.path.insert(0, sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('-') else '../calisma')
from states import make_basis, B, N, HEAD, rows, check  # noqa: E402

M48 = (1 << 48) - 1
WMAX = 5
_tables = {}


def ext_basis(seed, i):
    """Label bytes 3..5: an independent public basis, so a receiver can ask for more bits of the same record."""
    r = random.Random(f"S3X-ext:{seed}:{i}")
    return [[r.getrandbits(24) for _ in range(8)] for _ in range(B)]


def tables(seed, i):
    """T[j][b]: 48-bit label contribution of byte value b at offset j (low 24 bits = the S3P1 label)."""
    k = (seed, i)
    if k not in _tables:
        lo, hi = np.array(make_basis(seed, i), dtype=np.uint64), np.array(ext_basis(seed, i), dtype=np.uint64)
        col = lo | (hi << np.uint64(24))  # (96, 8)
        bits = ((np.arange(256)[:, None] >> np.arange(8)[None, :]) & 1).astype(bool)  # (256, 8)
        T = np.zeros((B, 256), dtype=np.uint64)
        for b in range(8):
            T ^= np.where(bits[None, :, b], col[:, b][:, None], np.uint64(0))
        _tables[k] = T
    return _tables[k]


def label48(T, row):
    return int(np.bitwise_xor.reduce(T[np.arange(B), np.frombuffer(row, dtype=np.uint8)]))


def sender_bytes(x, seed, i, lo, hi):
    """Label bytes [lo, hi) of record i (the sender side; needs only x and the public seed)."""
    return (label48(tables(seed, i), rows(x)[i]) >> (8 * lo)) & ((1 << (8 * (hi - lo))) - 1)


class Row:
    """Receiver state for one record: the old view, volatile candidates and the change windows."""

    def __init__(self, seed, i, old):
        self.i, self.old = i, old
        T = self.T = tables(seed, i)
        m, t, s = old.index(b'M=') + 2, old.index(b'T=') + 2, old.index(b'STATE=') + 6
        self.vol = [(m, 8), (t, 4), (s, 4)]
        M, Tv = int(old[m:m + 8]), int(old[t:t + 4])
        vals = [[f'{M + j:08}'.encode() for j in range(1, 31)], [f'{Tv + j:04}'.encode() for j in range(-8, 9)],
                [b'OPEN', b'PLAN', b'DONE']]
        self.vals = vals
        base = label48(T, old)

        def deltas(k, vs):
            cur = np.bitwise_xor.reduce(T[np.arange(k, k + len(vs[0])), np.frombuffer(old[k:k + len(vs[0])], np.uint8)])
            return np.array([int(np.bitwise_xor.reduce(T[np.arange(k, k + len(v)), np.frombuffer(v, np.uint8)])) ^ int(cur)
                             for v in vs], dtype=np.uint64)

        a, b, c = deltas(m, vals[0]), deltas(t, vals[1]), deltas(s, vals[2])
        self.cand = (np.uint64(base) ^ a[:, None, None] ^ b[None, :, None] ^ c[None, None, :]).reshape(-1)  # 1530
        self._win = None

    @property
    def windows(self):
        if self._win is None:
            self._win = self._make_windows()
        return self._win

    @property
    def hyp(self):
        return 1530 * (1 + sum(len(D) for _, _, D in self.windows))

    def _make_windows(self):
        old, T = self.old, self.T
        busy = set()
        for k, n in self.vol:
            busy.update(range(k, k + n))
        runs, j = [], 0
        while j < B:
            if 48 <= old[j] <= 57 and j not in busy:
                e = j
                while e < B and 48 <= old[e] <= 57 and e not in busy:
                    e += 1
                runs.append((j, e - j)); j = e
            else:
                j += 1
        wins = []  # (offset, length, D array over 10^len new-digit tuples)
        for o, n in runs:
            ln = min(n, WMAX)
            for p in range(o, o + n - ln + 1):
                D = np.zeros(1, dtype=np.uint64)
                for k in range(ln):
                    d = T[p + k, 48:58] ^ T[p + k, old[p + k]]
                    D = (D[:, None] ^ d[None, :]).reshape(-1)
                wins.append((p, ln, D))
        return wins

    def digits(self, code, ln):
        return [(code // 10 ** (ln - 1 - k)) % 10 for k in range(ln)]

    def build(self, c, win=None):
        row = bytearray(self.old)
        if win:
            p, ln, code = win
            row[p:p + ln] = bytes(48 + d for d in self.digits(code, ln))
        im, r = divmod(int(c), 51); it, ic = divmod(r, 3)
        for (k, _), v in zip(self.vol, (self.vals[0][im], self.vals[1][it], self.vals[2][ic])):
            row[k:k + len(v)] = v
        return bytes(row)

    def base_matches(self, want, mask):
        return np.nonzero((self.cand & np.uint64(mask)) == np.uint64(want & mask))[0]

    def window_matches(self, want, mask):
        """All (offset, length, new-digit code, candidate) that reproduce the known label bits."""
        mk = np.uint64(mask)
        tgt = (self.cand ^ np.uint64(want)) & mk
        order = np.argsort(tgt); st = tgt[order]
        out = []
        for p, ln, D in self.windows:
            Dm = D & mk
            pos = np.searchsorted(st, Dm)
            ok = np.nonzero((pos < len(st)) & (st[np.minimum(pos, len(st) - 1)] == Dm))[0]
            for v in ok:
                k = pos[v]
                while k < len(st) and st[k] == Dm[v]:
                    out.append((p, ln, int(v), int(order[k]))); k += 1
        return out


def support_threshold(holes, p, keys, target=1e-3):
    """Smallest s with keys * P(Binomial(holes, p) >= s) < target: chance support for a wrong shared change."""
    for s in range(2, holes + 2):
        tail = sum(math.comb(holes, j) * p ** j * (1 - p) ** (holes - j) for j in range(s, holes + 1))
        if keys * tail < target:
            return s
    return holes + 1


def receive(x, packet, prior, joint=True, ext=True, learn=True, log=None):
    """Run one transaction. Returns a dict of traffic and what each stage resolved. x is used only by the sender."""
    magic, n, size, width, ver, seed, zero, goal = HEAD.unpack_from(packet)
    check((magic, size, ver, zero) == (b'S3P1', B, 1, 0) and n == len(prior) and len(packet) == 56 + N * width)
    olds = rows(prior); src = rows(x)
    want = [int.from_bytes(packet[56 + width * i:56 + width * (i + 1)], 'little') for i in range(N)]
    known = [8 * width] * N
    R = [Row(seed, i, olds[i]) for i in range(N)]
    out = [None] * N
    st = dict(fw=len(packet), bw=0, rounds=0, base=0, joint=0, groups=0, ext_rows=0, ext_bytes=0, ext_solved=0,
              raw=0, learned=0, audit=0, full=0)
    based = []
    for r in R:
        mm = r.base_matches(want[r.i], (1 << known[r.i]) - 1)
        if len(mm) == 1:
            out[r.i] = r.build(mm[0]); st['base'] += 1; based.append(r.i)
    holes = [i for i in range(N) if out[i] is None]
    # 1) joint search for shared changes, no traffic
    found = []
    if joint and holes:
        while True:
            hs = [i for i in holes if out[i] is None]
            if len(hs) < 2:
                break
            sup = defaultdict(set); per = defaultdict(lambda: defaultdict(list))
            nkeys = 0
            for i in hs:
                r = R[i]
                if len(r.base_matches(want[i], (1 << known[i]) - 1)):
                    continue  # ambiguous but possibly unchanged: leave it to more label bits
                nkeys += sum(len(D) for _, _, D in r.windows)
                for p, ln, code, c in r.window_matches(want[i], (1 << known[i]) - 1):
                    new = r.digits(code, ln); old = [r.old[p + k] - 48 for k in range(ln)]
                    shift = sum(((a - b) % 10) * 10 ** (ln - 1 - k) for k, (a, b) in enumerate(zip(new, old)))
                    for key in (('s', p, ln, shift), ('v', p, ln, code)):
                        if key[0] == 's' and shift == 0:
                            continue
                        sup[key].add(i); per[key][i].append((code, c))
            if not sup:
                break
            pr = 1530 / 2 ** min(known[i] for i in hs)
            need = support_threshold(len(hs), pr, max(1, 2 * nkeys // max(1, len(hs))))
            strong = [k for k in sup if len(sup[k]) >= need]
            if not strong:
                break
            # a record is accepted only if all strong changes together lead it to one row; a record that two
            # different changes explain differently is ambiguous and goes to the extra-bits step
            cand_rows = defaultdict(set)
            for k in strong:
                for i, lst in per[k].items():
                    for code, c in lst:
                        cand_rows[i].add(R[i].build(c, (k[1], k[2], code)))
            got = 0
            for i, rs in cand_rows.items():
                if len(rs) == 1:
                    out[i] = rs.pop(); got += 1
            groups = {frozenset(sup[k]) for k in strong}
            found.extend(strong)
            if log is not None:
                log.append(('joint', len(strong), need, got))
            if not got:
                break
            st['joint'] += got; st['groups'] += len(groups)
    # A stale record can match a wrong volatile candidate by chance (p = 1530 / 2^bits) and be accepted in the base
    # step. Once a shared change is known, any base-accepted record that the change also explains is ambiguous: send
    # it to the extra-bits step instead of trusting it.
    for key in found:
        kind, p, ln, code = key
        for i in based:
            if out[i] is None:
                continue
            old = R[i].old
            if any(not 48 <= old[p + k] <= 57 for k in range(ln)) or any(a < p + ln and p < a + n for a, n in R[i].vol):
                continue
            dg = R[i].digits(code, ln)
            new = dg if kind == 'v' else [(old[p + k] - 48 + dg[k]) % 10 for k in range(ln)]
            var = bytearray(old); var[p:p + ln] = bytes(48 + d for d in new)
            if bytes(var) != old and len(Row(seed, i, bytes(var)).base_matches(want[i], (1 << known[i]) - 1)):
                out[i] = None; holes.append(i); st['base'] -= 1; st['recheck'] = st.get('recheck', 0) + 1
    # 2) more label bits for what is left (same family, per record)
    def more_bits(left):
        worst = max(R[i].hyp for i in left)
        tot = min(6, max(width + 1, math.ceil((math.log2(worst) + 10) / 8)))  # chance match < ~2^-10 per record
        left = [i for i in left if known[i] < 8 * tot]
        if not left:
            return
        k = tot - min(known[i] for i in left) // 8  # one length for the whole request
        st['bw'] += 4 + (N + 7) // 8 + 1; st['fw'] += 4 + k * len(left); st['rounds'] += 1
        st['ext_rows'] += len(left); st['ext_bytes'] = max(st['ext_bytes'], k)
        for i in left:
            lo = known[i] // 8
            want[i] |= sender_bytes(x, seed, i, lo, tot) << (8 * lo); known[i] = 8 * tot
            r = R[i]; mask = (1 << known[i]) - 1
            res = {r.build(c) for c in r.base_matches(want[i], mask)}
            res |= {r.build(c, (p, ln, code)) for p, ln, code, c in r.window_matches(want[i], mask)}
            if len(res) == 1:
                out[i] = res.pop(); st['ext_solved'] += 1
            else:
                out[i] = None

    left = [i for i in holes if out[i] is None]
    if ext and left:
        more_bits(left)
    # 3) raw records, learning a shift from the first one (teach.shift_rule) while it pays
    def raw_stage():
      left = [i for i in range(N) if out[i] is None]
      examples = 0; can = learn
      while left:
          active = can and examples < 2 and len(left) > 1
          ids = left[:1] if active else left
          st['bw'] += 4 + (N + 7) // 8; st['fw'] += 4 + B * len(ids); st['rounds'] += 1; st['raw'] += len(ids)
          for i in ids:
              out[i] = src[i]
          gain = 0
          if active:
              examples += 1
              rule = shift_rule(olds[ids[0]], out[ids[0]])
              if rule:
                  for i in left[1:]:
                      row = bytearray(olds[i]); okr = True
                      for p, d in rule:
                          if not 48 <= row[p] <= 57:
                              okr = False; break
                          row[p] = 48 + (row[p] - 48 + d) % 10
                      if not okr:
                          continue
                      rr = Row(seed, i, bytes(row)); mm = rr.base_matches(want[i], (1 << known[i]) - 1)
                      if len(mm) == 1:
                          out[i] = rr.build(mm[0]); gain += 1
              st['learned'] += gain
          can = can and gain >= 2
          left = [i for i in left if out[i] is None]

    raw_stage()
    if st['rounds'] == 0:
        st['bw'] += 4 + (N + 7) // 8  # acknowledgement bitmap, as in S3P1
    ok = lambda: hashlib.sha256(b''.join(out)).digest() == goal
    fail = not ok()
    if st['rounds'] or fail:
        st['bw'] += 4
    if fail and ext:
        # cheap audit: one more label byte for every record accepted on the first packet's bits alone; a wrong
        # acceptance survives it with probability 1/256 and is then solved like any other open record
        sus = [i for i in range(N) if known[i] == 8 * width]
        st['bw'] += 4 + (N + 7) // 8 + 1; st['fw'] += 4 + len(sus); st['rounds'] += 1; st['audit'] = 1
        bad = []
        for i in sus:
            want[i] |= sender_bytes(x, seed, i, width, width + 1) << (8 * width); known[i] += 8
            if label48(R[i].T, out[i]) & ((1 << known[i]) - 1) != want[i]:
                out[i] = None; bad.append(i)
        if bad:
            more_bits(bad); raw_stage()
        fail = not ok()
        st['bw'] += 4
    if fail:  # per-row CRC audit (independent.py --repair), then full resend
        chk = bytes(zlib.crc32(s) & 255 for s in src)
        ids = [i for i in range(N) if zlib.crc32(out[i]) & 255 != chk[i]]
        st['fw'] += 4 + N + 4 + B * len(ids); st['bw'] += 4 + (N + 7) // 8 + 4; st['audit'] += 2
        for i in ids:
            out[i] = src[i]
        if not ok():
            st['fw'] += 4 + len(x); st['bw'] += 4; st['full'] = 1; out = list(src)
    check(b''.join(out) == x)
    st['total'] = st['fw'] + st['bw']
    return st


def shift_rule(old, observed):
    free = set()
    for key, n in [(b';M=', 8), (b';T=', 4), (b';STATE=', 4)]:
        k = old.index(key) + len(key); free.update(range(k, k + n))
    rule = []
    for i, (a, b) in enumerate(zip(old, observed)):
        if i in free or a == b:
            continue
        if not (48 <= a <= 57 and 48 <= b <= 57):
            return ()
        rule.append((i, (b - a) % 10))
    return tuple(rule)
