// Read the Binary catalog and count the stream bytes. No DLL is mapped,
// copied to disk or invoked. Only the private, original fixture reads data.
#include "../msipkg/output.h"
API D MsiRecordReadStream(D, D, B *, D *);
static D remaining(D row, D field) {
    D n = 0;
    CHECK(!MsiRecordReadStream(row, field, 0, &n), 25);
    return n;
}
static D by_name(D db, D parameter, const W *query, const W *key) {
    D view, found, end;
    CHECK(!MsiDatabaseOpenViewW(db, query, &view), 30);
    CHECK(!MsiRecordSetStringW(parameter, 1, key), 31);
    CHECK(!MsiViewExecute(view, parameter), 32);
    CHECK(!MsiRecordSetStringW(parameter, 1, L"Other"), 33);
    CHECK(!MsiViewFetch(view, &found) && MsiViewFetch(view, &end) == 259, 34);
    CHECK(!MsiCloseHandle(view), 35);
    return found;
}
static void verify(D db, D item, D length) {
    D query = MsiCreateRecord(1);
    CHECK(query && length == 2560 && match(item, 1, L"GuestActions"), 40);
    D copy = by_name(db, query, L"SELECT `Data` FROM `Binary` WHERE `Name` = ?", L"GuestActions");
    D from = by_name(db, query, L"SELECT `Data` FROM `_Streams` WHERE `Name` = ?",
                     L"Binary.GuestActions");
    CHECK(!MsiCloseHandle(query), 41);
    D view, row;
    CHECK(!MsiDatabaseOpenViewA(db, "SELECT * FROM `Binary` WHERE `Name` = 'Other'", &view), 42);
    CHECK(!MsiViewExecute(view, 0) && MsiViewFetch(view, &row) == 259 && !MsiCloseHandle(view), 43);
    CHECK(MsiDatabaseOpenViewW(db, L"SELECT * FROM `Binary` WHERE `Data` = ?", &view) == 1615, 44);
    B a[61], b[61];
    D n = 2;
    CHECK(!MsiRecordReadStream(item, 2, a, &n) && n == 2 && a[0] == 'M' && a[1] == 'Z', 45);
    CHECK(remaining(item, 2) == length - 2 && MsiRecordDataSize(item, 2) == length, 46);
    CHECK(remaining(copy, 1) == length && remaining(from, 1) == length, 47);
    for (D i = 0; i < length;) {
        D m = 61;
        n = 61;
        CHECK(!MsiRecordReadStream(copy, 1, a, &n) && n && n <= length - i, 48);
        CHECK(!MsiRecordReadStream(from, 1, b, &m) && n == m, 49);
        for (D j = 0; j < n; j++)
            CHECK(a[j] == b[j], 50);
        i += n;
    }
    CHECK(!remaining(copy, 1) && !remaining(from, 1), 51);
    CHECK(!MsiCloseHandle(copy) && !MsiCloseHandle(from), 52);
}
void start(void) {
    int fixture = private_profile();
    D db, view, info, rows = 0;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    D status = MsiDatabaseOpenViewW(db, L"SELECT `Name`,`Data` FROM `Binary`", &view);
    if (status) {
        append("Binary open=");
        number(status);
        finish(11);
    }
    CHECK(!MsiViewGetColumnInfo(view, 1, &info) && match(info, 2, L"v0"), 12);
    CHECK(!MsiCloseHandle(info) && !MsiViewExecute(view, 0), 13);
    for (;;) {
        D row;
        status = MsiViewFetch(view, &row);
        if (status == 259)
            break;
        if (status) {
            append("Binary fetch=");
            number(status);
            finish(14);
        }
        CHECK(rows++ < 512 && !MsiRecordIsNull(row, 2), 15);
        W key[73];
        D n = 73, bytes = MsiRecordDataSize(row, 2);
        CHECK(!MsiRecordGetStringW(row, 1, key, &n) && n && n <= 72 && remaining(row, 2) == bytes,
              16);
        if (fixture)
            verify(db, row, bytes);
        for (D i = 0; i < n; i++) {
            CHECK(key[i] > 32 && key[i] < 127, 17);
            out[pos++] = (char)key[i];
        }
        append("\t");
        number(bytes);
        append("\n");
        D written = 0;
        CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 18);
        pos = 0;
        CHECK(!MsiCloseHandle(row), 19);
    }
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 20);
    CHECK(!fixture || rows == 1, 21);
    ExitProcess(0);
}
