// Exercise handle- and name-based queries against our own service.
// Different LocalFree allocations must not alias the stored ACL.
#include "../filechange/api.h"
#include "../msipkg/report.h"
API Q LocalFree(void *);
API Q OpenSCManagerW(const W *, const W *, D);
API Q OpenServiceW(Q, const W *, D);
API int CloseServiceHandle(Q);
API int QueryServiceObjectSecurity(Q, D, void *, D, D *);
API D GetSecurityInfo(Q, D, D, void **, void **, void **, void **, void **);
API D SetSecurityInfo(Q, D, D, void *, void *, void *, void *);
API D GetNamedSecurityInfoW(const W *, D, D, void **, void **, void **, void **, void **);
API D GetNamedSecurityInfoA(const char *, D, D, void **, void **, void **, void **, void **);
API D GetSecurityDescriptorLength(const void *);
API int IsValidSecurityDescriptor(const void *);
API int IsValidAcl(const void *);
static const W name[] = L"IBoxTest-F64A19D5";
static D baseline[23];
static void match(void *sd, void *acl) {
    CHECK(sd && IsValidSecurityDescriptor(sd) && GetSecurityDescriptorLength(sd) == sizeof baseline,
          1);
    CHECK(acl == (D *)sd + 5 && IsValidAcl(acl), 2);
    for (D i = 0; i < 23; i++)
        CHECK(((D *)sd)[i] == baseline[i], 3);
}
static void files(void) {
    void *wide = 0, *narrow = 0, *d1 = 0, *d2 = 0;
    CHECK(!GetNamedSecurityInfoW(L"GuestApp\\job.exe", 1, 5, 0, 0, &d1, 0, &wide) &&
              !GetNamedSecurityInfoA("GuestApp\\job.exe", 1, 5, 0, 0, &d2, 0, &narrow),
          4);
    CHECK(wide && narrow && wide != narrow && d1 && d2 && d1 != d2 && IsValidAcl(d1) &&
              IsValidAcl(d2),
          5);
    D n = GetSecurityDescriptorLength(wide);
    CHECK(n && n == GetSecurityDescriptorLength(narrow), 6);
    for (D i = 0; i < n; i++)
        CHECK(((unsigned char *)wide)[i] == ((unsigned char *)narrow)[i], 7);
    CHECK(!LocalFree(wide) && !LocalFree(narrow), 8);
}
void start(void) {
    Q manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 9);
    Q reader = OpenServiceW(manager, name, 0x20000), status = OpenServiceW(manager, name, 4);
    CHECK(reader && status && CloseServiceHandle(manager), 10);
    void *sd = 0, *dacl = 0;
    CHECK(GetSecurityInfo(status, 2, 4, 0, 0, &dacl, 0, &sd) == 5 && !sd, 11);
    CHECK(CloseServiceHandle(status) && GetSecurityInfo(status, 2, 4, 0, 0, &dacl, 0, &sd) == 6 &&
              !sd,
          12);
    CHECK(GetSecurityInfo(reader, 2, 8, 0, 0, 0, &dacl, &sd) == 5 && !sd, 13);
    CHECK(GetSecurityInfo(reader, 2, 4, 0, 0, &sd, 0, &sd) == 87 && !sd, 14);
    CHECK(!GetSecurityInfo(reader, 2, 4, 0, 0, &dacl, 0, &sd), 15);
    D needed = 0;
    CHECK(QueryServiceObjectSecurity(reader, 4, baseline, sizeof baseline, &needed) &&
              needed == sizeof baseline,
          16);
    match(sd, dacl);
    CHECK(SetSecurityInfo(reader, 2, 4, 0, 0, dacl, 0) == 50, 17);
    ((D *)sd)[7] = 0;
    // Exercise more lookup cycles than there are SCM handle slots.
    for (D i = 0; i < 65; i++) {
        void *desc = 0, *list = 0;
        D e = i & 1 ? GetNamedSecurityInfoW(name, 2, 4, 0, 0, &list, 0, &desc)
                    : GetNamedSecurityInfoA("iboxtest-f64a19d5", 2, 4, 0, 0, &list, 0, &desc);
        CHECK(!e && desc != sd, 18);
        match(desc, list);
        CHECK(!LocalFree(desc), 19);
        if (!(i & 7)) {
            desc = 0;
            CHECK(GetNamedSecurityInfoW(L"存在しない", 2, 4, 0, 0, &list, 0, &desc) == 1060 &&
                      !desc,
                  20);
        }
    }
    CHECK(CloseServiceHandle(reader) && !LocalFree(sd), 21);
    files();
    append("bytes=");
    number(needed);
    append(" named=65 local=1");
    finish(0);
}
