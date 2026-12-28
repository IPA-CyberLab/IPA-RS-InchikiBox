#include "../msipkg/output.h"
API B *__iob_func(void);
API Q fwrite(const void *, Q, Q, void *);
API int fflush(void *);
API int ferror(void *);
API void clearerr(void *);
API int _setmode(int, int);
API int *_errno(void);
API int SetStdHandle(D, Q);
API int ReadFile(Q, void *, D, D *, void *);
API Q GetModuleHandleW(const W *);
API void *GetProcAddress(Q, const char *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API D WaitForSingleObject(Q, D);
static Q ready;
static const W path[] = L"ib-crt-output-a976.dat";
static B zeros[4098], readback[4114];
static D writer(void *arg) {
    CHECK(SetEvent(ready), 41);
    CHECK(fwrite("mn", 2, 1, arg) == 1, 42);
    return 0;
}
static void concurrent(void *stream) {
    Q m = GetModuleHandleW(L"msvcrt.dll");
    void (*lock)(void *) = GetProcAddress(m, "_lock_file");
    void (*unlock)(void *) = GetProcAddress(m, "_unlock_file");
    CHECK(lock && unlock, 32);
    lock(stream);
    ready = CreateEventW(0, 0, 0, 0);
    Q t = CreateThread(0, 0, writer, stream, 0, 0);
    CHECK(ready && t && !WaitForSingleObject(ready, 5000), 33);
    CHECK(WaitForSingleObject(t, 2) == 258, 34);
    CHECK(fwrite("Z", 1, 1, stream) == 1, 35);
    unlock(stream);
    CHECK(!WaitForSingleObject(t, 5000) && CloseHandle(ready) && CloseHandle(t), 36);
}
static void more(Q file, B *base) {
    B *s = base + 96;
    CHECK(fwrite("A\nB\n", 2, 2, s) == 2, 13);
    CHECK(_setmode(2, 0x8000) == 0x4000, 14);
    CHECK(fwrite("x\n\0y", 1, 4, s) == 4, 15);
    concurrent(s);
    zeros[2048] = 'U';
    zeros[4097] = 'V';
    CHECK(fwrite(zeros, 3, 1366, s) == 1366, 16);
    CHECK(!fflush(s) && !ferror(s) && CloseHandle(file), 17);
    CHECK(!fwrite("a", 1, 1, s) && ferror(s) && *_errno() == 9, 18);
    clearerr(s);
    CHECK(!ferror(s), 19);
    file = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    D n = 0;
    CHECK(file != ~0ull && ReadFile(file, readback, sizeof(readback), &n, 0) && n == 4111, 20);
    static const char expected[] = "A\r\nB\r\nx\n\0yZmn";
    for (D i = 0; i < 13; ++i)
        CHECK(readback[i] == expected[i], 21);
    for (D i = 0; i < 4098; ++i)
        CHECK(readback[13 + i] == zeros[i], 22);
    CHECK(CloseHandle(file) && DeleteFileW(path), 23);
    CHECK(!fwrite("x", 1, 1, base) && ferror(base) && *_errno() == 9, 24);
    CHECK(!fwrite("z", (Q)-1, 2, base + 48) && *_errno() == 22, 25);
    clearerr(base + 48);
}
void start(void) {
    int special = private_profile();
    Q file = 0, err = GetStdHandle(-12);
    if (special) {
        file = CreateFileW(path, 0x40000000, 1, 0, 1, 0x80, 0);
        CHECK(file != ~0ull && SetStdHandle(-12, file), 10);
    }
    B *base = __iob_func();
    if (special) {
        CHECK(SetStdHandle(-12, err), 11);
        more(file, base);
    }
    B *stream = base + 48;
    CHECK(!fwrite("", 0, 7, stream), 26);
    CHECK(fwrite("XYab", 2, 2, stream) == 2 && !fflush(stream) && !ferror(stream), 27);
    append(" elements=2");
    finish(0);
}
