// Shim: OpenSSL SHA256 via libsodium (no system OpenSSL headers in this WSL).
#pragma once
#include <sodium.h>
inline unsigned char* SHA256(const unsigned char* d, size_t n, unsigned char* md) { crypto_hash_sha256(md, d, n); return md; }
