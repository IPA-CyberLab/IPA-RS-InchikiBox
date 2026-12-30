// A read-only inquiry. This source does not install, configure, register
// or repair anything. The only database contains Property and Metric.
#include "../ucrtdll/api.h"
typedef Byte B;
#include "../msidb/fixture.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiVerifyPackageW(const W *);
API D MsiVerifyPackageA(const char *);
API D MsiGetFileVersionW(const W *, W *, D *, W *, D *);
API D MsiGetFileVersionA(const char *, char *, D *, char *, D *);
static const W path[] = L"GuestBook.msi";
static const char name[] = "GuestBook.msi";
static B image[3072];
static void verify(void) {
    note(MsiVerifyPackageW(path));
    note(MsiVerifyPackageA(name));
    W v[32] = {123}, l[32] = {125};
    char a[32] = {123}, b[32] = {125};
    D nv = COUNT(v), nl = COUNT(l);
    note(MsiGetFileVersionW(path, v, &nv, l, &nl));
    note(nv);
    note(nl);
    note(v[0]);
    note(l[0]);
    nv = COUNT(a);
    nl = COUNT(b);
    note(MsiGetFileVersionA(name, a, &nv, b, &nl));
    note(nv);
    note(nl);
    note(a[0]);
    note(b[0]);
}
static void sample(const void *buf, D length) {
    H f = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(f != (H)~0ull, 2);
    D n = 0;
    CHECK(WriteFile(f, buf, length, &n, 0) && n == length, 3);
    verify();
    CHECK(CloseHandle(f), 4);
    verify();
    CHECK(DeleteFileW(path), 5);
}
void start(void) {
    CHECK(database_image(image, 512) == sizeof image, 1);
    verify();
    sample("notes", 5);
    sample(image, sizeof image);
    verify();
    finish();
}
