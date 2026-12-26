#include "../ntscan/directory.h"
static void info(U kind, U size) {
    prepare();
    note(NtQueryInformationFile(directory, &io, &data, size, kind));
    note(io.status);
    note((U)io.information);
    if (kind == 4)
        note(data.x[8]);
    if (kind == 5) {
        note(data.q[0] == 0);
        note(data.q[1] == 0);
        note(data.x[4]);
        note(data.b[20]);
        note(data.b[21]);
    }
    if (kind == 6)
        note(data.q[0] != 0);
    if (kind == 8)
        note(data.x[0]);
    if (kind == 14)
        note(data.q[0] == 0);
}
void start(void) {
    setup();
    info(4, 40);
    info(5, 24);
    info(6, 8);
    info(8, 4);
    info(14, 8);
    prepare();
    note(GetFileInformationByHandle(directory, &data));
    note(data.x[0]);
    note(data.x[10]);
    prepare();
    note(GetFileInformationByHandleEx(directory, 18, &data, 24));
    note(data.q[1] != 0);
    prepare();
    Q bytes = 0;
    note(GetFileSizeEx(directory, &bytes));
    note(GetLastError());
    note(bytes == 0);
    U n = MARK;
    prepare();
    note(ReadFile(directory, &data, 1, &n, 0));
    note(GetLastError());
    note(n);
    prepare();
    H h = CreateFileW(folder, 0, 7, 0, 3, 128, 0);
    note(h == INVALID);
    note(GetLastError());
    if (h != INVALID)
        CHECK(CloseHandle(h), 89);
    prepare();
    h = CreateFileW(L"列挙\\alpha.txt", 1, 7, 0, 3, 0x02000000, 0);
    note(h != INVALID);
    note(GetLastError());
    if (h != INVALID)
        CHECK(CloseHandle(h), 89);
    prepare();
    h = CreateFileW(L"列挙\\", 1, 7, 0, 3, 0x02000000, 0);
    note(h != INVALID);
    note(GetLastError());
    if (h != INVALID)
        CHECK(CloseHandle(h), 89);
    end_scan();
}
