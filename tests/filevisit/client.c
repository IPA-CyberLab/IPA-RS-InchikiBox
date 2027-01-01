// Persist a pair of IDs in the guest contents. Either ISA may perform
// the save. The next invocation verifies both streams before retiring them.
#include "../filechange/api.h"
#include "../msipkg/report.h"
API D GetFileAttributesW(const W *);
API int SetFileAttributesW(const W *, D);
static const W report[] = L"集計.txt", temp[] = L"途中.tmp", backup[] = L"前回.bak";
static Q id(Q h) {
    D info[13];
    CHECK(GetFileInformationByHandle(h, info), 1);
    return ((Q)info[11] << 32) | info[12];
}
static Q create(const W *name, D version) {
    Q h = CreateFileW(name, 0xc0000000, 7, 0, 1, 128, 0);
    CHECK(h != ~0ull, 2);
    D n;
    Q record[2] = {version, id(h)};
    CHECK(record[1] && WriteFile(h, record, 16, &n, 0) && n == 16 && CloseHandle(h), 3);
    return record[1];
}
static Q verify(const W *name, D version) {
    Q h = CreateFileW(name, 0x80000000, 7, 0, 3, 128, 0);
    D n;
    Q record[2];
    CHECK(h != ~0ull && ReadFile(h, record, 16, &n, 0) && n == 16 && record[0] == version &&
              id(h) == record[1] && CloseHandle(h),
          4);
    return record[1];
}
static void refuse(const W *bk, D flags, D code) {
    CHECK(!ReplaceFileW(report, temp, bk, flags, 0, 0) && GetLastError() == code, 5);
}
void start(void) {
    if (GetFileAttributesW(report) == ~0u) {
        CHECK(GetLastError() == 2, 6);
        Q a = create(report, 1), b = create(temp, 2), c = create(backup, 3);
        CHECK(a != b && b != c && a != c, 7);
        refuse(backup, 1, 50);
        refuse(report, 0, 87);
        refuse(temp, 0, 87);
        CHECK(SetFileAttributesW(backup, 1), 8);
        refuse(backup, 0, 5);
        CHECK(SetFileAttributesW(backup, 128) && SetFileAttributesW(report, 1), 9);
        refuse(backup, 0, 5);
        CHECK(SetFileAttributesW(report, 128), 10);
        Q lock = CreateFileW(backup, 0x80000000, 1, 0, 3, 128, 0);
        CHECK(lock != ~0ull, 11);
        refuse(backup, 0, 32);
        CHECK(CloseHandle(lock), 12);
        CHECK(verify(report, 1) == a && verify(temp, 2) == b && verify(backup, 3) == c, 13);
        CHECK(ReplaceFileW(report, temp, backup, 4, 0, 0), 14);
        append("saved ");
        number(2);
    } else {
        Q first = verify(backup, 1), second = verify(report, 2);
        CHECK(first != second && GetFileAttributesW(temp) == ~0u && GetLastError() == 2, 15);
        CHECK(ReplaceFileW(report, backup, 0, 2, 0, 0) && verify(report, 1) == first, 16);
        CHECK(GetFileAttributesW(backup) == ~0u && GetLastError() == 2 && DeleteFileW(report), 17);
        append("restored ");
        number(1);
    }
    finish(0);
}
