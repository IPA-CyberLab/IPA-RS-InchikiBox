// Observe same-file moves without assuming that success changes spelling.
// Only use one newly created file in a private, initially empty directory.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
API D GetFinalPathNameByHandleW(Q, W *, D, D);
static const W src[] = L"case.bin", cap[] = L"CASE.BIN";
static W path[1024];
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static Q identity(Q h) {
    D info[13];
    CHECK(h != BAD && GetFileInformationByHandle(h, info), 1);
    return ((Q)info[11] << 32) | info[12];
}
static void trial(D uppercase, D replace, D kind) {
    D n = 0, value = 0x23811fac;
    Q h = CreateFileW(src, 0xc0000000, 7, 0, 1, 128, 0);
    Q id = identity(h);
    CHECK(WriteFile(h, &value, 4, &n, 0) && n == 4 && CloseHandle(h), 2);
    if (kind == 3)
        CHECK(SetFileAttributesW(src, 1), 3);
    Q handle = BAD;
    if (kind == 1 || kind == 2) {
        handle = CreateFileW(src, 0x80000000, kind == 1 ? 7 : 3, 0, 3, 128, 0);
        CHECK(handle != BAD && identity(handle) == id, 4);
    }
    int ok = MoveFileExW(src, uppercase ? cap : src, replace);
    field(ok ? 0 : GetLastError());
    if (handle != BAD)
        CHECK(CloseHandle(handle), 5);
    Q result = CreateFileW(src, 0x80000000, 7, 0, 3, 128, 0);
    field(identity(result) == id);
    n = GetFinalPathNameByHandleW(result, path, 1024, 0);
    CHECK(n >= 8 && n < 1024, 6);
    field(path[n - 8]);
    D got = 0;
    field(ReadFile(result, &got, 4, &n, 0) && n == 4 && got == value);
    CHECK(CloseHandle(result), 7);
    if (kind == 3)
        CHECK(SetFileAttributesW(src, 128), 8);
    CHECK(DeleteFileW(src), 9);
}
void start(void) {
    for (D upper = 0; upper < 2; upper++)
        for (D replace = 0; replace < 2; replace++)
            for (D kind = 0; kind < 4; kind++)
                trial(upper, replace, kind);
    finish(0);
}
