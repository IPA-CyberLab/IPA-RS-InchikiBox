// Record the path-based APIs separately from FileRenameInformation.
// The requesting process and observer use distinct file objects.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
API int MoveFileExA(const char *, const char *, D);
static const W src[] = L"source.bin", dst[] = L"target.bin";
static D calls;
static D progress(Q total, Q done, Q stream, Q copied, D index, D why, Q a, Q b, void *data) {
    (void)total;
    (void)done;
    (void)stream;
    (void)copied;
    (void)index;
    (void)why;
    (void)a;
    (void)b;
    CHECK(data == &calls, 9);
    ++calls;
    return 0;
}
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static Q identity(Q f) {
    D info[13];
    CHECK(f != BAD && GetFileInformationByHandle(f, info), 1);
    return ((Q)info[11] << 32) | info[12];
}
static Q make(const W *path, D x) {
    Q h = CreateFileW(path, 0xc0000000, 7, 0, 1, 128, 0);
    Q id = identity(h);
    D n;
    CHECK(WriteFile(h, &x, 4, &n, 0) && n == 4 && CloseHandle(h), 2);
    return id;
}
static void trial(int mode, int hold, D share) {
    Q first = make(src, 101), second = make(dst, 202);
    Q f = CreateFileW(hold ? dst : src, 0x80000000, share, 0, 3, 128, 0);
    CHECK(first != second && identity(f) == (hold ? second : first), 3);
    calls = 0;
    int ok = mode == 0   ? MoveFileExW(src, dst, 1)
             : mode == 1 ? MoveFileExA("source.bin", "target.bin", 1)
                         : MoveFileWithProgressW(src, dst, progress, &calls, 1);
    field(ok ? 0 : GetLastError());
    field(calls);
    D got = 0, n = 0;
    field(identity(f) == (hold ? second : first) && ReadFile(f, &got, 4, &n, 0) && n == 4 &&
          got == (hold ? 202u : 101u));
    CHECK(CloseHandle(f), 4);
    int gone = GetFileAttributesW(src) == ~0u;
    field(gone);
    Q latest = CreateFileW(dst, 0x80000000, 7, 0, 3, 128, 0);
    field(identity(latest) == first);
    CHECK(CloseHandle(latest) && DeleteFileW(dst), 5);
    CHECK(gone || DeleteFileW(src), 6);
}
void start(void) {
    for (int mode = 0; mode < 3; mode++)
        for (int hold = 0; hold < 2; hold++) {
            trial(mode, hold, 7);
            trial(mode, hold, 3);
            trial(mode, hold, 0);
        }
    finish(0);
}
