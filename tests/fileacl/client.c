// Only the read-only descriptor queries run on the Windows fixture.
// In the private volume, mutate our exclusive new file and verify effects.
#include "../msipkg/output.h"
API D GetLastError(void);
API Q LocalFree(void *);
API D GetNamedSecurityInfoW(const W *, D, D, void **, void **, void **, void **, void **);
API D SetNamedSecurityInfoW(const W *, D, D, void *, void *, void *, void *);
API D GetSecurityInfo(Q, D, D, void **, void **, void **, void **, void **);
API D SetSecurityInfo(Q, D, D, void *, void *, void *, void *);
API D IsValidSecurityDescriptor(void *);
API D IsValidSid(void *);
API D IsValidAcl(void *);
API D GetSecurityDescriptorControl(void *, W *, D *);
API D GetSecurityDescriptorOwner(void *, void **, D *);
API D GetSecurityDescriptorGroup(void *, void **, D *);
API D GetSecurityDescriptorDacl(void *, D *, void **, D *);
API D InitializeAcl(void *, D, D);
API D CreateWellKnownSid(D, void *, void *, D *);
API D AddAccessAllowedAce(void *, D, D, const void *);
API D AddAccessDeniedAce(void *, D, D, const void *);
API D ReadFile(Q, void *, D, D *, void *);
API D CopyFileW(const W *, const W *, D);
API D MoveFileExW(const W *, const W *, D);
API D SetFileAttributesW(const W *, D);
static const W path[] = L"ib-acl-68db2751.dat", other[] = L"ib-acl-68db2752.dat";
static void query(Q h) {
    void *user = 0, *group = 0, *acl = 0, *block = 0, *part = 0;
    D rev = 0, present = 0, def = 0;
    W control = 0;
    D error = h ? GetSecurityInfo(h, 1, 7, &user, &group, &acl, 0, &block)
                : GetNamedSecurityInfoW(path, 1, 7, &user, &group, &acl, 0, &block);
    CHECK(!error && block && IsValidSecurityDescriptor(block), 20);
    CHECK(GetSecurityDescriptorControl(block, &control, &rev) && rev == 1 &&
              (control & 0x8004) == 0x8004,
          21);
    CHECK(GetSecurityDescriptorOwner(block, &part, &def) && part == user && user &&
              IsValidSid(user),
          22);
    CHECK(GetSecurityDescriptorGroup(block, &part, &def) && part == group && group &&
              IsValidSid(group),
          23);
    CHECK(GetSecurityDescriptorDacl(block, &present, &part, &def) && present && part == acl &&
              acl && IsValidAcl(acl),
          24);
    CHECK(!LocalFree(block), 25);
}
static void rejected(const W *file, D desired, D how) {
    CHECK(CreateFileW(file, desired, 7, 0, how, 0x80, 0) == ~0ull && GetLastError() == 5, 30);
}
static void change(Q reader) {
    D list[64], world[17], size = sizeof world;
    CHECK(CreateWellKnownSid(1, 0, world, &size), 40);
    CHECK(InitializeAcl(list, sizeof list, 2), 41);
    CHECK(SetSecurityInfo(reader, 1, 4, 0, 0, list, 0) == 5, 42);
    Q owner = CreateFileW(path, 0x60000, 7, 0, 3, 0x80, 0);
    CHECK(owner != ~0ull, 43);
    CHECK(!SetNamedSecurityInfoW(path, 1, 0x80000004, 0, 0, list, 0), 44);
    rejected(path, 0x80000000, 3);
    rejected(path, 0x40000000, 2);
    CHECK(!DeleteFileW(path) && GetLastError() == 5, 45);
    CHECK(!SetFileAttributesW(path, 1) && GetLastError() == 5, 46);
    CHECK(!CopyFileW(path, other, 1) && GetLastError() == 5, 47);
    create(other, "B", 1);
    CHECK(!CopyFileW(other, path, 0) && GetLastError() == 5, 48);
    CHECK(!MoveFileExW(other, path, 1) && GetLastError() == 5, 49);
    CHECK(DeleteFileW(other), 50);
    D n = 0;
    char c = 0;
    CHECK(ReadFile(reader, &c, 1, &n, 0) && n == 1 && c == 'A', 51);
    void *block = 0;
    D *saved = 0;
    CHECK(!GetSecurityInfo(owner, 1, 4, 0, 0, (void **)&saved, 0, &block), 52);
    CHECK(block && saved && saved[0] == 0x80002 && saved[1] == 0 && (((W *)block)[1] & 0x1000), 53);
    CHECK(!LocalFree(block), 54);
    // A denial for one requested bit outweighs a later full grant.
    CHECK(AddAccessDeniedAce(list, 2, 2, world) && AddAccessAllowedAce(list, 2, 0x10000000, world),
          55);
    CHECK(!SetSecurityInfo(owner, 1, 4, 0, 0, list, 0), 56);
    rejected(path, 0x40000000, 3);
    Q ro = CreateFileW(path, 0x80000000, 7, 0, 3, 0x80, 0);
    CHECK(ro != ~0ull && CloseHandle(ro), 57);
    // A later denial does not revoke a bit already granted.
    CHECK(InitializeAcl(list, sizeof list, 2) && AddAccessAllowedAce(list, 2, 0xc0000000, world) &&
              AddAccessDeniedAce(list, 2, 0x10000000, world),
          58);
    CHECK(!SetNamedSecurityInfoW(path, 1, 4, 0, 0, list, 0), 59);
    Q rw = CreateFileW(path, 0xc0000000, 7, 0, 3, 0x80, 0);
    CHECK(rw != ~0ull && CloseHandle(rw), 60);
    list[1] = 99;
    CHECK(SetNamedSecurityInfoW(path, 1, 4, 0, 0, list, 0) == 1336, 61);
    CHECK(!DeleteFileW(path) && GetLastError() == 5, 62);
    CHECK(SetNamedSecurityInfoW(path, 1, 8, 0, 0, 0, 0) == 50, 63);
    CHECK(!SetSecurityInfo(owner, 1, 4, 0, 0, 0, 0), 64);
    saved = list;
    CHECK(!GetNamedSecurityInfoW(path, 1, 4, 0, 0, (void **)&saved, 0, &block), 65);
    CHECK(!saved && block && (((W *)block)[1] & 4) && !LocalFree(block), 66);
    CHECK(CloseHandle(owner), 67);
}
void start(void) {
    create(path, "A", 1);
    Q file = CreateFileW(path, 0x80000000, 7, 0, 3, 0x80, 0);
    CHECK(file != ~0ull, 12);
    query(0);
    query(file);
    if (private_profile())
        change(file);
    CHECK(CloseHandle(file) && DeleteFileW(path), 13);
    void *block = 0;
    CHECK(GetNamedSecurityInfoW(path, 1, 4, 0, 0, 0, 0, &block) == 2, 14);
    append("owner=1 group=1 dacl=1 handle=1 missing=2");
    finish(0);
}
