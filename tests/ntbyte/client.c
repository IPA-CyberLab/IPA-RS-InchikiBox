// The Win32 and native entry points must operate on the same open file.
// All native calls use a synchronous handle, a zero key and no completion.
#include "../bytelock/file.h"
typedef struct {
    Q status, n;
} Result;
API D NtLockFile(H, H, H, H, Result *, const Q *, const Q *, D, Byte, Byte);
API D NtUnlockFile(H, Result *, const Q *, const Q *, D);
API D NtReadFile(H, H, H, H, Result *, void *, D, const Q *, D *);
API D NtWriteFile(H, H, H, H, Result *, const void *, D, const Q *, D *);
API D RtlNtStatusToDosError(D);
static void observe(D rc, Result *io) {
    note(rc);
    note((D)io->status);
    note((D)io->n);
    note(RtlNtStatusToDosError(rc));
}
static void change(H f, Q at, Q bytes, int mode) {
    Result out = {55, 66};
    D rc = mode ? NtLockFile(f, 0, 0, 0, &out, &at, &bytes, 0, 1, mode == 2)
                : NtUnlockFile(f, &out, &at, &bytes, 0);
    observe(rc, &out);
}
static void access_range(H f, Q at, int write) {
    D data = 0x41424344;
    Result out = {55, 66};
    D rc = write ? NtWriteFile(f, 0, 0, 0, &out, &data, 4, &at, 0)
                 : NtReadFile(f, 0, 0, 0, &out, &data, 4, &at, 0);
    observe(rc, &out);
    note(data);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3);
    change(a, 4, 4, 2);
    transfer(b, 3, 4, 0);
    change(b, 4, 1, 1);
    access_range(a, 4, 0);
    access_range(b, 4, 1);
    access_range(b, 0, 0);
    access_range(b, 2, 0);
    result(UnlockFile(a, 4, 0, 4, 0));
    change(b, 1, 3, 1);
    access_range(a, 1, 0);
    access_range(b, 1, 1);
    change(b, 1, 2, 0);
    change(b, 1, 3, 0);
    change(b, 1, 3, 0);
    result(LockFile(b, 1, 0, 4, 0));
    change(b, 1, 4, 0);
    change(a, 0x100000001ull, 0x200000000ull, 2);
    change(b, 0x300000000ull, 1, 2);
    change(a, 0x100000001ull, 0x200000000ull, 0);
    transfer(a, 0, 10, 0);
    CHECK(CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 10);
    finish();
}
