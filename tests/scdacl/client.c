// Inspect only the ACL of the synthetic product, never the host SCM.
#include "../filechange/api.h"
#include "../msipkg/report.h"
API Q OpenSCManagerW(const W *, const W *, D);
API Q OpenServiceW(Q, const W *, D);
API int CloseServiceHandle(Q);
API int QueryServiceObjectSecurity(Q, D, void *, D, D *);
API int IsValidSecurityDescriptor(void *);
API D GetSecurityDescriptorLength(void *);
API int GetSecurityDescriptorControl(void *, W *, D *);
API int GetSecurityDescriptorDacl(void *, int *, void **, int *);
API int IsValidAcl(void *);
API int GetAce(void *, D, void **);
API int GetAclInformation(void *, void *, D, D);
API int IsWellKnownSid(void *, D);
static const W name[] = L"IBoxTest-F64A19D5";
static D buf[40];
static void untouched(D first) {
    for (D i = first; i < 40; i++)
        CHECK(buf[i] == 0xbdbdbdbd, 31);
}
static void denied(Q service, D info, D want) {
    D need = 0x77777777;
    CHECK(!QueryServiceObjectSecurity(service, info, buf, sizeof buf, &need) &&
              GetLastError() == want,
          30);
    untouched(0);
}
void start(void) {
    for (D i = 0; i < 40; i++)
        buf[i] = 0xbdbdbdbd;
    Q manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 1);
    Q status = OpenServiceW(manager, name, 4);
    CHECK(status, 2);
    denied(status, 4, 5);
    CHECK(CloseServiceHandle(status), 3);
    denied(status, 4, 6);
    CHECK(!OpenServiceW(manager, name, 0x20020) && GetLastError() == 5, 4);
    Q service = OpenServiceW(manager, name, 0x20000);
    CHECK(service && CloseServiceHandle(manager), 5);
    denied(service, 8, 5);
    denied(service, 12, 5);
    denied(service, 0, 87);
    denied(service, 1, 50);
    D needed = 0;
    CHECK(!QueryServiceObjectSecurity(service, 4, 0, 0, &needed) && GetLastError() == 122 &&
              needed == 92,
          6);
    needed = 0;
    CHECK(!QueryServiceObjectSecurity(service, 4, buf, 91, &needed) && GetLastError() == 122 &&
              needed == 92,
          7);
    untouched(0);
    CHECK(QueryServiceObjectSecurity(service, 4, buf, 92, &needed), 8);
    untouched(23);
    CHECK(CloseServiceHandle(service), 9);
    W control;
    D revision;
    CHECK(IsValidSecurityDescriptor(buf) && GetSecurityDescriptorLength(buf) == 92 &&
              GetSecurityDescriptorControl(buf, &control, &revision) && control == 0x8004 &&
              revision == 1,
          10);
    CHECK(buf[1] == 0 && buf[2] == 0 && buf[3] == 0 && buf[4] == 20, 11);
    int present = 0, def = 1;
    void *acl = 0;
    D size[3];
    CHECK(GetSecurityDescriptorDacl(buf, &present, &acl, &def) && present && !def &&
              acl == buf + 5 && IsValidAcl(acl) && GetAclInformation(acl, size, sizeof size, 2),
          12);
    CHECK(size[0] == 3 && size[1] == 72 && !size[2], 13);
    static const D trustee[] = {22, 11, 27}, rights[] = {0xf01ff, 0x20004, 0x10};
    for (D i = 0; i < 3; i++) {
        void *address = 0;
        CHECK(GetAce(acl, i, &address) && address, 14);
        D *ace = address;
        CHECK(!(ace[0] & 65535) && ace[1] == rights[i] && IsWellKnownSid(ace + 2, trustee[i]),
              15 + i);
    }
    append("relative=");
    number(GetSecurityDescriptorLength(buf));
    append(" dacl=");
    number(size[1]);
    append(" allow=");
    number(size[0]);
    finish(0);
}
