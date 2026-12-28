#include "../msipkg/output.h"
typedef struct {
    void *multiple;
    D op, form, type;
    void *value;
} Trust;
typedef struct {
    D mask, mode, flags;
    Trust who;
} Rule;
_Static_assert(sizeof(Trust) == 32 && sizeof(Rule) == 48, "Win64 EXPLICIT_ACCESS_W");
API void BuildTrusteeWithSidW(Trust *, void *);
API void BuildTrusteeWithNameW(Trust *, const W *);
API void BuildExplicitAccessWithNameW(Rule *, const W *, D, D, D);
API void *GetTrusteeNameW(const Trust *);
API D GetTrusteeTypeW(const Trust *);
API D GetTrusteeFormW(const Trust *);
API void *GetMultipleTrusteeW(const Trust *);
API D GetMultipleTrusteeOperationW(const Trust *);
API D GetExplicitEntriesFromAclW(const void *, D *, Rule **);
API D SetEntriesInAclW(D, const Rule *, const void *, void **);
API int CreateWellKnownSid(D, const void *, void *, D *);
API int EqualSid(const void *, const void *);
API int IsValidAcl(const void *);
API int GetAce(const void *, D, void **);
API Q LocalFree(Q);
static D world[17], admins[17];
static void private_checks(void *acl) {
    Rule r;
    D n;
    Rule *rules = 0;
    void *out = 0, *out2 = 0;
    BuildExplicitAccessWithNameW(&r, L"Everyone", 4, 1, 0);
    CHECK(!SetEntriesInAclW(1, &r, acl, &out) && out != acl, 20);
    CHECK(!GetExplicitEntriesFromAclW(out, &n, &rules) && n == 2 && rules[1].mask == 5, 21);
    CHECK(!LocalFree((Q)rules), 22);
    r.mode = 3;
    r.mask = 4;
    CHECK(!SetEntriesInAclW(1, &r, out, &out2) && out2 != out, 23);
    CHECK(!GetExplicitEntriesFromAclW(out2, &n, &rules) && n == 3 && rules[0].mask == 4 &&
              rules[0].mode == 3 && rules[2].mask == 1,
          24);
    CHECK(!LocalFree((Q)rules) && !LocalFree((Q)out), 25);
    r.mode = 2;
    r.mask = 8;
    CHECK(!SetEntriesInAclW(1, &r, out2, &out), 26);
    CHECK(!GetExplicitEntriesFromAclW(out, &n, &rules) && n == 2 && rules[1].mask == 8, 27);
    CHECK(!LocalFree((Q)rules) && !LocalFree((Q)out2), 28);
    r.mode = 4;
    r.mask = 0;
    CHECK(!SetEntriesInAclW(1, &r, out, &out2), 29);
    CHECK(!GetExplicitEntriesFromAclW(out2, &n, &rules) && n == 1 &&
              EqualSid(rules[0].who.value, admins),
          30);
    CHECK(!LocalFree((Q)rules) && !LocalFree((Q)out) && !LocalFree((Q)out2), 31);
    out = 0;
    BuildExplicitAccessWithNameW(&r, L"BUILTIN\\Guests", 5, 1, 0);
    CHECK(!SetEntriesInAclW(1, &r, 0, &out) && IsValidAcl(out), 32);
    CHECK(!LocalFree((Q)out), 33);
    BuildTrusteeWithNameW(&r.who, L"InchikiMissingUser");
    out = 0;
    CHECK(SetEntriesInAclW(1, &r, acl, &out) == 1332 && !out, 34);
    r.who.multiple = &r.who;
    CHECK(SetEntriesInAclW(1, &r, acl, &out) == 50 && !out, 35);
    CHECK(SetEntriesInAclW(129, &r, acl, &out) == 50 && !out, 36);
}
void start(void) {
    D n = 68;
    CHECK(CreateWellKnownSid(1, 0, world, &n), 1);
    n = 68;
    CHECK(CreateWellKnownSid(26, 0, admins, &n), 2);
    Rule r;
    BuildExplicitAccessWithNameW(&r, L"Alias", 1, 1, 0);
    CHECK(r.mask == 1 && r.mode == 1 && !r.flags && GetTrusteeFormW(&r.who) == 1 &&
              same(GetTrusteeNameW(&r.who), L"Alias"),
          3);
    BuildTrusteeWithSidW(&r.who, world);
    CHECK(!GetTrusteeTypeW(&r.who) && !GetTrusteeFormW(&r.who) && GetTrusteeNameW(&r.who) == world,
          4);
    CHECK(!GetMultipleTrusteeW(&r.who) && !GetMultipleTrusteeOperationW(&r.who), 5);
    void *original = 0, *acl = 0;
    CHECK(!SetEntriesInAclW(1, &r, 0, &original) && IsValidAcl(original), 6);
    BuildTrusteeWithSidW(&r.who, admins);
    r.mask = 2;
    r.mode = 3;
    CHECK(!SetEntriesInAclW(1, &r, original, &acl) && acl != original && IsValidAcl(acl), 7);
    B *ace = 0;
    CHECK(GetAce(original, 0, (void **)&ace) && !ace[0] && EqualSid(ace + 8, world), 8);
    CHECK(GetAce(acl, 0, (void **)&ace) && ace[0] == 1 && EqualSid(ace + 8, admins), 9);
    Rule *rules = 0;
    CHECK(!GetExplicitEntriesFromAclW(acl, &n, &rules) && n == 2, 10);
    CHECK(rules[0].mode == 3 && rules[0].mask == 2 && !rules[0].who.form &&
              EqualSid(rules[0].who.value, admins),
          11);
    CHECK(rules[1].mode == 1 && rules[1].mask == 1 && !rules[1].who.form &&
              EqualSid(rules[1].who.value, world),
          12);
    append("count=");
    number(n);
    append(" modes=");
    number(rules[0].mode);
    append(",");
    number(rules[1].mode);
    CHECK(!LocalFree((Q)rules) && !LocalFree((Q)original), 13);
    if (private_profile())
        private_checks(acl);
    CHECK(!LocalFree((Q)acl), 14);
    finish(0);
}
