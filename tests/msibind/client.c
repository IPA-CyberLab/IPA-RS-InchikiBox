// Public MSI declarations only. No action is executed, and the contents
// of DLLs are not queried. Private mode uses the six-object fixture.
#include "../msiloc/read.h"
API D MsiRecordReadStream(D, D, B *, D *);
static D open_view(D db, const W *sql) {
    D v;
    CHECK(!MsiDatabaseOpenViewW(db, sql, &v), 20);
    CHECK(!MsiViewExecute(v, 0), 21);
    return v;
}
static D fetch(D v) {
    D row;
    CHECK(!MsiViewFetch(v, &row), 22);
    return row;
}
static D load(D db, const W *s) {
    D v = open_view(db, s), row = fetch(v);
    CHECK(!MsiCloseHandle(v), 23);
    return row;
}
static void test_data(D row, D value) {
    D n = 10;
    B data[10];
    CHECK(!MsiRecordReadStream(row, 1, data, &n) && n == value + 2, 24);
    for (D i = 0; i < n; i++)
        CHECK(data[i] == '0' + value, 25);
    CHECK(!MsiCloseHandle(row), 26);
}
static void pins(D db) {
    D a = load(db, L"SELECT `Data` FROM `Binary` WHERE `Name` = 'One'");
    D b = load(db, L"SELECT `Data` FROM `Binary` WHERE `Name` = 'Two'");
    D c = load(db, L"SELECT `Data` FROM `Binary` WHERE `Name` = 'Three'");
    D v = open_view(db, L"SELECT `Data` FROM `_Streams` WHERE `Name` = 'Binary.Four'");
    D q = open_view(db, L"SELECT `Data` FROM `Binary` WHERE `Name` = 'Five'");
    D guard = 0;
    CHECK(MsiViewFetch(q, &guard) == 8 && !guard, 27);
    test_data(b, 2);
    D e = fetch(q);
    CHECK(!MsiCloseHandle(q), 28);
    D d = fetch(v);
    CHECK(!MsiCloseHandle(v), 29);
    test_data(d, 4);
    test_data(e, 5);
    test_data(a, 1);
    test_data(c, 3);
}
void start(void) {
    D db;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    if (private_profile())
        pins(db);
    D v = open_view(db, L"SELECT `Action`,`Type`,`Source`,`Target` FROM `CustomAction`");
    for (D i = 0;; i++) {
        D row, rc = MsiViewFetch(v, &row);
        if (rc == 259)
            break;
        CHECK(!rc && i < 512, 11);
        D type = MsiRecordGetInteger(row, 2);
        if ((type & 63) == 1)
            read_record(row, 4);
        CHECK(!MsiCloseHandle(row), 12);
    }
    CHECK(!MsiCloseHandle(v) && !MsiCloseHandle(db), 13);
    ExitProcess(0);
}
