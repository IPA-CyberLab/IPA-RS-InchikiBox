#include "api.h"
#include "fixture.h"
static const W path[] = L"GuestBook.msi";
static B image[3072];
static void write_new(void) {
    Q h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    D n = 0;
    CHECK(h != ~0ull, 10);
    CHECK(WriteFile(h, image, sizeof(image), &n, 0) && n == sizeof(image), 11);
    CHECK(CloseHandle(h), 12);
}
static void inspect(D db) {
    D row = 0, view = 0;
    CHECK(MsiGetDatabaseState(db) == 0, 20);
    CHECK(MsiDatabaseIsTablePersistentW(db, L"Property") == 1, 21);
    CHECK(MsiDatabaseIsTablePersistentA(db, "Metric") == 1, 22);
    CHECK(!MsiDatabaseGetPrimaryKeysW(db, L"Property", &row), 23);
    CHECK(MsiRecordGetFieldCount(row) == 1 && match(row, 1, L"Property"), 24);
    CHECK(!MsiCloseHandle(row), 25);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Value` FROM `Property` WHERE `Property` = ?", &view),
          26);
    D arg = MsiCreateRecord(1);
    CHECK(arg && !MsiRecordSetStringW(arg, 1, L"ProductName"), 27);
    CHECK(!MsiViewExecute(view, arg) && !MsiViewFetch(view, &row), 28);
    CHECK(MsiRecordGetFieldCount(row) == 1 && match(row, 1, L"InchikiBox"), 29);
    CHECK(!MsiCloseHandle(row) && MsiViewFetch(view, &row) == 259, 30);
    CHECK(!MsiViewClose(view), 31);
    CHECK(!MsiRecordSetStringW(arg, 1, L"Mode") && !MsiViewExecute(view, arg), 32);
    CHECK(!MsiCloseHandle(arg) && !MsiViewFetch(view, &row), 33);
    CHECK(match(row, 1, L"Offline") && !MsiCloseHandle(row), 34);
    CHECK(!MsiViewClose(view) && !MsiCloseHandle(view), 35);
    CHECK(!MsiDatabaseOpenViewA(db, "SELECT * FROM `Metric` WHERE `Name` = 'alpha'", &view), 36);
    CHECK(!MsiViewExecute(view, 0), 37);
    CHECK(!MsiViewGetColumnInfo(view, 0, &row) && match(row, 2, L"Delta"), 38);
    CHECK(match(row, 4, L"Label") && !MsiCloseHandle(row), 39);
    CHECK(!MsiViewGetColumnInfo(view, 1, &row) && match(row, 1, L"s32"), 40);
    CHECK(match(row, 2, L"I2") && match(row, 3, L"i4") && !MsiCloseHandle(row), 41);
    CHECK(!MsiViewFetch(view, &row) && MsiRecordGetFieldCount(row) == 4, 42);
    CHECK(match(row, 1, L"alpha") && MsiRecordGetInteger(row, 2) == -23, 43);
    CHECK(MsiRecordGetInteger(row, 3) == 123456 && match(row, 4, L"日本"), 44);
    CHECK(!MsiCloseHandle(row) && !MsiViewClose(view) && !MsiCloseHandle(view), 45);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Total`,`Delta` FROM `Metric` WHERE `Name`='beta'",
                                &view),
          46);
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &row), 47);
    CHECK(MsiRecordGetInteger(row, 1) == -654321 && MsiRecordIsNull(row, 2), 48);
    CHECK(!MsiViewClose(view) && !MsiCloseHandle(view) && !MsiCloseHandle(row), 49);
}
static void internal(D db) {
    D view = 0, row = 0;
    CHECK(MsiOpenDatabaseW(path, (const W *)3, &row) == 50, 51);
    CHECK(MsiDatabaseOpenViewW(db, L"SELECT * FROM `Unknown`", &view) == 1615, 52);
    CHECK(MsiDatabaseOpenViewA(db, "DELETE FROM `Property`", &view) == 1615, 53);
    CHECK(MsiDatabaseOpenViewA(db, "SELECT * FROM `Metric` xyz", &view) == 1615, 54);
    CHECK(MsiDatabaseOpenViewA(db, "SELECT * FROM `Metric`; DELETE FROM `Metric`", &view) == 1615,
          55);
    CHECK(!MsiDatabaseOpenViewA(db, "select `Name` from `Metric` where `Delta`=-23", &view), 56);
    CHECK(MsiViewFetch(view, &row) == 1627, 57);
    CHECK(!MsiCloseHandle(db) && MsiGetDatabaseState(db) == -1, 58);
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &row), 59);
    CHECK(!MsiCloseHandle(view) && match(row, 1, L"alpha") && !MsiCloseHandle(row), 60);
    CHECK(MsiViewExecute(view, 0) == 6 && MsiCloseAllHandles() == 0, 61);
    CHECK(!MsiOpenDatabaseA("GuestBook.msi", 0, &db), 62);
    CHECK(!MsiDatabaseGetPrimaryKeysA(db, "Metric", &row) && match(row, 1, L"Name"), 63);
    CHECK(MsiCloseAllHandles() == 2, 64);
    CHECK(DeleteFileW(path), 65);
    image[0] = 0;
    write_new();
    CHECK(MsiOpenDatabaseW(path, 0, &db) == 1620 && !MsiCloseAllHandles(), 66);
}
void start(void) {
    CHECK(database_image(image, 512) == sizeof(image), 8);
    write_new();
    D db = 0, status = MsiOpenDatabaseW(path, 0, &db);
    CHECK(!status, status);
    CHECK(db, 13);
    inspect(db);
    if (private_profile())
        internal(db);
    else
        CHECK(!MsiCloseHandle(db), 14);
    CHECK(DeleteFileW(path), 15);
    ExitProcess(0);
}
