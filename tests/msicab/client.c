#include "../msipkg/output.h"
#include <fixture.h>
API D MsiRecordReadStream(D, D, B *, D *);
API D MsiRecordSetStreamW(D, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
static W name[128], full[512];
static B buffer[4096];
static D word_at(D i) {
    return buffer[i] | ((D)buffer[i + 1] << 8);
}
static D dword_at(D i) {
    return word_at(i) | (word_at(i + 2) << 16);
}
static void ok(D status, D step) {
    if (status) {
        append("MSI step ");
        number(step);
        append(" error ");
        number(status);
        finish(step);
    }
}
static D select_one(D db, const W *query, D arg) {
    D view = 0, row = 0, end = 0;
    ok(MsiDatabaseOpenViewW(db, query, &view), 20);
    ok(MsiViewExecute(view, arg), 21);
    if (arg)
        ok(MsiCloseHandle(arg), 22);
    ok(MsiViewFetch(view, &row), 23);
    CHECK(row && MsiViewFetch(view, &end) == 259, 24);
    ok(MsiCloseHandle(view), 25);
    return row;
}
static D available(D row) {
    D n = 0;
    ok(MsiRecordReadStream(row, 1, 0, &n), 26);
    return n;
}
static void chunk(D row, D offset, D want) {
    D n = want;
    CHECK(offset <= sizeof(buffer) && want <= sizeof(buffer) - offset, 27);
    ok(MsiRecordReadStream(row, 1, buffer + offset, &n), 28);
    CHECK(n == want, 29);
}
static void file_record(void) {
    D row = MsiCreateRecord(1);
    CHECK(row, 30);
    ok(MsiRecordSetStreamW(row, 1, full), 31);
    CHECK(MsiRecordDataSize(row, 1) == sizeof(package), 32);
    chunk(row, 0, 5);
    CHECK(available(row) == sizeof(package) - 5, 33);
    ok(MsiRecordSetStreamW(row, 1, 0), 34);
    chunk(row, 0, 8);
    for (D i = 0; i < 8; i++)
        CHECK(buffer[i] == package[i], 35);
    ok(MsiRecordSetStringW(row, 1, L"done"), 36);
    CHECK(match(row, 1, L"done"), 37);
    ok(MsiCloseHandle(row), 38);
}
void start(void) {
    static const W local[] = L"GuestCab.msi";
    int mounted = private_profile();
    CHECK(!CoInitializeEx(0, 2), 13);
    if (!mounted) {
        create(local, package, sizeof(package));
        D n = GetFullPathNameW(local, 512, full, 0);
        CHECK(n && n < 512, 14);
        file_record();
    }
    D db = 0;
    ok(MsiOpenDatabaseW(mounted ? L"D:\\Package.msi" : full, 0, &db), 15);
    D meta = select_one(db, L"SELECT `Cabinet` FROM `Media` WHERE `DiskId`=1", 0);
    D n = 128;
    ok(MsiRecordGetStringW(meta, 1, name, &n), 16);
    CHECK(n >= 2 && n <= 63 && name[0] == '#' && !name[n], 17);
    ok(MsiCloseHandle(meta), 18);
    D arg = MsiCreateRecord(1);
    CHECK(arg && !MsiRecordSetStringW(arg, 1, name + 1), 19);
    D row = select_one(db, L"SELECT `Data` FROM `_Streams` WHERE `Name`=?", arg);
    ok(MsiCloseHandle(db), 39);
    D total = available(row);
    CHECK(total >= 44 && !MsiRecordIsNull(row, 1) && MsiRecordDataSize(row, 1) == total, 40);
    chunk(row, 0, 7);
    CHECK(available(row) == total - 7, 41);
    chunk(row, 7, 29);
    CHECK(dword_at(0) == 0x4643534d && dword_at(8) == total && word_at(24) == 0x0103, 42);
    D off = 36, flags = word_at(30);
    CHECK(!(flags & ~4u), 43);
    if (flags & 4) {
        chunk(row, off, 4);
        off = 40 + word_at(36);
        CHECK(off <= sizeof(buffer) - 8, 44);
        if (off > 40)
            chunk(row, 40, off - 40);
    }
    CHECK(word_at(26) > 0 && word_at(28) > 0 && dword_at(16) >= off + 8, 45);
    chunk(row, off, 8);
    D method = word_at(off + 6);
    if (mounted) {
        append("bytes=");
        number(total);
        append(" folders=");
        number(word_at(26));
        append(" files=");
        number(word_at(28));
        append(" first-blocks=");
        number(word_at(off + 4));
        append(" compression=");
        number(method & 15);
        append(" parameter=");
        number(method >> 8);
    } else {
        CHECK(total == 131 && method == 1 && word_at(28) == 2 && dword_at(off) == 89, 46);
        ok(MsiRecordSetStreamW(row, 1, 0), 47);
        CHECK(available(row) == total, 48);
        n = sizeof(buffer);
        ok(MsiRecordReadStream(row, 1, buffer, &n), 49);
        CHECK(n == total && word_at(97) == 0x4b43, 50);
        chunk(row, 0, 0);
        n = 1;
        ok(MsiRecordReadStream(row, 1, buffer, &n), 51);
        CHECK(!n && !available(row), 52);
    }
    ok(MsiCloseHandle(row), 53);
    CoUninitialize();
    if (mounted)
        finish(0);
    CHECK(DeleteFileW(local), 54);
    ExitProcess(0);
}
