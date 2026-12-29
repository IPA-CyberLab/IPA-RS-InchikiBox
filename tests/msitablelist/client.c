// No installation. Query schema only, using either the embedded fixture
// or the specifically mounted medium. Never retrieve row contents.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
static const W path[] = L"FieldBook.msi";
static W full[512];
static void text(D row, D field) {
    W value[72];
    D n = 72;
    CHECK(!MsiRecordGetStringW(row, field, value, &n) && n && n < 72, 25);
    for (D i = 0; i < n; i++) {
        W c = value[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '.', 26);
        CHECK(pos < sizeof(out), 27);
        out[pos++] = c;
    }
}
static void line(void) {
    D n;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 28);
    pos = 0;
}
static D query(D db, const W *sql) {
    D v;
    CHECK(!MsiDatabaseOpenViewW(db, sql, &v), 29);
    CHECK(!MsiViewExecute(v, 0), 30);
    return v;
}
static D fetch(D v) {
    D r;
    D status = MsiViewFetch(v, &r);
    if (status == 259)
        return 0;
    CHECK(!status && r, 31);
    return r;
}
static void describe(D db, D view, const W *name) {
    D key = 0, types = 0;
    number(MsiDatabaseIsTablePersistentW(db, name));
    D status = MsiDatabaseGetPrimaryKeysW(db, name, &key);
    append("/");
    number(status);
    if (!status) {
        for (D k = 1; k <= MsiRecordGetFieldCount(key); k++) {
            append(",");
            text(key, k);
        }
        CHECK(!MsiCloseHandle(key), 33);
    }
    CHECK(!MsiViewGetColumnInfo(view, 1, &types), 34);
    for (D k = 1; k <= MsiRecordGetFieldCount(types); k++) {
        append(",");
        text(types, k);
    }
    CHECK(!MsiCloseHandle(types), 35);
}
void start(void) {
    int external = private_profile();
    CHECK(!CoInitializeEx(0, 2), 9);
    if (!external) {
        create(path, package, sizeof(package));
        D n = GetFullPathNameW(path, 512, full, 0);
        CHECK(n && n < 512, 13);
    }
    D db;
    CHECK(!MsiOpenDatabaseW(external ? L"D:\\Package.msi" : full, 0, &db), 14);
    D tables = query(db, L"SELECT `Name` FROM `_Tables`");
    D fields = query(db, L"SELECT * FROM `_Columns` WHERE `Table`='Property'");
    append("tables=");
    describe(db, tables, L"_Tables");
    append(" columns=");
    describe(db, fields, L"_Columns");
    CHECK(!MsiCloseHandle(db), 15);
    append(" props=");
    D row, count = 0;
    while ((row = fetch(fields))) {
        if (count++)
            append(",");
        CHECK(MsiRecordGetFieldCount(row) == 4 && match(row, 1, L"Property"), 16);
        number(MsiRecordGetInteger(row, 2));
        text(row, 3);
        number(MsiRecordGetInteger(row, 4));
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(fields), 18);
    if (external)
        line();
    count = 0;
    while ((row = fetch(tables))) {
        CHECK(++count <= 64, 19);
        if (external) {
            text(row, 1);
            line();
        }
        CHECK(!MsiCloseHandle(row), 20);
    }
    append(" count=");
    number(count);
    CHECK(!MsiCloseHandle(tables), 21);
    if (!external)
        CHECK(DeleteFileW(path), 22);
    CoUninitialize();
    finish(0);
}
