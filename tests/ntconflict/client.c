// Synchronous NT file operations in our own disposable working directory.
// Record the status, the two output fields, both signals and the cursor.
#include "../rangeevents/events.h"
typedef struct {
    D status, pad;
    Q bytes;
} Result;
_Static_assert(sizeof(Result) == 16, "Win64 IO_STATUS_BLOCK");
API D NtReadFile(H, H, H, H, Result *, void *, D, const Q *, D *);
API D NtWriteFile(H, H, H, H, Result *, const void *, D, const Q *, D *);
static void sample(H f, H event, D flags, Q at, int write) {
    CHECK(flags & 2 ? SetEvent(event) : ResetEvent(event), 6);
    CHECK(SetFilePointerEx(f, 9, 0, 0), 7);
    H e = flags & 1 ? event : 0;
    D data = 0x51525354;
    Result block = {55, 0xabcdef, 66};
    D rc = write ? NtWriteFile(f, e, 0, 0, &block, &data, 2, &at, 0)
                 : NtReadFile(f, e, 0, 0, &block, &data, 2, &at, 0);
    note(rc);
    note(block.status);
    note(block.pad);
    note((D)block.bytes);
    note(data);
    note(WaitForSingleObject(f, 0));
    note(WaitForSingleObject(event, 0));
    Q pos = 0;
    CHECK(SetFilePointerEx(f, 0, &pos, 1), 8);
    note((D)pos);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e && LockFile(a, 2, 0, 4, 0), 9);
    for (D i = 0; i < 3; i++) {
        D flags = i < 2 ? i : 3;
        sample(b, e, flags, 2, 0);
        sample(b, e, flags, 2, 1);
    }
    sample(b, e, 1, 1, 1);
    sample(b, e, 1, 5, 0);
    sample(b, e, 1, 6, 1);
    sample(b, e, 1, 6, 0);
    CHECK(UnlockFile(a, 2, 0, 4, 0), 10);
    sample(b, e, 1, 2, 1);
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b) && CloseHandle(e) && DeleteFileW(path), 11);
    finish();
}
