// SSPI package discovery only. Never acquire an identity or send a token.
#include "../msipkg/output.h"
typedef struct {
    D flags;
    W version, rpc;
    D maximum;
    void *name, *comment;
} Package;
_Static_assert(sizeof(Package) == 32 && __builtin_offsetof(Package, name) == 16,
               "SecPkgInfoA/W 64-bit ABI");
API D QuerySecurityPackageInfoW(const W *, Package **);
API D QuerySecurityPackageInfoA(const char *, Package **);
API D FreeContextBuffer(void *);
static void inspect(const char *name, const W *wide) {
    Package *a = 0, *w = 0;
    CHECK(!QuerySecurityPackageInfoW(wide, &w) && w && w->name && w->comment, 2);
    CHECK(!QuerySecurityPackageInfoA(name, &a) && a && a->name && a->comment, 3);
    CHECK(a != w && a->version == w->version && a->rpc == w->rpc &&
          a->flags == w->flags && a->maximum == w->maximum && a->maximum, 4);
    const char *n = a->name;
    const W *u = w->name;
    D i = 0;
    while (name[i]) {
        CHECK(n[i] == name[i] && u[i] == name[i], 5);
        ++i;
    }
    CHECK(!n[i] && !u[i], 6);
    append(name);
    append("=");
    number(w->version);
    append("/");
    number(w->rpc);
    append("/");
    number(w->maximum);
    append("/");
    number(w->flags);
    append(" ");
    CHECK(!FreeContextBuffer(w), 7);
    CHECK(n[0] == name[0] && !FreeContextBuffer(a), 8);
}
void start(void) {
    inspect("Negotiate", L"Negotiate");
    inspect("NTLM", L"NTLM");
    inspect("Kerberos", L"Kerberos");
    Package *bad = 0;
    D status = QuerySecurityPackageInfoW(L"IBX-Missing-Package-7125", &bad);
    CHECK(status && status == QuerySecurityPackageInfoA("IBX-Missing-Package-7125", &bad), 9);
    append("unknown=");
    number(status);
    if (private_profile()) {
        Package *p = 0;
        CHECK(!QuerySecurityPackageInfoW(L"nEgOtIaTe", &p) && p, 10);
        CHECK(FreeContextBuffer((B *)p + 1) && FreeContextBuffer(&p), 11);
        CHECK(!FreeContextBuffer(p) && FreeContextBuffer(p), 12);
        CHECK(QuerySecurityPackageInfoA("", &p) && QuerySecurityPackageInfoA(0, &p), 13);
        CHECK(QuerySecurityPackageInfoW(L"NTLM", 0), 14);
        append(" scoped");
    }
    finish(0);
}
