// PC stand-in: mbedTLS's SHA-256 calls on top of OpenSSL's (tests only)
#pragma once
#include <openssl/sha.h>
typedef SHA256_CTX mbedtls_sha256_context;
inline void mbedtls_sha256_init(mbedtls_sha256_context *) {}
inline int mbedtls_sha256_starts(mbedtls_sha256_context *c, int) { return !SHA256_Init(c); }
inline int mbedtls_sha256_update(mbedtls_sha256_context *c, const unsigned char *d, size_t n) { return !SHA256_Update(c, d, n); }
inline void (*stub_after_sha)(unsigned char *) = nullptr;
inline int mbedtls_sha256_finish(mbedtls_sha256_context *c, unsigned char *out) {
  if (!SHA256_Final(out, c)) return 1;
  if (stub_after_sha) stub_after_sha(out);
  return 0;
}
inline void mbedtls_sha256_free(mbedtls_sha256_context *) {}
