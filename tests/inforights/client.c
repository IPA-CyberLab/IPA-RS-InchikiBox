#include "../handleinfo/api.h"
static void access_probe(U mode) {
    prepare();
    H h = CreateFileW(path, mode, 7, 0, 3, 128, 0);
    note(h != INVALID);
    note(GetLastError());
    if (h == INVALID)
        return;
    note(GetFileInformationByHandle(h, &data));
    note(GetFileInformationByHandleEx(h, 0, &data, 40));
    note(GetFileInformationByHandleEx(h, 1, &data, 24));
    note(GetFileInformationByHandleEx(h, 2, &data, sizeof data));
    note(GetFileInformationByHandleEx(h, 9, &data, 8));
    note(GetFileInformationByHandleEx(h, 18, &data, 24));
    note(NtQueryInformationFile(h, &io, &data, 40, 4));
    note(NtQueryInformationFile(h, &io, &data, 56, 34));
    note(NtQueryInformationFile(h, &io, &data, 8, 6));
    Q t = 0;
    note(GetFileTime(h, &t, 0, 0));
    t = 133433000000000000ull;
    note(SetFileTime(h, &t, 0, 0));
    for (U i = 0; i < 5; i++)
        data.q[i] = 0;
    data.q[1] = t;
    note(SetFileInformationByHandle(h, 0, &data, 40));
    U n;
    note(ReadFile(h, &data, 1, &n, 0));
    CHECK(CloseHandle(h), 93);
}
void start(void) {
    begin();
    access_probe(0);
    access_probe(128);
    access_probe(256);
    access_probe(0x40000000u);
    access_probe(0x80000000u);
    access_probe(1);
    finish();
}
