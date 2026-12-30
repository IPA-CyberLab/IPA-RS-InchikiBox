// Open the same guest-authored package with and without a live view.
// Exhaustion of the temporary parser slots must never close a caller's handle.
#include "../ucrtdll/api.h"
typedef Byte B;
#include "../msidb/fixture.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiVerifyPackageW(const W *);
API D MsiVerifyPackageA(const char *);
API D MsiOpenDatabaseW(const W *, const W *, D *);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiViewClose(D);
API D MsiCloseHandle(D);
API D MsiRecordGetFieldCount(D);
API D MsiRecordGetStringW(D, D, W *, D *);
static const W path[] = L"Reuse.msi";
static B image[3072];
void start(void) {
    CHECK(database_image(image, 512) == sizeof image, 1);
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 2);
    D n;
    CHECK(WriteFile(h, image, sizeof image, &n, 0) && n == sizeof image, 3);
    CHECK(CloseHandle(h), 4);
    D db = 0, view = 0, row = 0;
    CHECK(!MsiOpenDatabaseW(path, 0, &db), 5);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT * FROM `Property`", &view), 6);
    CHECK(!MsiViewExecute(view, 0), 7);
    for (D i = 0; i < 12; i++) {
        note(MsiVerifyPackageW(path));
        note(MsiVerifyPackageA("Reuse.msi"));
    }
    note(MsiViewFetch(view, &row));
    CHECK(row, 8);
    note(MsiRecordGetFieldCount(row));
    W text[32] = {0};
    n = COUNT(text);
    note(MsiRecordGetStringW(row, 1, text, &n));
    note(n);
    note(text[0]);
    note(MsiCloseHandle(row));
    note(MsiViewClose(view));
    note(MsiCloseHandle(view));
    note(MsiCloseHandle(db));
    for (D i = 0; i < 12; i++)
        note(MsiVerifyPackageW(path));
    CHECK(DeleteFileW(path), 9);
    note(MsiVerifyPackageA("Reuse.msi"));
    finish();
}
