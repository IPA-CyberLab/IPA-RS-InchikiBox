// Exercise register arguments, stack arguments, and a compiler-generated
// Win64 va_list. Unsupported syntax is only exercised in the private run.
#include "../msipkg/output.h"
API B *__iob_func(void);
API int fprintf(void *, const char *, ...);
API int vfprintf(void *, const char *, __builtin_va_list);
API int fflush(void *);
API int SetStdHandle(D, Q);
API int ReadFile(Q, void *, D, D *, void *);
__declspec(noinline) static int formatted(void *stream, const char *format, ...) {
    __builtin_va_list args;
    __builtin_va_start(args, format);
    int count = vfprintf(stream, format, args);
    __builtin_va_end(args);
    return count;
}
static const W path[] = L"ib-crt-fields-93ad.dat";
static void more(Q file, B *stream) {
    static const char expected[] = "0X002A|0a|-1|-2|4294967301||0|\x82\xa0||00000000000001AB";
    int size = formatted(stream, "%#06X|%02x|%hhd|%hd|%zu|%.0u|%#.0o|%ls|%.1ls|%p", 42, 10, 255,
                         65534, (Q)4294967301, 0, 0, L"\x3042", L"\x3042", (void *)0x1ab);
    CHECK(size == sizeof(expected) - 1 && !fflush(stream) && CloseHandle(file), 22);
    file = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    char bytes[128];
    D got = 0;
    CHECK(file != ~0ull && ReadFile(file, bytes, sizeof(bytes), &got, 0) &&
              got == sizeof(expected) - 1,
          23);
    for (D i = 0; i < got; ++i)
        CHECK(bytes[i] == expected[i], 24);
    CHECK(CloseHandle(file) && DeleteFileW(path), 25);
}
void start(void) {
    int special = private_profile();
    Q file = 0, err = GetStdHandle(-12);
    if (special) {
        file = CreateFileW(path, 0x40000000, 1, 0, 1, 0x80, 0);
        CHECK(file != ~0ull && SetStdHandle(-12, file), 10);
    }
    B *base = __iob_func(), *stream = base + 48;
    if (special) {
        CHECK(SetStdHandle(-12, err), 11);
        more(file, base + 96);
    }
    const W *line = GetCommandLineW();
    D len = 0;
    while (line[len])
        ++len;
    if (len >= 9 && same(line + len - 9, L" reject-n")) {
        int n = 0;
        fprintf(stream, "reject before output %n", &n);
        ExitProcess(99);
    }
    CHECK(fprintf(stream, "fmt=%08d/%#x/%I64u/[%*.*s]/%%/%c/%.3d/%s!", -42, 42, ~0ull, -5, 3,
                  "abcdef", 'Z', 7, "end") == 59,
          12);
    CHECK(formatted(stream, " va=%4d/%X/%d/%#o/%u/%s/%d/%d/%d/%d", 35, 254, -9, 10, 0, "xy", 6, 7,
                    8, 9) == 31,
          13);
    CHECK(!fflush(stream), 14);
    finish(0);
}
