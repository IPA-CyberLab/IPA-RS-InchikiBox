// Repeated verification observes the file currently at the name. Copies
// and overwrites keep the same byte count. No product is ever installed.
#include "../ucrtdll/api.h"
typedef Byte B;
#include "../msidb/fixture.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API int CopyFileW(const W *, const W *, int);
API int MoveFileW(const W *, const W *);
API D MsiVerifyPackageW(const W *);
API D MsiVerifyPackageA(const char *);
static const W path[] = L"Current.msi", document[] = L"Doc.dat", old[] = L"Book.msi";
static B book[3072], text[3072];
static void write_file(const W *name, B *buf, D mode) {
    H h = CreateFileW(name, 0x40000000, 0, 0, mode, 0x80, 0);
    CHECK(h != (H)-1, 2);
    D n;
    CHECK(WriteFile(h, buf, sizeof book, &n, 0) && n == sizeof book, 3);
    CHECK(CloseHandle(h), 4);
}
static void inspect(void) {
    note(MsiVerifyPackageW(path));
    note(MsiVerifyPackageA("Current.msi"));
}
void start(void) {
    CHECK(database_image(book, 512) == sizeof book, 1);
    for (D i = 0; i < sizeof text; i++)
        text[i] = 'x';
    write_file(document, text, 1);
    write_file(path, book, 1);
    inspect();
    H exclusive = CreateFileW(path, 0x80000000, 0, 0, 3, 0x80, 0);
    CHECK(exclusive != (H)-1, 5);
    inspect();
    CHECK(CloseHandle(exclusive), 6);
    inspect();
    CHECK(CopyFileW(document, path, 0), 7);
    inspect();
    write_file(path, book, 3);
    inspect();
    write_file(path, text, 3);
    inspect();
    write_file(path, book, 2);
    inspect();
    CHECK(MoveFileW(path, old), 8);
    inspect();
    write_file(path, text, 1);
    inspect();
    CHECK(DeleteFileW(path), 9);
    CHECK(MoveFileW(old, path), 10);
    inspect();
    CHECK(DeleteFileW(path), 11);
    CHECK(DeleteFileW(document), 12);
    inspect();
    finish();
}
