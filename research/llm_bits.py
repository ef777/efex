"""llm_bits.py MODEL_DIR files... : ideal code length of each file under a causal language model (teacher forcing).
Byte-level BPE is lossless, so coding the token sequence codes the file. Long files go in windows of W tokens; every
window after the first keeps the last C tokens of the previous one as context, and only its new tokens are counted.
The first token is charged log2(vocab). Prints bytes, bits per byte and tokens per second. Ideal size only: a real
codec must also make encoder and decoder compute bit-identical probabilities (same code path, same threads)."""
import sys, time, math
sys.modules["pandas"] = None  # the installed pandas is built for another numpy; transformers works without it
import torch
from transformers import AutoModelForCausalLM, AutoTokenizer
torch.set_num_threads(4)
d = sys.argv[1]; W, C = 1024, 256
tok = AutoTokenizer.from_pretrained(d); m = AutoModelForCausalLM.from_pretrained(d, torch_dtype=torch.float32); m.eval()
import os
QB, QG = int(os.environ.get('QUANT', '0')), int(os.environ.get('QGROUP', '0'))  # fake quantization: QB-bit symmetric, per row or per group of QG
if QB:
    with torch.no_grad():
        for n, w in m.named_parameters():
            if w.dim() != 2: continue
            g = w.view(-1, QG) if QG else w; L = 2 ** (QB - 1) - 1
            sc = g.abs().amax(1, keepdim=True).clamp_min(1e-12) / L; g.copy_((g / sc).round().clamp(-L, L) * sc)
    print(f'quant {QB} bit, group {QG or "row"}', flush=True)
V = m.config.vocab_size; TB = TN = 0; TT = 0.0
for f in sys.argv[2:]:
    x = open(f, 'rb').read(); ids = tok(x.decode('utf-8'), add_special_tokens=False)['input_ids']
    assert tok.decode(ids).encode('utf-8') == x, 'tokenizer round trip'
    bits = math.log2(V); t0 = time.perf_counter(); pos = 1
    with torch.no_grad():
        while pos < len(ids):
            a = max(0, pos - C); b = min(len(ids), a + W); seq = torch.tensor([ids[a:b]])
            lp = torch.log_softmax(m(seq).logits[0].float(), -1)
            for i in range(pos, b): bits -= lp[i - a - 1, ids[i]].item() / math.log(2)
            pos = b
    t = time.perf_counter() - t0; TB += bits / 8; TN += len(x); TT += t
    print(f'{f.replace(chr(92), "/").split("/")[-1]:32s} {len(x):8d} B {len(ids):7d} tok  ideal {bits / 8:9.0f} B  {bits / len(x):.3f} bpb  {len(ids) / t:6.1f} tok/s', flush=True)
print(f'TOPLAM {TN} B -> {TB:.0f} B ({8 * TB / TN:.3f} bpb), {TN / TT / 1e3:.2f} KB/s')
