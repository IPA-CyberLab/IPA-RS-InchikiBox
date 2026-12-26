#include "../pipes/base.h"
typedef struct {
    U size;
    H descriptor;
    int inherit;
} Security;
typedef struct {
    U size;
    unsigned char reserved[56];
    U flags;
    unsigned char rest[16];
    H input, output, error;
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
_Static_assert(sizeof(Security) == 24 && sizeof(Startup) == 104, "Windows 64-bit ABI");
API H GetStdHandle(U);
API H GetCurrentProcess(void);
API int GetHandleInformation(H, U *);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int GetExitCodeProcess(H, U *);
static W line[] = L"sum.exe";
API int SetStdHandle(U, H);
typedef long long Size;
API int SetFilePointerEx(H, Size, Size *, U);
API int GetFileSizeEx(H, Size *);
API int DeleteFileW(const W *);
static const W input[] = L"元データ.bin", output[] = L"読み出し.bin";
static H duplicate(H original, int inherit) {
    H me = GetCurrentProcess(), copy = 0;
    U flags;
    CHECK(DuplicateHandle(me, original, me, &copy, 0, inherit, 2) && copy && copy != original, 241);
    CHECK(GetHandleInformation(copy, &flags) && (flags & 1) == (U)inherit, 242);
    return copy;
}
static void put(H h, const void *p, U size) {
    U n;
    CHECK(WriteFile(h, p, size, &n, 0) && n == size, 243);
}
static void position(H h, Size expected) {
    Size cursor, size;
    CHECK(SetFilePointerEx(h, 0, &cursor, 1) && GetFileSizeEx(h, &size), 244);
    CHECK(cursor == size && cursor >= 1 && (expected < 0 || cursor == expected), 245);
}
void start(void) {
    Security sa = {sizeof sa, 0, 1};
    Startup s = {sizeof s};
    s.flags = 0x100;
    H in = CreateFileW(input, 0xc0000000u, 0, 0, 1, 128, 0);
    CHECK(in != BAD, 1);
    s.input = duplicate(in, 1);
    H saved = GetStdHandle(-11);
    s.output = CreateFileW(output, 0xc0000000u, 0, &sa, 1, 128, 0);
    U flags;
    CHECK(s.output != BAD && GetHandleInformation(s.output, &flags) && (flags & 1), 2);
    s.error = duplicate(s.output, 1);
    H out = duplicate(s.output, 0);
    CHECK(SetStdHandle(-11, s.output) && GetStdHandle(-11) == s.output, 3);
    put(GetStdHandle(-11), "#", 1);
    CHECK(SetStdHandle(-11, saved) && GetStdHandle(-11) == saved, 4);
    put(in, "@", 1);
    unsigned char buffer[16];
    U n, total = 0;
    while (ReadFile(GetStdHandle(-10), buffer, sizeof buffer, &n, 0) && n) {
        put(in, buffer, n);
        total += n;
    }
    position(s.input, total + 1);
    CHECK(SetFilePointerEx(in, 1, 0, 0), 5);
    position(out, 1);
    Child child;
    CHECK(CreateProcessW(L"sum.exe", line, 0, 0, 1, 0, 0, 0, &s, &child), 6);
    CHECK(CloseHandle(s.input) && CloseHandle(s.output) && CloseHandle(s.error), 7);
    CHECK(!WaitForSingleObject(child.process, 4000), 8);
    position(in, total + 1);
    position(out, -1);
    CHECK(SetFilePointerEx(out, 0, 0, 0) && ReadFile(out, buffer, sizeof buffer, &n, 0) && n > 1 &&
              buffer[0] == '#',
          9);
    put(saved, buffer + 1, n - 1);
    U code;
    CHECK(GetExitCodeProcess(child.process, &code) && CloseHandle(child.thread) &&
              CloseHandle(child.process),
          10);
    CHECK(CloseHandle(in) && CloseHandle(out) && DeleteFileW(input) && DeleteFileW(output), 11);
    ExitProcess(code);
}
