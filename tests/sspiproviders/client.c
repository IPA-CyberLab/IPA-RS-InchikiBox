// Offline denial tests. No secrets, network requests or real provider.
#include "../msipkg/output.h"
typedef struct {
    D flags;
    W version, rpc;
    D maximum;
    void *name, *comment;
} Package;
_Static_assert(sizeof(Package) == 32 && __builtin_offsetof(Package, name) == 16,
               "SecPkgInfoA/W 64-bit ABI");
API D EnumerateSecurityPackagesW(D *, Package **);
API D EnumerateSecurityPackagesA(D *, Package **);
API D AcquireCredentialsHandleW(void *, const W *, D, void *, void *, void *, void *, Q *, Q *);
API D AcquireCredentialsHandleA(void *, const char *, D, void *, void *, void *, void *, Q *, Q *);
API D FreeContextBuffer(void *);
void start(void) {
    D na = 0, nw = 0;
    Package *a = 0, *w = 0;
    CHECK(!EnumerateSecurityPackagesW(&nw, &w) && nw == 3 && w, 2);
    CHECK(!EnumerateSecurityPackagesA(&na, &a) && nw == na && a && w != a, 3);
    CHECK(EnumerateSecurityPackagesW(0, &w) && EnumerateSecurityPackagesA(&na, 0), 4);
    D seen = 0;
    for (D i = 0; i < na; ++i) {
        const char *name = a[i].name;
        const W *wide = w[i].name;
        CHECK(name && wide && name[0] && a[i].maximum == w[i].maximum, 5);
        CHECK(a[i].rpc == w[i].rpc && a[i].rpc < 32 && a[i].flags == w[i].flags, 6);
        seen |= 1u << a[i].rpc;
        D j = 0;
        while (name[j]) {
            CHECK(j < 32 && name[j] == wide[j], 7);
            ++j;
        }
        CHECK(!wide[j] && a[i].comment && w[i].comment, 8);
        // The caller receives no credentials, even for a catalogued package.
        Q cred[2] = {31, 32}, expires = 33;
        CHECK(AcquireCredentialsHandleW(0, wide, 2, 0, 0, 0, 0, cred, &expires) == 0x80090302, 9);
        CHECK(AcquireCredentialsHandleA(0, name, 2, 0, 0, 0, 0, cred, &expires) == 0x80090302, 10);
        CHECK(cred[0] == 31 && cred[1] == 32 && expires == 33, 11);
    }
    CHECK(seen == ((1u << 9) | (1u << 10) | (1u << 16)), 12);
    CHECK(FreeContextBuffer(a[0].name) && FreeContextBuffer(w + 1), 13);
    CHECK(!FreeContextBuffer(a) && !FreeContextBuffer(w), 14);
    CHECK(AcquireCredentialsHandleA(0, "Unknown-IBX", 2, 0, 0, 0, 0, 0, 0) == 0x80090305, 15);
    append("packages=3 credentials=unavailable");
    finish(0);
}
