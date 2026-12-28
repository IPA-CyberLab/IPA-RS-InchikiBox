// Create two tiny files in a disposable current directory. Move a cursor
// past 4 GiB, but never extend the file or write there.
#include "../msipkg/output.h"
API D SetFilePointer(Q, int, int *, D);
API int SetFilePointerEx(Q, Q, Q *, D);
API int GetFileSizeEx(Q, Q *);
API D GetShortPathNameW(const W *, W *, D);
API D GetShortPathNameA(const char *, char *, D);
API void SetLastError(D);
API D GetLastError(void);
static const W name[] = L"IBSP.DAT";
static const W long_name[] = L"Inchiki Name 日本.dat";
static W copy[256];
static void field(const char *label, D v) {
    append(label);
    number(v);
}
static Q open_new(const W *path) {
    Q h = CreateFileW(path, 0xc0000000, 7, 0, 1, 128, 0);
    CHECK(h != ~(Q)0, 10);
    return h;
}
static void report(Q h, const char *tag, int low, int high, int narrow, D method) {
    SetLastError(37);
    D result = SetFilePointer(h, low, narrow ? 0 : &high, method);
    D err = GetLastError();
    Q pos;
    CHECK(SetFilePointerEx(h, 0, &pos, 1), 14);
    field(tag, result);
    field(",", err);
    field(",", high);
    field(",", (D)pos);
    field(",", (D)(pos >> 32));
}
void start(void) {
    Q h = open_new(name);
    D written;
    CHECK(WriteFile(h, "abc", 3, &written, 0) && written == 3, 11);
    report(h, "end=", -1, 0, 1, 2);
    report(h, " neg=", -3, 0, 1, 1);
    report(h, " begin=", -1, 0, 1, 0);
    report(h, " edge=", -1, 0, 0, 0);
    report(h, " over=", 1, 0, 1, 1);
    report(h, " high=", 7, 1, 0, 0);
    report(h, " back=", -8, -1, 0, 1);
    report(h, " invalid=", 1, 5, 0, 3);
    Q size = 0;
    CHECK(GetFileSizeEx(h, &size) && size == 3 && CloseHandle(h), 15);
    D cap = GetShortPathNameW(name, 0, 0);
    CHECK(cap == 9, 16);
    CHECK(GetShortPathNameW(name, copy, cap) == 8 && same(copy, name), 17);
    char small[9];
    CHECK(GetShortPathNameA("IBSP.DAT", small, sizeof small) == 8 && small[0] == 'I' && !small[8],
          18);
    CHECK(DeleteFileW(name), 19);
    SetLastError(37);
    D r = GetShortPathNameW(name, copy, 256);
    D e = GetLastError();
    field(" absent=", r);
    field(",", e);
    h = open_new(long_name);
    CHECK(CloseHandle(h), 20);
    D n = GetShortPathNameW(long_name, copy, 256);
    CHECK(n && n < 256 && copy[n] == 0 && GetShortPathNameW(long_name, 0, 0) == n + 1, 21);
    field(" aliases=", !same(long_name, copy));
    W saved[32];
    D i = 0;
    do {
        saved[i] = long_name[i];
    } while (long_name[i++]);
    CHECK(GetShortPathNameW(saved, saved, 32) == n && same(saved, copy), 22);
    copy[0] = 111;
    field(" need=", GetShortPathNameW(long_name, copy, 1) == n + 1);
    field(",", copy[0]);
    CHECK(DeleteFileW(long_name), 23);
    if (private_profile()) {
        SetLastError(37);
        CHECK(!GetShortPathNameW(L"..\\forbidden", copy, 256) && GetLastError() == 5, 24);
        CHECK(SetFilePointer(~(Q)0, 0, 0, 0) == ~0ul && GetLastError() == 6, 25);
    }
    finish(0);
}
