#include "../msipkg/output.h"
API int CreateWellKnownSid(D, const void *, void *, D *);
API int IsWellKnownSid(const void *, D);
API int EqualSid(const void *, const void *);
API D GetSidLengthRequired(B);
API int InitializeSid(void *, const B *, B);
API int AllocateAndInitializeSid(const B *, B, D, D, D, D, D, D, D, D, void **);
API void *FreeSid(void *);
API int CopySid(D, void *, const void *);
API D GetLengthSid(const void *);
API int IsValidSid(const void *);
API D *GetSidSubAuthority(void *, D);
API B *GetSidSubAuthorityCount(void *);
API B *GetSidIdentifierAuthority(void *);
API int ConvertSidToStringSidW(const void *, W **);
API int ConvertStringSidToSidW(const W *, void **);
API int LookupAccountNameW(const W *, const W *, void *, D *, W *, D *, D *);
API int LookupAccountSidW(const W *, const void *, W *, D *, W *, D *, D *);
API Q LocalFree(Q);
API D GetLastError(void);
API int GetComputerNameW(W *, D *);
// No changes to real accounts. The comparison uses only built-in group
// identifiers. Our private profile additionally exercises the guest name.
static D first[18], second[18];
static B nt[] = {0, 0, 0, 0, 0, 5};
static W name[128], domain[128], host[128];
static void field(const char *label, D value) {
    append(label);
    number(value);
}
static void local_checks(void) {
    D n = sizeof(first), d = 128, use = 0, h = 128;
    CHECK(GetComputerNameW(host, &h), 31);
    CHECK(LookupAccountNameW(0, L".\\Guest", first, &n, domain, &d, &use) && use == 1 &&
              same(host, domain) && d == h && IsWellKnownSid(first, 39),
          32);
    D count = 128;
    d = 128;
    CHECK(LookupAccountSidW(host, first, name, &count, domain, &d, &use) && same(name, L"Guest") &&
              count == 5,
          33);
    CHECK(!LookupAccountNameW(L"outside", L"Guest", second, &n, domain, &d, &use) &&
              GetLastError() == 50,
          34);
    CHECK(!LookupAccountNameW(0, L"other\\Guest", second, &n, domain, &d, &use) &&
              GetLastError() == 1332,
          35);
    void *s = 0;
    CHECK(!ConvertStringSidToSidW(L"S-1-5-4294967296", &s) && GetLastError() == 1337 && !s, 36);
    CHECK(!ConvertStringSidToSidW(L"S-1-5-1-", &s) && !s, 37);
    CHECK(!ConvertStringSidToSidW(L"S-1-5-1-1-1-1-1-1-1-1-1-1-1-1-1-1-1-1", &s) && !s, 38);
    CHECK(ConvertStringSidToSidW(L"S-1-0x123456789abc-0-4294967295", &s), 39);
    W *t = 0;
    CHECK(ConvertSidToStringSidW(s, &t) && same(t, L"S-1-0x123456789abc-0-4294967295") &&
              !LocalFree((Q)t) && !LocalFree((Q)s),
          40);
    CHECK(!CopySid(4, second, first) && GetLastError() == 122, 41);
    *((B *)first + 1) = 16;
    CHECK(!IsValidSid(first), 42);
    for (D i = 0; i <= 15; i++) {
        CHECK(InitializeSid(first, nt, i) && GetLengthSid(first) == 8 + 4 * i &&
                  *GetSidSubAuthorityCount(first) == i,
              43);
        for (D j = 0; j < i; j++)
            *GetSidSubAuthority(first, j) = j;
        CHECK(CopySid(sizeof(second), second, first) && EqualSid(first, second), 44);
    }
}
void start(void) {
    D bytes = 0;
    int ok = CreateWellKnownSid(26, 0, 0, &bytes);
    D e = GetLastError();
    field("probe=", ok);
    field(",", e);
    field(",", bytes);
    bytes = sizeof(first);
    CHECK(CreateWellKnownSid(26, 0, first, &bytes) && IsValidSid(first) &&
              IsWellKnownSid(first, 26) && !IsWellKnownSid(first, 27),
          10);
    CHECK(GetLengthSid(first) == 16 && GetSidLengthRequired(2) == 16, 11);
    CHECK(*GetSidSubAuthorityCount(first) == 2 && *GetSidSubAuthority(first, 0) == 32 &&
              *GetSidSubAuthority(first, 1) == 544 && GetSidIdentifierAuthority(first)[5] == 5,
          12);
    W *text = 0;
    CHECK(ConvertSidToStringSidW(first, &text) && same(text, L"S-1-5-32-544"), 13);
    CHECK(!LocalFree((Q)text), 14);
    CHECK(InitializeSid(second, nt, 2), 15);
    *GetSidSubAuthority(second, 0) = 32;
    *GetSidSubAuthority(second, 1) = 544;
    CHECK(EqualSid(first, second), 16);
    void *s = 0;
    CHECK(AllocateAndInitializeSid(nt, 2, 32, 545, 0, 0, 0, 0, 0, 0, &s), 17);
    CHECK(!EqualSid(first, s) && CopySid(sizeof(second), second, s) && EqualSid(s, second), 18);
    CHECK(!FreeSid(s), 19);
    CHECK(ConvertStringSidToSidW(L"BU", &s) && EqualSid(s, second) && !LocalFree((Q)s), 20);
    D n = 0, d = 0, use = 0;
    CHECK(!LookupAccountSidW(0, first, 0, &n, 0, &d, &use) && GetLastError() == 122 && n && d, 21);
    D before = n, scope = d;
    n = d = 128;
    CHECK(LookupAccountSidW(0, first, name, &n, domain, &d, &use), 22);
    field(" group=", use);
    field(",", before == n + 1);
    field(",", scope == d + 1);
    bytes = sizeof(second);
    d = 128;
    CHECK(LookupAccountNameW(0, name, second, &bytes, domain, &d, &use) && EqualSid(first, second),
          23);
    field(" name=", bytes);
    field(",", d + 1 == scope);
    if (private_profile())
        local_checks();
    finish(0);
}
