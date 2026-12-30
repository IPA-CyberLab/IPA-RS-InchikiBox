// Only handles returned by Win32 in this process. Never use a host path.
#include "../ucrtdll/api.h"
typedef struct {
    Q status, done, offset;
    H event;
} Io;
_Static_assert(sizeof(Io) == 32, "Win64 OVERLAPPED");
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API int ReadFile(H, void *, D, D *, H);
API int SetFilePointerEx(H, Q, Q *, D);
API D GetLastError(void);
API int LockFile(H, D, D, D, D);
API int UnlockFile(H, D, D, D, D);
API int LockFileEx(H, D, D, D, D, Io *);
API int UnlockFileEx(H, D, D, D, Io *);
static const W path[] = L"LocalRanges.dat";
static H fresh(D access, D mode) {
    H f = CreateFileW(path, access, 3, 0, mode, 0x80, 0);
    CHECK(f != (H)-1, 1);
    return f;
}
static H create(void) {
    H f = fresh(0xc0000000, 1);
    D written = 0;
    CHECK(WriteFile(f, "0123456789", 10, &written, 0) && written == 10, 2);
    return f;
}
static void result(int ok) {
    note(ok ? 0 : GetLastError());
}
static void transfer(H h, D pos, D count, int write) {
    char bytes[] = "abcdefghij";
    CHECK(count <= 10 && SetFilePointerEx(h, pos, 0, 0), 3);
    D n = 77;
    result(write ? WriteFile(h, bytes, count, &n, 0) : ReadFile(h, bytes, count, &n, 0));
    note(n);
    Q cursor;
    CHECK(SetFilePointerEx(h, 0, &cursor, 1), 4);
    note((D)cursor);
    D tag = 0;
    for (D i = 0; i < count; i++)
        tag = tag * 31 + (Byte)bytes[i];
    note(tag);
}
