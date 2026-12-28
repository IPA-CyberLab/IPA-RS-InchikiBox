#include "../msipkg/output.h"
API D BCryptOpenAlgorithmProvider(Q *, const W *, const W *, D);
API D BCryptCloseAlgorithmProvider(Q, D);
API D BCryptGetProperty(Q, const W *, void *, D, D *, D);
API D BCryptCreateHash(Q, Q *, B *, D, const B *, D, D);
API D BCryptHashData(Q, const B *, D, D);
API D BCryptFinishHash(Q, B *, D, D);
API D BCryptDuplicateHash(Q, Q *, B *, D, D);
API D BCryptDestroyHash(Q);
API D BCryptHash(Q, const B *, D, const B *, D, B *, D);
enum { SHA256_HANDLE = 0x41, REUSABLE = 0x20 };
static void digest_text(const B *digest) {
    static const char hex[] = "0123456789abcdef";
    CHECK(sizeof(out) - pos >= 64, 89);
    for (D i = 0; i < 32; ++i) {
        out[pos++] = hex[digest[i] >> 4];
        out[pos++] = hex[digest[i] & 15];
    }
}
