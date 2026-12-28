#include "../msipkg/output.h"
API int ConvertStringSecurityDescriptorToSecurityDescriptorW(const W *, D, void **, D *);
API int ConvertSecurityDescriptorToStringSecurityDescriptorW(const void *, D, D, W **, D *);
API int GetSecurityDescriptorControl(const void *, W *, D *);
API int GetSecurityDescriptorDacl(const void *, D *, void **, D *);
API int GetSecurityDescriptorSacl(const void *, D *, void **, D *);
API int GetSecurityDescriptorOwner(const void *, void **, D *);
API int GetSecurityDescriptorGroup(const void *, void **, D *);
API D GetSecurityDescriptorLength(const void *);
API int IsValidSecurityDescriptor(const void *);
API int IsWellKnownSid(const void *, D);
API int GetAce(const void *, D, void **);
API Q LocalFree(Q);
API D GetLastError(void);
typedef struct {
    B type, flags;
    W size;
    D mask;
    B sid[68];
} Entry;
static int parse(const W *text, void **p, D *size) {
    return ConvertStringSecurityDescriptorToSecurityDescriptorW(text, 1, p, size);
}
static void rejects(const W *text) {
    void *sd = 0;
    D n = 99;
    CHECK(!parse(text, &sd, &n) && GetLastError() && !sd && n == 99, 30);
}
static void roundtrip(const W *s, D parts) {
    void *sd = 0;
    W *out = 0;
    D n = 0;
    CHECK(parse(s, &sd, &n) && IsValidSecurityDescriptor(sd) &&
              n == GetSecurityDescriptorLength(sd),
          31);
    CHECK(ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, 1, parts, &out, &n) &&
              same(s, out),
          32);
    CHECK(!LocalFree((Q)out) && !LocalFree((Q)sd), 33);
}
static void special(void) {
    roundtrip(L"D:", 4);
    roundtrip(L"D:NO_ACCESS_CONTROL", 4);
    roundtrip(L"O:S-1-5-111-222-333G:BUD:PAI(A;CI;FA;;;SY)(A;ID;0x123abc;;;WD)", 7);
    roundtrip(L"S:AI(AU;SAFA;FR;;;WD)(ML;;NW;;;ME)", 24);
    void *sd = 0, *p = 0;
    Entry *e = 0;
    D present, def;
    CHECK(parse(L"S:(ML;;NWNRNX;;;ME)", &sd, 0) &&
              GetSecurityDescriptorSacl(sd, &present, &p, &def) && present && !def,
          34);
    CHECK(GetAce(p, 0, (void **)&e) && e->type == 17 && e->mask == 7 && IsWellKnownSid(e->sid, 67),
          35);
    CHECK(!LocalFree((Q)sd), 36);
    rejects(L"O:SYG:BAO:SY");
    rejects(L"D:(A;;GA;;;WD)(D;;GR;;;ZZ)");
    rejects(L"D:(A;;GR;;;WD");
    rejects(L"D:(D;;;GA;;;WD)");
    rejects(L"D:(A;;0x100000000;;;WD)");
    rejects(L"D:(A;;FA;abcd;;WD)");
    rejects(L"D:(AU;SA;KA;;;SY)");
    rejects(L"S:(ML;;NW;;;WD)");
    rejects(L"S:(ML;;0x8;;;ME)");
    rejects(L"D:(XA;;GA;;;WD;(x))");
    rejects(L"D:NO_ACCESS_CONTROL(A;;GA;;;WD)");
}
void start(void) {
    static const W text[] = L"O:SYG:BAD:P(D;;GW;;;BG)(A;OICI;GR;;;WD)";
    void *sd = 0, *p = 0;
    D bytes = 0, revision = 0, def, present, n = 0;
    W control = 0;
    CHECK(parse(text, &sd, &bytes) && IsValidSecurityDescriptor(sd) &&
              bytes == GetSecurityDescriptorLength(sd),
          1);
    CHECK(GetSecurityDescriptorControl(sd, &control, &revision) && revision == 1 &&
              control == 0x9004,
          2);
    CHECK(GetSecurityDescriptorOwner(sd, &p, &def) && !def && IsWellKnownSid(p, 22), 3);
    CHECK(GetSecurityDescriptorGroup(sd, &p, &def) && !def && IsWellKnownSid(p, 26), 4);
    CHECK(GetSecurityDescriptorDacl(sd, &present, &p, &def) && present && !def, 5);
    Entry *e = 0;
    CHECK(GetAce(p, 0, (void **)&e) && e->type == 1 && !e->flags && e->mask == 0x40000000 &&
              IsWellKnownSid(e->sid, 28),
          6);
    CHECK(GetAce(p, 1, (void **)&e) && !e->type && e->flags == 3 && e->mask == 0x80000000 &&
              IsWellKnownSid(e->sid, 1),
          7);
    W *out = 0;
    CHECK(ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, 1, 7, &out, &n), 8);
    append("bytes=");
    number(bytes);
    append(" text=");
    number(n);
    append(" canonical=");
    number(same(text, out));
    CHECK(!LocalFree((Q)out) && !LocalFree((Q)sd), 9);
    if (private_profile())
        special();
    finish(0);
}
