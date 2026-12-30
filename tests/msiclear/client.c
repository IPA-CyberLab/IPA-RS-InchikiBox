// Record lifetime, field zero and view position in a private read-only
// database. All streams come from the original two-table fixture.
#include "../ucrtdll/api.h"
typedef Byte B;
#include "../msidb/fixture.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiCreateRecord(D);
API D MsiCloseHandle(D);
API D MsiRecordClearData(D);
API D MsiRecordGetFieldCount(D);
API D MsiRecordSetStringW(D, D, const W *);
API D MsiRecordSetInteger(D, D, int);
API D MsiRecordSetStreamW(D, D, const W *);
API D MsiRecordReadStream(D, D, char *, D *);
API D MsiRecordGetStringW(D, D, W *, D *);
API int MsiRecordGetInteger(D, D);
API int MsiRecordIsNull(D, D);
API D MsiRecordDataSize(D, D);
API D MsiOpenDatabaseW(const W *, const W *, D *);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiViewModify(D, int, D);
API int MsiViewGetErrorA(D, char *, D *);
API int MsiViewGetErrorW(D, W *, D *);
API D MsiViewClose(D);
static const W path[] = L"ReadClear.msi";
static B image[3072];
static void snapshot(D row) {
    note(MsiRecordGetFieldCount(row));
    for (D i = 0; i <= 3; i++) {
        note(MsiRecordIsNull(row, i));
        note(MsiRecordDataSize(row, i));
    }
    note(MsiRecordGetInteger(row, 2));
    W value[16] = {'~', '~'};
    D n = COUNT(value);
    note(MsiRecordGetStringW(row, 1, value, &n));
    note(n);
    note(value[0]);
    char data[2] = {0, 0};
    n = 2;
    note(MsiRecordReadStream(row, 3, data, &n));
    note(n);
    note((B)data[0] | (B)data[1] << 8);
}
static void error(D view) {
    char a[8] = {'X', 'X'};
    W w[8] = {'Y', 'Y'};
    D n = COUNT(a);
    note(MsiViewGetErrorA(view, a, &n));
    note(n);
    note((B)a[0] | (B)a[1] << 8);
    n = COUNT(w);
    note(MsiViewGetErrorW(view, w, &n));
    note(n);
    note(w[0] | (D)w[1] << 16);
}
void start(void) {
    CHECK(database_image(image, 512) == sizeof image, 1);
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 2);
    D n;
    CHECK(WriteFile(h, image, sizeof image, &n, 0) && n == sizeof image, 3);
    CHECK(CloseHandle(h), 4);
    D row = MsiCreateRecord(3), other = MsiCreateRecord(1), empty = MsiCreateRecord(0);
    CHECK(row && other && empty, 5);
    note(MsiRecordClearData(0));
    note(MsiRecordClearData(empty));
    note(MsiRecordSetStringW(empty, 0, L"the template"));
    note(MsiRecordClearData(empty));
    note(MsiRecordIsNull(empty, 0));
    note(MsiCloseHandle(empty));
    note(MsiRecordClearData(empty));
    note(MsiRecordSetStringW(row, 0, L"[1]"));
    CHECK(!MsiRecordSetStringW(other, 1, L"268"), 6);
    note(MsiRecordSetStringW(row, 1, L"日本語"));
    note(MsiRecordSetInteger(row, 2, -2345));
    note(MsiRecordSetStreamW(row, 3, path));
    snapshot(row);
    note(MsiRecordClearData(row));
    snapshot(row);
    note(MsiRecordGetInteger(other, 1));
    note(MsiRecordClearData(row));
    for (D i = 0; i < 6; i++) {
        note(MsiRecordSetStreamW(row, 3, path));
        note(MsiRecordClearData(row));
    }
    note(MsiRecordSetInteger(row, 2, 1234));
    note(MsiRecordGetInteger(row, 2));
    note(MsiCloseHandle(row));
    note(MsiCloseHandle(other));
    D db = 0, view = 0, first = 0, next = 0;
    CHECK(!MsiOpenDatabaseW(path, 0, &db), 7);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT * FROM `Metric`", &view), 8);
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &first), 9);
    note(MsiRecordClearData(view));
    error(view);
    note(MsiRecordGetInteger(first, 3));
    note(MsiRecordClearData(first));
    note(MsiRecordIsNull(first, 1));
    note(MsiRecordGetInteger(first, 3));
    note(MsiViewModify(view, 0, first));
    note(MsiRecordGetInteger(first, 3));
    note(MsiViewFetch(view, &next));
    note(MsiRecordGetInteger(next, 3));
    if (next)
        CHECK(!MsiCloseHandle(next), 10);
    note(MsiCloseHandle(first));
    note(MsiViewClose(view));
    note(MsiCloseHandle(view));
    error(view);
    note(MsiCloseHandle(db));
    CHECK(DeleteFileW(path), 11);
    finish();
}
