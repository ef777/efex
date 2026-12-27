"""Share of held-out 32-byte shingles (every 16th position) that also occur in the training text."""
import sys, glob
tr = b''.join(open(f, 'rb').read() for f in sys.argv[1].split(','))
H = set(hash(tr[i:i + 32]) for i in range(0, len(tr) - 32))
for d in sys.argv[2:]:
    tot = hit = 0; worst = []
    for f in sorted(glob.glob(d + '/*')):
        x = open(f, 'rb').read(); n = h = 0
        for i in range(0, len(x) - 32, 16): n += 1; h += hash(x[i:i + 32]) in H
        tot += n; hit += h; worst.append((h / max(n, 1), f))
    worst.sort(reverse=True); print(d, f'{100 * hit / max(tot, 1):.2f}% ortak', 'en kotu:', [(round(a, 2), b.split("/")[-1]) for a, b in worst[:3]])
