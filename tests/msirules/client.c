// Validate candidate rows without updating the database or installing it.
// Alternate ANSI and Unicode requests on the same view.
#include "../ucrtdll/api.h"
typedef Byte B;
#include "fixture.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiOpenDatabaseW(const W *, const W *, D *);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiCreateRecord(D);
API D MsiRecordSetStringW(D, D, const W *);
API D MsiRecordSetInteger(D, D, int);
API D MsiRecordClearData(D);
API D MsiViewModify(D, int, D);
API int MsiViewGetErrorW(D, W *, D *);
API int MsiViewGetErrorA(D, char *, D *);
API D MsiViewClose(D);
API D MsiCloseHandle(D);
static B image[RuleBytes];
static const W path[] = L"MetricRules.msi";
static void column(D view, int wide, D n) {
    W u[16];
    char a[16];
    for (D i = 0; i < COUNT(a); i++)
        a[i] = u[i] = '#';
    note(wide ? MsiViewGetErrorW(view, u, &n) : MsiViewGetErrorA(view, a, &n));
    note(n);
    D code = 0;
    for (D i = 0; i < 4; i++)
        code = code * 256 + (wide ? u[i] : (Byte)a[i]);
    note(code);
}
static void validate(D view, D row, int mode, int small) {
    note(MsiViewModify(view, mode, row));
    column(view, small == 1, small ? 2 : 16);
    column(view, small != 1, 16);
    column(view, 0, 16);
}
void start(void) {
    rule_image(image);
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 1);
    D n;
    CHECK(WriteFile(h, image, sizeof image, &n, 0) && n == sizeof image, 2);
    CHECK(CloseHandle(h), 3);
    D db = 0, v = 0, first = 0, row = MsiCreateRecord(4);
    CHECK(row && !MsiOpenDatabaseW(path, 0, &db), 4);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT * FROM `Metric`", &v), 5);
    CHECK(!MsiViewExecute(v, 0) && !MsiViewFetch(v, &first), 6);

    validate(v, first, 8, 1);
    CHECK(!MsiRecordSetInteger(first, 3, -11), 7);
    validate(v, first, 8, 2);
    CHECK(!MsiRecordSetInteger(first, 3, -10), 8);
    validate(v, first, 8, 0);
    CHECK(!MsiRecordSetInteger(first, 3, 20), 9);
    validate(v, first, 8, 0);
    CHECK(!MsiRecordSetStringW(row, 1, L"alpha") && !MsiRecordSetInteger(row, 3, 17), 10);
    validate(v, row, 9, 2);
    CHECK(!MsiRecordClearData(row) && !MsiRecordSetStringW(row, 1, L"gamma"), 11);
    validate(v, row, 9, 0);
    CHECK(!MsiRecordSetInteger(row, 3, 0), 14);
    validate(v, row, 9, 0);
    CHECK(!MsiRecordSetInteger(row, 3, 25) && !MsiRecordSetInteger(row, 2, 32768), 15);
    validate(v, row, 9, 0);
    CHECK(!MsiRecordClearData(row), 16);
    validate(v, row, 9, 0);

    note(MsiCloseHandle(first));
    note(MsiCloseHandle(row));
    note(MsiViewClose(v));
    note(MsiCloseHandle(v));
    note(MsiCloseHandle(db));
    CHECK(DeleteFileW(path), 17);
    finish();
}
