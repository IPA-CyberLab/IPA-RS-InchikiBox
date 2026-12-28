// The fixture has a two-row Metric table. Only an immutable view is used.
#include "../msipkg/output.h"
#include "../msidb/fixture.h"
API D MsiViewModify(D, int, D);
API int MsiViewGetErrorW(D, W *, D *);
static B image[3072];
static const W path[] = L"CheckRows.msi";
static void field(const char *key, D v) {
    append(key);
    number(v);
}
static void read_error(D view, D size) {
    W name[32] = {0};
    int e = MsiViewGetErrorW(view, name, &size);
    field(",", e);
    field(",", size);
    field(",", name[0] == 'N'   ? 1
               : name[0] == 'D' ? 2
               : name[0] == 'T' ? 3
               : name[0] == 'L' ? 4
               : name[0]        ? 5
                                : 0);
}
void start(void) {
    CHECK(database_image(image, 512) == sizeof(image), 8);
    Q h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    D n = 0;
    CHECK(h != ~0ull && WriteFile(h, image, sizeof(image), &n, 0) && n == sizeof(image) &&
              CloseHandle(h),
          9);
    D db = 0, v = 0;
    CHECK(!MsiOpenDatabaseW(path, 0, &db), 10);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT * FROM `Metric`", &v), 11);
    D r = MsiCreateRecord(4), one = 0, two = 0;
    CHECK(r && !MsiRecordSetStringW(r, 1, L"beta"), 12);
    CHECK(!MsiViewExecute(v, 0) && !MsiViewFetch(v, &one), 13);
    CHECK(!MsiRecordSetInteger(one, 3, 17), 14);
    field("refresh=", MsiViewModify(v, 0, one));
    field(",", MsiRecordGetInteger(one, 3) == 123456);
    field(" seek=", MsiViewModify(v, -1, r));
    field(",", MsiRecordGetInteger(r, 3) == -654321);
    field(" next=", MsiViewFetch(v, &two));
    field(",", two && match(two, 1, L"beta"));
    CHECK(!MsiRecordSetStringW(r, 1, L"gamma"), 16);
    field(" miss=", MsiViewModify(v, -1, r));
    field(",", match(r, 1, L"gamma"));
    field(" check=", MsiViewModify(v, 8, one));
    CHECK(!MsiRecordSetStringW(r, 1, L"alpha") && !MsiRecordSetInteger(r, 3, 111), 17);
    field(" duplicate=", MsiViewModify(v, 9, r));
    read_error(v, 2);
    read_error(v, 32);
    read_error(v, 32);
    CHECK(!MsiRecordSetStringW(r, 1, L"gamma") && !MsiRecordSetStringW(r, 3, 0), 18);
    field(" missing=", MsiViewModify(v, 9, r));
    read_error(v, 32);
    read_error(v, 32);
    CHECK(!MsiRecordSetInteger(r, 3, 111), 19);
    field(" fresh=", MsiViewModify(v, 9, r));
    if (two)
        CHECK(!MsiCloseHandle(two), 20);
    CHECK(!MsiCloseHandle(one) && !MsiCloseHandle(r) && !MsiViewClose(v), 21);
    CHECK(!MsiCloseHandle(v) && !MsiCloseHandle(db) && DeleteFileW(path), 22);
    finish(0);
}
