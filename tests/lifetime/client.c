// The name of a temporary object is removed when the final handle closes.
// The existing mapped memory remains accessible by address.
typedef unsigned U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const W *);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H OpenFileMappingW(U, int, const W *);
API H MapViewOfFile(H, U, U, U, unsigned long long);
API int UnmapViewOfFile(const void *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
void start(void) {
    const W *name = L"InchikiBox名前と参照2026";
    H first = CreateFileMappingW((H)-1, 0, 4, 0, 4096, name);
    CHECK(first, 1);
    U *p = MapViewOfFile(first, 2, 0, 0, 0);
    CHECK(p, 2);
    *p = 52;
    H second = OpenFileMappingW(4, 0, name);
    CHECK(second && CloseHandle(first), 3);
    CHECK(!CreateEventW(0, 0, 0, name) && GetLastError() == 6, 4);
    CHECK(CloseHandle(second), 5);
    CHECK(!OpenFileMappingW(4, 0, name) && GetLastError() == 2, 6);
    H event = CreateEventW(0, 0, 0, name);
    CHECK(event && *p == 52, 7);
    CHECK(!CreateFileMappingW((H)-1, 0, 4, 0, 4096, name) && GetLastError() == 6, 8);
    CHECK(CloseHandle(event), 9);
    H third = CreateFileMappingW((H)-1, 0, 4, 0, 4096, name);
    CHECK(third, 10);
    U *q = MapViewOfFile(third, 2, 0, 0, 0);
    CHECK(q && !*q, 11);
    *q = 77;
    CHECK(*p == 52 && *q == 77, 12);
    CHECK(CloseHandle(third) && UnmapViewOfFile(p) && UnmapViewOfFile(q), 13);
    ExitProcess(0);
}
