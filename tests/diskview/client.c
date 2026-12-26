// Run two copies against an empty disposable directory, then run a second
// pair in the same directory. The two processes use independent sections.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H GetStdHandle(U);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int GetFileSizeEx(H, Q *);
API int SetEndOfFile(H);
API int FlushFileBuffers(H);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int FlushViewOfFile(const void *, Q);
API int UnmapViewOfFile(const void *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W path[] = L"共同作業.bin";
#define BAD ((H) - 1)
static H file(U access, U mode) {
    H f = CreateFileW(path, access, 3, 0, mode, 128, 0);
    CHECK(f != BAD, 3);
    return f;
}
static U *view(H f, U size) {
    H h = CreateFileMappingW(f, 0, 4, 0, size, 0);
    CHECK(h, 4);
    U *p = MapViewOfFile(h, 2, 0, 0, 0);
    CHECK(p && CloseHandle(h), 5);
    return p;
}
static void emit(char role) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), &role, 1, &n, 0) && n == 1, 6);
}
void start(void) {
    SetLastError(0);
    H ready = CreateEventW(0, 0, 0, L"InchikiBox共同開始2026");
    int first = GetLastError() != 183;
    H done = CreateEventW(0, 0, 0, L"InchikiBox共同終了2026");
    CHECK(ready && done, 1);
    if (first) {
        H f = file(0xc0000000, 4);
        Q length;
        CHECK(GetFileSizeEx(f, &length) && (length == 0 || length == 4096), 7);
        if (!length)
            CHECK(!CreateFileMappingW(f, 0, 4, 0, 0, 0) && GetLastError() == 1006, 8);
        volatile U *p = view(f, 4096);
        CHECK(GetFileSizeEx(f, &length) && length == 4096, 9);
        CHECK(!SetEndOfFile(f) && GetLastError() == 1224, 10);
        U previous = p[0];
        CHECK(previous == 0 || (previous == 1 && p[1] == 0x54085171 && p[2] == 0x696d4f5c &&
                                p[1023] == 0x50c0de01),
              11);
        p[0] = previous + 1;
        p[1] = 0x54085171; // U+5171 共 and U+5408 合, distinct from 同 in the filename
        p[2] = 0;
        p[1023] = 0;
        emit(previous ? 'C' : 'A');
        CHECK(SetEvent(ready) && WaitForSingleObject(done, 4000) == 0, 12);
        CHECK(p[2] == 0x696d4f5c && p[1023] == 0x50c0de01 + previous, 13);
        CHECK(FlushViewOfFile((const void *)(p + 1), 8) && FlushFileBuffers(f), 14);
        CHECK(UnmapViewOfFile((const void *)p) && CloseHandle(f), 15);
    } else {
        CHECK(WaitForSingleObject(ready, 4000) == 0, 16);
        H ro = file(0x80000000u, 3);
        CHECK(!CreateFileMappingW(ro, 0, 4, 0, 0, 0) && GetLastError() == 5, 17);
        H section = CreateFileMappingW(ro, 0, 2, 0, 0, 0);
        CHECK(section && CloseHandle(ro), 18);
        const volatile U *q = MapViewOfFile(section, 4, 0, 0, 0);
        CHECK(q && CloseHandle(section), 19);
        H f = file(0xc0000000u, 3);
        U *p = view(f, 0);
        CHECK(CloseHandle(f), 20);
        U round = p[0];
        CHECK((round == 1 || round == 2) && q[0] == round && q[1] == 0x54085171 && !q[2] &&
                  !q[1023],
              21);
        p[2] = 0x696d4f5c; // 作業
        p[1023] = 0x50c0de00 + round;
        CHECK(q[2] == 0x696d4f5c && q[1023] == 0x50c0de00 + round, 22);
        CHECK(FlushViewOfFile(p, 0), 23);
        CHECK(UnmapViewOfFile(p) && UnmapViewOfFile((const void *)q), 24);
        emit(round == 1 ? 'B' : 'D');
        CHECK(SetEvent(done), 25);
    }
    CHECK(CloseHandle(ready) && CloseHandle(done), 26);
    ExitProcess(0);
}
