// A new process for each visit. Preserve the counter in a named byte file.
typedef unsigned long U;
typedef void *H;
#define API __declspec(dllimport)
API H CreateFileW(const unsigned short *, U, U, void *, U, U, H);
API H GetStdHandle(U);
API int CloseHandle(H);
API U GetLastError(void);
API int ReadFile(H, void *, U, U *, void *);
API int WriteFile(H, const void *, U, U *, void *);
API int FlushFileBuffers(H);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(test, step)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(step);                                                                     \
    } while (0)
#define OPEN(access, mode) CreateFileW(L"訪問.bin", access, 0, 0, mode, 128, 0)
void start(void) {
    U n = 0;
    unsigned char b = 0;
    H f = OPEN(0x80000000u, 3);
    if (f == (H)-1)
        CHECK(GetLastError() == 2, 1);
    else {
        CHECK(ReadFile(f, &b, 1, &n, 0) && n == 1, 2);
        CHECK(!FlushFileBuffers(f) && GetLastError() == 5, 3);
        CHECK(CloseHandle(f), 4);
    }
    b++;
    f = OPEN(0x40000000u, 2);
    CHECK(f != (H)-1 && WriteFile(f, &b, 1, &n, 0) && n == 1, 5);
    CHECK(FlushFileBuffers(f), 6);
    CHECK(CloseHandle(f), 7);
    CHECK(WriteFile(GetStdHandle(-11), &b, 1, &n, 0) && n == 1, 8);
    ExitProcess(0);
}
