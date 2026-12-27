"""llm_mix.py MODEL_DIR file cmx_probs.bin : ideal code length when a causal LM and CMX are mixed byte by byte.

The token sequence is coded as bytes plus "token ends here" flags. With the vocabulary sorted by byte string, the tokens
that extend a prefix form one contiguous range, so with S = cumulative sum of token probabilities in that order:
    mass(prefix)        = sum of p(t) over tokens starting with prefix          (a range sum of S)
    p_LM(b | prefix)    = mass(prefix + b) / (mass(prefix) - p(prefix as a token))
    p(end | prefix)     = p(prefix as a token) / mass(prefix)
The product of all byte and flag probabilities of a token is exactly p(token), so the LM alone costs what token coding
costs. Each byte is then coded with q = w p_LM + (1 - w) p_CMX, where p_CMX is CMX's probability of the same byte given
all earlier bytes, and w = sigmoid(u[k]) is learned online (k = byte position inside the token, capped); flags use the LM.
Prints the LM alone, CMX alone and the mixture. With a 4th argument, also writes the LM's probability of every bit
(given the bits before it in the byte, the token prefix and "token goes on") as i16 stretch, 256 per nat, for
research/extlab.cpp, which gives it to CMX's mixer as one more input; the flags are then still coded by the LM."""
import sys, math, bisect, time
sys.modules["pandas"] = None
import numpy as np, torch
from transformers import AutoModelForCausalLM, AutoTokenizer
from transformers.models.gpt2.tokenization_gpt2 import bytes_to_unicode
torch.set_num_threads(4)
d, f, cf = sys.argv[1:4]; ext_out = sys.argv[4] if len(sys.argv) > 4 else None; EXT = []; W, C, ETA, KMAX = 1024, 256, 0.02, 4
tok = AutoTokenizer.from_pretrained(d); m = AutoModelForCausalLM.from_pretrained(d, torch_dtype=torch.float32); m.eval()
dec = {v: k for k, v in bytes_to_unicode().items()}
V = m.config.vocab_size; tb = []
for i in range(V):
    s = tok.convert_ids_to_tokens(i)
    try: tb.append(bytes(dec[c] for c in s) if s is not None and i < len(tok) and not (s.startswith('<|') and s.endswith('|>')) else None)
    except KeyError: tb.append(None)
valid = np.array([b is not None and len(b) > 0 for b in tb])
order = sorted([i for i in range(V) if valid[i]], key=lambda i: tb[i]); perm = np.array(order); sb = [tb[i] for i in order]
L = max(len(b) for b in sb); Bk = np.full((len(sb), L + 1), 256, dtype=np.int16)
for j, b in enumerate(sb): Bk[j, :len(b)] = np.frombuffer(b, dtype=np.uint8)
def rng(prefix):  # [lo, hi) of tokens in sorted order that start with prefix
    lo = bisect.bisect_left(sb, prefix); hi = bisect.bisect_left(sb, prefix + b'\xff' * (L + 1)); return lo, hi
x = open(f, 'rb').read(); ids = tok(x.decode('utf-8'), add_special_tokens=False)['input_ids']; assert tok.decode(ids).encode('utf-8') == x
pc = np.fromfile(cf, dtype=np.float64); assert len(pc) == len(x)
u = np.zeros(KMAX + 1); lm_bits = cm_bits = mix_bits = flag_bits = 0.0; pos_b = 0; t0 = time.perf_counter()
lm_bits += math.log2(V); first = tb[ids[0]]  # first token: uniform, its bytes coded by CMX alone in the mixture too
for k in range(len(first)): cm_bits -= math.log2(pc[k]); mix_bits -= math.log2(pc[k])
mix_bits += 0; pos_b = len(first); mixed_first = True
with torch.no_grad():
    pos = 1
    while pos < len(ids):
        a = max(0, pos - C); b = min(len(ids), a + W); lg = m(torch.tensor([ids[a:b]])).logits[0]
        for i in range(pos, b):
            p = torch.softmax(lg[i - a - 1].double(), -1).numpy(); ps = p[perm]; ps = ps / ps.sum(); S = np.concatenate([[0.0], np.cumsum(ps)])
            t = tb[ids[i]]; lo, hi = 0, len(sb); prefix = b''
            for k, byte in enumerate(t):
                mass = S[hi] - S[lo]; exact = 0.0
                if k > 0:
                    e_lo, _ = rng(prefix); exact = ps[e_lo] if e_lo < len(sb) and sb[e_lo] == prefix else 0.0
                    flag_bits -= math.log2(max((mass - exact) / mass, 1e-300))          # "token goes on"
                if ext_out is not None:
                    cm = np.bincount(Bk[lo:hi, k].astype(np.int64), weights=ps[lo:hi], minlength=257)[:256]
                    for j in range(8):
                        hi_bits = byte >> (8 - j); sel = (np.arange(256) >> (8 - j)) == hi_bits
                        one = cm[sel & (((np.arange(256) >> (7 - j)) & 1) == 1)].sum(); tot = cm[sel].sum()
                        q1 = min(max(one / tot if tot > 0 else 0.5, 1e-6), 1 - 1e-6); EXT.append(int(max(-2047, min(2047, round(256 * math.log(q1 / (1 - q1)))))))
                nlo, nhi = rng(prefix + bytes([byte])); pl = (S[nhi] - S[nlo]) / max(mass - exact, 1e-300)
                pcm = pc[pos_b]; kk = min(k, KMAX); w = 1 / (1 + math.exp(-u[kk])); q = w * pl + (1 - w) * pcm
                lm_bits -= math.log2(max(pl, 1e-300)); cm_bits -= math.log2(pcm); mix_bits -= math.log2(q)
                u[kk] += ETA * (pl - pcm) / q * w * (1 - w) * 8
                lo, hi, prefix, pos_b = nlo, nhi, prefix + bytes([byte]), pos_b + 1
            mass = S[hi] - S[lo]; e_lo, _ = rng(prefix); exact = ps[e_lo] if sb[e_lo] == prefix else 0.0
            flag_bits -= math.log2(max(exact / mass, 1e-300))                                     # "token ends"
        pos = b
assert pos_b == len(x)
if ext_out is not None:
    E0 = [0] * (8 * len(first)); np.array(E0 + EXT, dtype=np.int16).tofile(ext_out); assert len(E0) + len(EXT) == 8 * len(x)
lm_total = lm_bits + flag_bits; mix_total = mix_bits + flag_bits
print(f'{f.replace(chr(92), "/").split("/")[-1]}: {len(x)} B | LM {lm_total / 8:.0f} B (bayt {lm_bits / 8:.0f} + bayrak {flag_bits / 8:.0f}) | CMX {cm_bits / 8:.0f} B | karisim {mix_total / 8:.0f} B | w {[round(1 / (1 + math.exp(-z)), 2) for z in u]} | {time.perf_counter() - t0:.0f} s')
