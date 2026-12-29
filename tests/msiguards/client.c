// Inspect a private, freshly installed product through Win32 calls.
#include "../msipkg/output.h"
API D GetLastError(void);
API Q LocalFree(void *);
API D CreateDirectoryW(const W *, void *);
API D GetNamedSecurityInfoW(const W *, D, D, void **, void **, void **, void **, void **);
API D SetNamedSecurityInfoW(const W *, D, D, void *, void *, void *, void *);
API D IsWellKnownSid(void *, D);
API D GetSecurityDescriptorControl(void *, W *, D *);
API D IsValidSecurityDescriptor(void *);
API D IsValidAcl(void *);
API Q OpenSCManagerW(const W *, const W *, D);
API Q OpenServiceW(Q, const W *, D);
API D CloseServiceHandle(Q);
static const W name[] = L"IBoxTest-F64A19D5";
static const W image[] = L"GuestApp\\job.exe";
void start(void) {
    void *sd = 0, *owner = 0, *acl = 0;
    W control = 0;
    D version = 0;
    CHECK(GetNamedSecurityInfoW(image, 1, 5, &owner, 0, &acl, 0, &sd) == 0, 10);
    CHECK(owner && acl && sd && IsValidSecurityDescriptor(sd) && IsValidAcl(acl), 11);
    CHECK(IsWellKnownSid(owner, 22), 12);
    CHECK(GetSecurityDescriptorControl(sd, &control, &version) && version == 1 &&
              (control == 0x9004 || control == 0x9404),
          13);
    CHECK(SetNamedSecurityInfoW(image, 1, 4, 0, 0, acl, 0) == 5, 14);
    CHECK(!LocalFree(sd), 15);
    CHECK(!CreateDirectoryW(L"GuestApp\\Pending\\Foreign", 0) && GetLastError() == 5, 16);
    CHECK(CreateFileW(L"GuestApp\\Pending\\blocked", 0x40000000, 0, 0, 1, 0x80, 0) == (Q)-1 &&
              GetLastError() == 5,
          17);
    Q manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 20);
    Q query = OpenServiceW(manager, name, 4);
    CHECK(query && CloseServiceHandle(query), 21);
    CHECK(!OpenServiceW(manager, name, 1) && GetLastError() == 5, 22);
    CHECK(!OpenServiceW(manager, name, 0x20) && GetLastError() == 5, 23);
    CHECK(CloseServiceHandle(manager), 24);
    append("system=1 protected=1 set=5 create=5 status=1 config=5 stop=5");
    append(" control=");
    number(control);
    finish(0);
}
