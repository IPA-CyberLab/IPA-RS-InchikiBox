// Reopen a staged file through Win32 only. Probe both ends without printing
// or loading its contents. The path is supplied as a single command tail.
#include "../msipkg/output.h"
API int GetFileSizeEx(Q, Q *);
API int SetFilePointerEx(Q, Q, Q *, D);
API int ReadFile(Q, void *, D, D *, void *);
API D GetFileAttributesW(const W *);
void start(void) {
    const W *path = GetCommandLineW();
    int quoted = 0;
    while (*path) {
        if (*path == '"')
            quoted = !quoted;
        if (*path == ' ' && !quoted)
            break;
        path++;
    }
    CHECK(*path && *++path, 10);
    CHECK(GetFileAttributesW(path) == 0x21, 11);
    Q file = CreateFileW(path, 0x80000000, 7, 0, 3, 0x80, 0);
    CHECK(file != ~0ull, 12);
    Q len = 0;
    CHECK(GetFileSizeEx(file, &len) && len && len <= 0xffffffffu, 13);
    unsigned char data[2];
    D received = 0;
    CHECK(ReadFile(file, data, 1, &received, 0) && received == 1, 14);
    CHECK(SetFilePointerEx(file, len - 1, 0, 0), 15);
    CHECK(ReadFile(file, data, 2, &received, 0) && received == 1, 16);
    CHECK(ReadFile(file, data, 1, &received, 0) && !received, 17);
    CHECK(CloseHandle(file), 18);
    append("bytes=");
    number((D)len);
    finish(0);
}
