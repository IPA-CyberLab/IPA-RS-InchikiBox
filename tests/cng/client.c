#include "api.h"
API int ReadFile(Q, void *, D, D *, void *);
API D GetLastError(void);
static B block[4096], object[1024], duplicate[1024];
static int equal(const B *a, const B *b) {
    for (D i = 0; i < 32; ++i)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static D property(Q provider, const W *name) {
    D size, value;
    CHECK(!BCryptGetProperty(provider, name, &value, sizeof(value), &size, 0) && size == 4, 11);
    return value;
}
// The private path also checks resource limits and failure atomicity. Invalid
// guest handles are deliberately confined to the in-tree implementation.
static void stream(void) {
    Q provider = 0, hash = 0, stale = 0;
    B digest[32];
    CHECK(BCryptOpenAlgorithmProvider(&provider, L"SHA256", 0, 8) == 0xc00000bb && !provider, 50);
    CHECK(BCryptOpenAlgorithmProvider(&provider, L"Unsupported", 0, 0) == 0xc00000bb && !provider,
          51);
    CHECK(!BCryptOpenAlgorithmProvider(&provider, L"SHA256", 0, 0), 52);
    D size = property(provider, L"ObjectLength"), used = 0;
    CHECK(size && size <= sizeof(object), 53);
    CHECK(BCryptCreateHash(provider, &hash, object, size - 1, 0, 0, 0) == 0xc0000023 && !hash, 54);
    CHECK(!BCryptCreateHash(provider, &stale, 0, 0, 0, 0, 0), 55);
    CHECK(!BCryptDestroyHash(stale), 56);
    CHECK(!BCryptCreateHash(provider, &hash, object, size, 0, 0, 0), 57);
    CHECK(hash != stale && BCryptHashData(stale, block, 1, 0) == 0xc0000008, 58);
    CHECK(BCryptCloseAlgorithmProvider(SHA256_HANDLE, 0) == 0xc0000008, 59);
    CHECK(!BCryptCloseAlgorithmProvider(provider, 0), 60);
    CHECK(BCryptGetProperty(provider, L"HashDigestLength", digest, 4, &used, 0) == 0xc0000008, 61);
    digest[0] = 0x53;
    CHECK(BCryptGetProperty(hash, L"HashDigestLength", digest, 3, &used, 0) == 0xc0000023 &&
              used == 4 && digest[0] == 0x53,
          62);
    CHECK(BCryptHashData(hash, block, 1, 1) == 0xc000000d, 63);
    CHECK(BCryptFinishHash(hash, digest, 31, 0) == 0xc000000d && digest[0] == 0x53, 64);
    CHECK(BCryptHashData(hash, block, 0x4000001, 0) == 0xc0000044, 65);
    Q input = GetStdHandle(-10);
    for (;;) {
        D bytes = 0;
        if (!ReadFile(input, block, sizeof(block), &bytes, 0)) {
            CHECK(GetLastError() == 109, 66);
            break;
        }
        if (!bytes)
            break;
        CHECK(bytes <= sizeof(block) && !BCryptHashData(hash, block, bytes, 0), 67);
    }
    CHECK(!BCryptFinishHash(hash, digest, 32, 0), 68);
    CHECK(BCryptHashData(hash, block, 1, 0) == 0xc0000008, 69);
    CHECK(!BCryptDestroyHash(hash) && BCryptDestroyHash(hash) == 0xc0000008, 70);
    digest_text(digest);
    finish(0);
}
void start(void) {
    if (private_profile())
        stream();
    Q provider, hash, copy, reuse;
    CHECK(!BCryptOpenAlgorithmProvider(&provider, L"SHA256", 0, 0), 10);
    CHECK(property(provider, L"HashDigestLength") == 32, 12);
    CHECK(property(provider, L"HashBlockLength") == 64, 13);
    D length = property(provider, L"ObjectLength");
    CHECK(length && length <= sizeof(object), 14);
    W name[16];
    D size = 0;
    CHECK(!BCryptGetProperty(provider, L"AlgorithmName", 0, 0, &size, 0) && size == 14, 15);
    CHECK(!BCryptGetProperty(provider, L"AlgorithmName", name, sizeof(name), &size, 0) &&
              size == 14 && same(name, L"SHA256"),
          16);
    CHECK(!BCryptCreateHash(provider, &hash, object, length, 0, 0, 0), 17);
    CHECK(!BCryptHashData(hash, (const B *)"ab", 2, 0), 18);
    CHECK(!BCryptDuplicateHash(hash, &copy, duplicate, length, 0), 19);
    CHECK(!BCryptHashData(hash, (const B *)"c", 1, 0), 20);
    CHECK(!BCryptHashData(copy, (const B *)"d", 1, 0), 21);
    B abc[32], abd[32], empty[32], test[32];
    CHECK(!BCryptFinishHash(hash, abc, 32, 0) && !BCryptDestroyHash(hash), 22);
    CHECK(!BCryptFinishHash(copy, abd, 32, 0) && !BCryptDestroyHash(copy), 23);
    CHECK(!BCryptHash(SHA256_HANDLE, 0, 0, (const B *)"abc", 3, test, 32) && equal(abc, test), 24);
    CHECK(!BCryptCreateHash(provider, &reuse, 0, 0, 0, 0, REUSABLE), 25);
    CHECK(!BCryptFinishHash(reuse, empty, 32, 0), 26);
    CHECK(!BCryptHashData(reuse, (const B *)"abd", 3, 0), 27);
    CHECK(!BCryptFinishHash(reuse, test, 32, 0) && equal(abd, test), 28);
    CHECK(!BCryptDestroyHash(reuse) && !BCryptCloseAlgorithmProvider(provider, 0), 29);
    append("SHA256 ");
    digest_text(abc);
    append(" ");
    digest_text(abd);
    append(" ");
    digest_text(empty);
    finish(0);
}
