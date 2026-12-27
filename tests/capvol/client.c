// Session-specific quota checks, never run against a host or Windows
// volume. Each visit uses exactly the same PE and only small transfers.
typedef void *H;
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API int GetDiskFreeSpaceExW(const W *, Q *, Q *, Q *);
API int GetDiskFreeSpaceW(const W *, U *, U *, U *, U *);
API U NtQueryVolumeInformationFile(H, void *, void *, U, U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API int SetEndOfFile(H);
API int SetFileInformationByHandle(H, U, const void *, U);
API int SetFilePointerEx(H, Q, Q *, U);
API int GetFileSizeEx(H, Q *);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API int CopyFileW(const W *, const W *, int);
API U GetLastError(void);
API const W *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W first[] = L"保管.bin", second[] = L"複製.bin";
static Q limit;
static H open_file(const W *path, U mode) {
    H file = CreateFileW(path, 0xc0000000u, 7, 0, mode, 128, 0);
    CHECK(file != (H)-1, 10);
    return file;
}
static void volume(H h, Q used) {
    Q avail = 0, total = 0, free = 0;
    CHECK(GetDiskFreeSpaceExW(0, &avail, &total, &free), 11);
    CHECK(total == limit && free == total - used && avail == free, 12);
    U a, b, n, count;
    CHECK(GetDiskFreeSpaceW(0, &a, &b, &n, &count), 13);
    CHECK(a == 8 && b == 512 && n == free / 4096 && count == total / 4096, 14);
    Q query[4], io[2];
    CHECK(!NtQueryVolumeInformationFile(h, io, query, 32, 7), 15);
    CHECK(query[0] == count && query[1] == n && query[2] == n, 16);
}
static void mark(H file, Q where, U value, int writing) {
    U count, data = ~value;
    CHECK(SetFilePointerEx(file, where, 0, 0), 17);
    if (writing)
        CHECK(WriteFile(file, &value, 4, &count, 0) && count == 4, 18);
    else
        CHECK(ReadFile(file, &data, 4, &count, 0) && count == 4 && data == value, 19);
}
static void check_first(H h) {
    mark(h, 0, 0x7778, 0);
    mark(h, limit / 2 - 8, 0, 0);
    mark(h, limit / 2 - 4, 0x456123, 0);
}
void start(void) {
    const W *s = GetCommandLineW();
    U len = 0;
    while (s[len])
        len++;
    CHECK(len >= 4 && s[len - 3] == ' ' && s[len - 2] >= '0' && s[len - 2] <= '4', 20);
    limit = 65536ull << (s[len - 2] - '0');
    U phase = s[len - 1];
    CHECK(phase == 'A' || phase == 'B' || phase == 'C', 21);
    H h = open_file(first, phase == 'A' ? 1 : 3);
    Q length;
    if (phase == 'A') {
        volume(h, 0);
        Q size = limit - 1;
        CHECK(SetFileInformationByHandle(h, 5, &size, 8), 22);
        CHECK(GetFileSizeEx(h, &length) && !length, 23);
        volume(h, limit);
        H f = open_file(second, 1);
        U n;
        CHECK(!WriteFile(f, "x", 1, &n, 0) && GetLastError() == 112, 24);
        CHECK(CloseHandle(f) && DeleteFileW(second), 25);
        mark(h, limit - 4, 0x9911, 1);
        CHECK(!WriteFile(h, "!", 1, &n, 0) && GetLastError() == 112, 26);
        mark(h, 0, 0x7778, 1);
        mark(h, limit / 2 - 4, 0x456123, 1);
        CHECK(GetFileSizeEx(h, &length) && length == limit, 27);
    } else if (phase == 'B') {
        volume(h, limit);
        CHECK(GetFileSizeEx(h, &length) && length == limit, 28);
        check_first(h);
        mark(h, limit / 2, 0, 0);
        mark(h, limit - 4, 0x9911, 0);
        if (limit > 65536)
            CHECK(!CreateFileMappingW(h, 0, 2, 0, 0, 0) && GetLastError() == 8, 29);
        CHECK(!CopyFileW(first, second, 1) && GetLastError() == 112, 30);
        CHECK(SetFilePointerEx(h, limit / 2, 0, 0) && SetEndOfFile(h), 31);
        volume(h, limit / 2);
        CHECK(CopyFileW(first, second, 1), 32);
        volume(h, limit);
    } else {
        volume(h, limit);
        CHECK(GetFileSizeEx(h, &length) && length == limit / 2, 33);
        check_first(h);
        H f = open_file(second, 3);
        CHECK(GetFileSizeEx(f, &length) && length == limit / 2, 34);
        check_first(f);
        CHECK(CloseHandle(f) && DeleteFileW(second), 35);
        volume(h, limit / 2);
        CHECK(SetFilePointerEx(h, limit, 0, 0) && SetEndOfFile(h), 36);
        mark(h, limit - 4, 0, 0);
        volume(h, limit);
    }
    CHECK(CloseHandle(h), 37);
    if (phase == 'C')
        CHECK(DeleteFileW(first), 38);
    ExitProcess(0);
}
