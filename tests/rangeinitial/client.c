// Compare each open disposition on an empty file in the private directory.
// Only the first column can be sampled before the first I/O on this open.
#include "../ucrtdll/api.h"
typedef struct {
    Q status, done, offset;
    H event;
} Io;
_Static_assert(sizeof(Io) == 32, "Win64 OVERLAPPED");
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, D, int, D);
API int LockFileEx(H, D, D, D, D, Io *);
API int UnlockFileEx(H, D, D, D, Io *);
API int SetFileCompletionNotificationModes(H, Byte);
API D WaitForSingleObject(H, D);
API D GetLastError(void);
static const W path[] = L"LocalInitial.dat";
static H blank(D how, D flags) {
    H f = CreateFileW(path, 0xc0000000, 3, 0, how, 0x80 | flags, 0);
    CHECK(f != (H)-1, 1);
    return f;
}
static void sample(int exists, D how, D flags) {
    if (exists)
        CHECK(CloseHandle(blank(1, 0)), 2);
    H f = blank(how, flags);
    note(WaitForSingleObject(f, 0));
    H me = GetCurrentProcess(), copy;
    CHECK(DuplicateHandle(me, f, me, &copy, 0, 0, 2), 3);
    Io request = {.offset = 8};
    CHECK(LockFileEx(f, 3, 0, 2, 0, &request), 4);
    note(WaitForSingleObject(copy, 0));
    note(SetFileCompletionNotificationModes(copy, 2) ? 0 : GetLastError());
    note(WaitForSingleObject(f, 0));
    CHECK(UnlockFileEx(copy, 0, 2, 0, &request), 5);
    note(WaitForSingleObject(f, 0));
    CHECK(CloseHandle(f), 6);
    note(WaitForSingleObject(copy, 0));
    CHECK(CloseHandle(copy) && DeleteFileW(path), 7);
}
void start(void) {
    for (D i = 0; i < 2; i++) {
        D flags = i ? 0x40000000u : 0;
        sample(0, 1, flags);
        sample(0, 2, flags);
        sample(0, 4, flags);
        for (D how = 2; how <= 5; how++)
            sample(1, how, flags);
    }
    finish();
}
