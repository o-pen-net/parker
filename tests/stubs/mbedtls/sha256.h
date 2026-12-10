// PC stand-in: mbedTLS's SHA-256 calls on top of OpenSSL's (tests only)
#pragma once
#include <openssl/sha.h>
typedef SHA256_CTX mbedtls_sha256_context;
inline void mbedtls_sha256_init(mbedtls_sha256_context *) {}
inline int mbedtls_sha256_starts(mbedtls_sha256_context *c, int) { return !SHA256_Init(c); }
inline int mbedtls_sha256_update(mbedtls_sha256_context *c, const unsigned char *d, size_t n) { return !SHA256_Update(c, d, n); }
inline int mbedtls_sha256_finish(mbedtls_sha256_context *c, unsigned char *out) { return !SHA256_Final(out, c); }
inline void mbedtls_sha256_free(mbedtls_sha256_context *) {}
