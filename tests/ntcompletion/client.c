// Compare ordinary transfers to cache hits, end of file and a locked file
// before and after release. All bytes and notifications are process-local.
#include "io.h"
static void sample(H f, H event, Q offset, int write) {
    if (event)
        CHECK(ResetEvent(event), 12);
    CHECK(SetFilePointerEx(f, 9, 0, 0), 13);
    Result block = {55, 0xabcdef, 66};
    D data = 0x51525354;
    D rc = write ? NtWriteFile(f, event, 0, 0, &block, &data, 2, &offset, 0)
                 : NtReadFile(f, event, 0, 0, &block, &data, 2, &offset, 0);
    note(rc);
    note(block.status);
    note(block.pad);
    note((D)block.bytes);
    note(data);
    note(WaitForSingleObject(f, 0));
    note(event ? WaitForSingleObject(event, 0) : ~0u);
    Q pos = 0;
    CHECK(SetFilePointerEx(f, 0, &pos, 1), 14);
    note((D)pos);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 15);
    sample(b, 0, 0, 0);
    sample(b, 0, 0, 1);
    sample(b, e, 0, 0);
    sample(b, e, 0, 1);
    sample(b, e, 10, 0);
    sample(b, e, 10, 1);
    CHECK(LockFile(a, 1, 0, 2, 0), 16);
    sample(b, e, 5, 0);
    sample(b, e, 5, 1);
    sample(b, e, 0, 0);
    CHECK(UnlockFile(a, 1, 0, 2, 0), 17);
    sample(b, e, 0, 0);
    sample(b, e, 5, 1);
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b) && CloseHandle(e) && DeleteFileW(path), 18);
    finish();
}
