#include "../handleinfo/api.h"
// Observe both sides of a reversible delete request from a second handle.
static H peer;
static void check_file(H h) {
    prepare();
    note(NtQueryInformationFile(h, &io, &data, 24, 5));
    note(io.information);
    note(data.x[4]);
    note(data.b[20]);
    note(data.b[21]);
    prepare();
    note(GetFileInformationByHandleEx(h, 1, &data, 24));
    note(GetLastError());
    note(data.x[4]);
    note(data.b[20]);
    note(data.b[21]);
}
static void again(void) {
    SetLastError(MARK);
    H h = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    note(h != INVALID);
    note(GetLastError());
    if (h != INVALID)
        CHECK(CloseHandle(h), 95);
}
void start(void) {
    begin();
    peer = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(peer != INVALID, 94);
    B remove = 1;
    prepare();
    note(SetFileInformationByHandle(peer, 4, &remove, 1));
    note(GetLastError());
    check_file(peer);
    prepare();
    note(SetFileInformationByHandle(file, 4, &remove, 1));
    note(GetLastError());
    check_file(file);
    check_file(peer);
    again();
    remove = 0;
    prepare();
    note(NtSetInformationFile(file, &io, &remove, 1, 13));
    note(io.status);
    note(io.information);
    again();
    check_file(file);
    check_file(peer);
    remove = 1;
    prepare();
    note(NtSetInformationFile(file, &io, &remove, 1, 13));
    note(io.status);
    note(io.information);
    remove = 0;
    note(SetFileInformationByHandle(file, 4, &remove, 1));
    check_file(peer);
    CHECK(CloseHandle(peer), 96);
    finish();
}
