/* Minimal minisign verifier (prehashed "ED" signatures, plus the trusted-comment global signature), on libsodium.
   minisign_verify <public key base64> <file> <file.minisig> -> exit 0 only if both signatures verify. */
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int b64(const char* s, unsigned char* out, size_t cap, size_t* n) { return sodium_base642bin(out, cap, s, strlen(s), NULL, n, NULL, sodium_base64_VARIANT_ORIGINAL); }
static char* line(FILE* f, char* b, int n) { if (!fgets(b, n, f)) return NULL; b[strcspn(b, "\r\n")] = 0; return b; }
int main(int c, char** v) {
    if (c != 4 || sodium_init() < 0) return 2; unsigned char pk[42], sig[74], gsig[64]; size_t n;
    if (b64(v[1], pk, sizeof pk, &n) || n != 42 || memcmp(pk, "Ed", 2)) { puts("bad public key"); return 1; }
    FILE* s = fopen(v[3], "rb"); char l1[512], l2[512], l3[1024], l4[512]; if (!s || !line(s, l1, 512) || !line(s, l2, 512) || !line(s, l3, 1024) || !line(s, l4, 512)) { puts("bad signature file"); return 1; } fclose(s);
    if (b64(l2, sig, sizeof sig, &n) || n != 74 || memcmp(sig, "ED", 2) || memcmp(sig + 2, pk + 2, 8)) { puts("unsupported signature or key id mismatch"); return 1; }
    FILE* f = fopen(v[2], "rb"); if (!f) return 1; crypto_generichash_state st; crypto_generichash_init(&st, NULL, 0, 64); unsigned char buf[65536]; size_t k;
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) crypto_generichash_update(&st, buf, k); fclose(f); unsigned char h[64]; crypto_generichash_final(&st, h, 64);
    if (crypto_sign_verify_detached(sig + 10, h, 64, pk + 10)) { puts("FILE SIGNATURE INVALID"); return 1; }
    const char* tc = "trusted comment: "; if (strncmp(l3, tc, strlen(tc))) { puts("no trusted comment"); return 1; }
    if (b64(l4, gsig, sizeof gsig, &n) || n != 64) { puts("bad global signature"); return 1; }
    size_t tl = strlen(l3 + strlen(tc)); unsigned char* m = malloc(64 + tl); memcpy(m, sig + 10, 64); memcpy(m + 64, l3 + strlen(tc), tl);
    if (crypto_sign_verify_detached(gsig, m, 64 + tl, pk + 10)) { puts("TRUSTED COMMENT SIGNATURE INVALID"); return 1; }
    printf("signature OK: %s\n", l3 + strlen(tc)); return 0; }
