// Local lifetime and bounded-storage tests. These handle and cell limits
// describe this worker, not the capacity of a Windows Installer client.
#define IGNORE_MACHINE 1
#include "../msispaceapi/api.h"
API D MsiGetLastErrorRecord(void);
API D MsiGetFeatureStateA(D, const char *, int *, int *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
static D db;
static void bad_column(void) {
    D v = 0;
    CHECK(MsiDatabaseOpenViewA(db, "SELECT `NoColumn` FROM `Directory`", &v) == 1615, 33);
}
static void check_column(D r) {
    CHECK(r && MsiRecordGetFieldCount(r) == 4 && MsiRecordGetInteger(r, 1) == 2235, 34);
    CHECK(MsiRecordIsNull(r, 2) && match(r, 3, L"NoColumn"), 35);
    CHECK(match(r, 4, L"SELECT `NoColumn` FROM `Directory`"), 36);
}
static D consume(void *arg) {
    (void)arg;
    D r = MsiGetLastErrorRecord();
    check_column(r);
    CHECK(!MsiGetLastErrorRecord() && !MsiCloseHandle(r), 37);
    return 73;
}
static void across_threads(void) {
    bad_column();
    Q t = CreateThread(0, 0, consume, 0, 0, 0);
    CHECK(t && !WaitForSingleObject(t, 5000), 38);
    D code = 0;
    CHECK(GetExitCodeThread(t, &code) && code == 73 && CloseHandle(t), 39);
    CHECK(!MsiGetLastErrorRecord(), 40);
    field(code);
}
static void detached(void) {
    static char missing[] = "NotInThisPackage";
    int prior, action;
    CHECK(MsiGetFeatureStateA(h, missing, &prior, &action) == 1606, 41);
    missing[0] = '!';
    D a = MsiGetLastErrorRecord();
    CHECK(a && !MsiGetLastErrorRecord(), 42);
    bad_column();
    D b = MsiGetLastErrorRecord();
    CHECK(MsiRecordGetFieldCount(a) == 2 && MsiRecordGetInteger(a, 1) == 2711, 43);
    CHECK(match(a, 2, L"NotInThisPackage"), 44);
    check_column(b);
    CHECK(!MsiCloseHandle(a) && MsiCloseHandle(a) == 6 && !MsiCloseHandle(b), 45);
    field(2);
}
static void limited(void) {
    D records[62];
    bad_column();
    // A pending error must not take one of these slots.
    for (D i = 0; i < 62; i++) {
        records[i] = MsiCreateRecord(1);
        CHECK(records[i], 46);
    }
    CHECK(!MsiCreateRecord(1) && !MsiGetLastErrorRecord(), 47);
    for (D i = 0; i < 62; i++)
        CHECK(!MsiCloseHandle(records[i]), 48);
    CHECK(!MsiGetLastErrorRecord(), 49);
    field(62);
    D r = MsiCreateRecord(255);
    CHECK(r, 50);
    for (D i = 1; i <= 255; i++)
        CHECK(!MsiRecordSetInteger(r, i, i), 51);
    // Only field 1 would fit. No partial result or leaked first cell.
    bad_column();
    CHECK(!MsiGetLastErrorRecord() && !MsiRecordSetInteger(r, 0, 101), 52);
    CHECK(!MsiCloseHandle(r), 53);
    bad_column();
    r = MsiGetLastErrorRecord();
    check_column(r);
    CHECK(!MsiCloseHandle(r), 54);
    field(256);
}
static void inspect(Q module, const W *dir) {
    (void)module;
    (void)dir;
    cost(h);
    db = MsiGetActiveDatabase(h);
    CHECK(db && !MsiGetLastErrorRecord(), 31);
    detached();
    across_threads();
    limited();
    bad_column();
    CHECK(!MsiCloseHandle(db), 55);
    D r = MsiGetLastErrorRecord();
    check_column(r);
    CHECK(!MsiCloseHandle(r), 56);
    field(2235);
}
