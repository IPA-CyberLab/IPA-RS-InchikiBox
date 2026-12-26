// Standalone installer for the two unchanged folio executables. The Windows
// comparison only operates inside a private disposable directory.
typedef void *H;
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
#define API __declspec(dllimport)
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int FlushFileBuffers(H);
API int DeleteFileW(const W *);
API int CloseHandle(H);
API U GetLastError(void);
API W *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(U);
#include "payload.h"

static U install(const W *name, const B *contents, U bytes) {
    H f = CreateFileW(name, 0x40000000, 0, 0, 1, 128, 0);
    if (f == (H)-1)
        return GetLastError() == 80 ? 80 : 1;
    U n;
    int success = WriteFile(f, contents, bytes, &n, 0) && n == bytes && FlushFileBuffers(f);
    if (!CloseHandle(f))
        return 2;
    if (!success)
        return DeleteFileW(name) ? 3 : 4;
    return 0;
}
static B buffer[16384];
static int verify(const W *name, const B *contents, U bytes) {
    H f = CreateFileW(name, 0x80000000, 0, 0, 3, 128, 0);
    if (f == (H)-1)
        return 0;
    U n;
    int success = ReadFile(f, buffer, bytes + 1, &n, 0) && n == bytes;
    if (!CloseHandle(f) || !success)
        return 0;
    for (U i = 0; i < bytes; i++)
        if (buffer[i] != contents[i])
            return 0;
    return 1;
}
static int remove_selected(void) {
    const W *cmd = GetCommandLineW();
    int quote = 0;
    while (*cmd && (quote || (*cmd != ' ' && *cmd != '\t'))) {
        if (*cmd == '"')
            quote = !quote;
        cmd++;
    }
    while (*cmd == ' ' || *cmd == '\t')
        cmd++;
    if (!*cmd)
        return 0;
    const W *opt = L"--remove";
    while (*opt && *opt == *cmd) {
        opt++;
        cmd++;
    }
    if (*opt || *cmd)
        ExitProcess(9);
    return 1;
}
void start(void) {
    _Static_assert(sizeof x86_64 < sizeof buffer && sizeof aarch64 < sizeof buffer, "image size");
    const W *x = L"x86_64.exe", *a = L"aarch64.exe";
    if (remove_selected()) {
        if (!verify(x, x86_64, sizeof x86_64) || !verify(a, aarch64, sizeof aarch64))
            ExitProcess(5);
        if (!DeleteFileW(a) || !DeleteFileW(x))
            ExitProcess(6);
        ExitProcess(0);
    }
    U first = install(x, x86_64, sizeof x86_64);
    if (first)
        ExitProcess(first);
    U second = install(a, aarch64, sizeof aarch64);
    if (second && !DeleteFileW(x))
        ExitProcess(7);
    ExitProcess(second);
}
