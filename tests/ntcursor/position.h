// All files and handles belong to this process. The IOSB upper DWORD is
// an observation of the configured reference, not an application contract.
#include "../ntcompletion/io.h"
static void sample(H f, H event, Q at, D length, int write) {
    if (event)
        CHECK(ResetEvent(event), 12);
    CHECK(SetFilePointerEx(f, 6, 0, 0), 13);
    Result block = {55, 0xabcdef, 66};
    D data = 0x51525354;
    D rc = write ? NtWriteFile(f, event, 0, 0, &block, &data, length, &at, 0)
                 : NtReadFile(f, event, 0, 0, &block, &data, length, &at, 0);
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
static void close_all(H a, H b, H e) {
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b) && CloseHandle(e) && DeleteFileW(path), 18);
    finish();
}
