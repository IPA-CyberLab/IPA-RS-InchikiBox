// Exercise the actual Win32 read path across archive-page and file
// boundaries. This guest knows only the content pattern of our own test MSI.
#include "../msipkg/output.h"
API int GetFileSizeEx(Q, Q *);
API int SetFilePointerEx(Q, Q, Q *, D);
API int ReadFile(Q, void *, D, D *, void *);
API D GetFileAttributesW(const W *);
API int SetFileAttributesW(const W *, D);
API Q CreateFileMappingW(Q, void *, D, D, D, const W *);
API int CopyFileW(const W *, const W *, int);
API int MoveFileW(const W *, const W *);
API D GetLastError(void);
static B buf[512];
static const W first[] = L"GuestApp\\One.txt";
static const W second[] = L"GuestApp\\Two.txt";
static const W other[] = L"GuestApp\\New.txt";
enum { FirstBytes = 67108871, SecondBytes = 58720281 };
static Q open_file(const W *path, D n) {
    CHECK(GetFileAttributesW(path) == 0x21, 11);
    Q h = CreateFileW(path, 0x80000000, 7, 0, 3, 0x80, 0);
    CHECK(h != ~0ull, 12);
    Q len = 0;
    CHECK(GetFileSizeEx(h, &len) && len == n, 13);
    return h;
}
static void sample(Q file, D base, D size, D at) {
    D n = ~0u;
    Q offset = ~0ull;
    CHECK(SetFilePointerEx(file, at, &offset, 0) && offset == at, 20);
    CHECK(ReadFile(file, buf, sizeof(buf), &n, 0), 21);
    D expect = at < size ? size - at : 0;
    if (expect > sizeof(buf))
        expect = sizeof(buf);
    CHECK(n == expect, 22);
    for (D i = 0; i < n; i++)
        CHECK(buf[i] == (B)('A' + ((base + at + i) / 32768) % 26), 23);
    CHECK(SetFilePointerEx(file, 0, &offset, 1) && offset == at + n, 24);
}
static void immutable(const W *path, Q file) {
    Q h = CreateFileW(path, 0x40000000, 7, 0, 3, 0x80, 0);
    CHECK(h == ~0ull && GetLastError() == 5, 30);
    CHECK(!SetFileAttributesW(path, 0x80) && GetLastError() == 5, 31);
    CHECK(!CopyFileW(path, other, 0) && GetLastError() == 5, 32);
    CHECK(!MoveFileW(path, other) && GetLastError() == 5, 33);
    CHECK(!DeleteFileW(path) && GetLastError() == 5, 34);
    CHECK(!CreateFileMappingW(file, 0, 2, 0, 4096, 0) && GetLastError() == 50, 35);
}
void start(void) {
    Q one = open_file(first, FirstBytes), two = open_file(second, SecondBytes);
    if (private_profile()) {
        D n = 7;
        CHECK(!ReadFile(one, buf, sizeof(buf), &n, 0) && GetLastError() == 23 && !n, 40);
        sample(two, FirstBytes, SecondBytes, 0);
        append("CRC=23");
    } else {
        sample(one, 0, FirstBytes, 0);
        sample(one, 0, FirstBytes, 32767);
        sample(one, 0, FirstBytes, 40 * 32768 - 12);
        sample(one, 0, FirstBytes, FirstBytes - 300);
        sample(one, 0, FirstBytes, FirstBytes);
        sample(two, FirstBytes, SecondBytes, 0);
        sample(two, FirstBytes, SecondBytes, 32759);
        sample(two, FirstBytes, SecondBytes, 13 * 1024 * 1024 + 55);
        sample(two, FirstBytes, SecondBytes, SecondBytes - 333);
        sample(two, FirstBytes, SecondBytes, SecondBytes + 1);
        immutable(first, one);
        immutable(second, two);
        CHECK(!MoveFileW(L"GuestApp", L"Changed"), 41);
        sample(two, FirstBytes, SecondBytes, SecondBytes - 38);
        append("immutable=2 bytes=");
        number(FirstBytes + SecondBytes);
    }
    CHECK(CloseHandle(one) && CloseHandle(two), 42);
    finish(0);
}
