#include "../handleinfo/api.h"
#define EPOCH 133431080000000000ull
static void check_basic(Q created, Q accessed, Q written, Q changed) {
    prepare();
    note(NtQueryInformationFile(file, &io, &data, 40, 4));
    note(io.status);
    note(io.information);
    note(data.q[0] == created);
    note(data.q[1] == accessed);
    note(data.q[2] == written);
    note(changed ? data.q[3] == changed : data.q[3] >= EPOCH);
    note(data.x[8]);
    note(GetFileAttributesW(path));
    note(GetFileAttributesExW(path, 0, &data));
    note(data.x[0]);
}
static void size(void) {
    Q n = 0, pos = 0;
    note(GetFileSizeEx(file, &n));
    note(n);
    note(SetFilePointerEx(file, 0, &pos, 1));
    note(pos);
}
void start(void) {
    begin();
    prepare();
    for (U i = 0; i < 4; i++)
        data.q[i] = EPOCH + i;
    data.x[8] = 0x22;
    data.x[9] = 0;
    note(SetFileInformationByHandle(file, 0, &data, 40));
    note(GetLastError());
    check_basic(EPOCH, EPOCH + 1, EPOCH + 2, EPOCH + 3);
    prepare();
    data.q[0] = data.q[1] = 0;
    data.q[2] = EPOCH + 99;
    data.q[3] = EPOCH + 120;
    data.x[8] = 4;
    data.x[9] = 0;
    note(NtSetInformationFile(file, &io, &data, 40, 4));
    note(io.status);
    note(io.information);
    check_basic(EPOCH, EPOCH + 1, EPOCH + 99, EPOCH + 120);
    note(SetFileAttributesW(path, 128));
    note(GetFileAttributesW(path));
    Q eof = 641;
    prepare();
    note(SetFileInformationByHandle(file, 6, &eof, 8));
    note(GetLastError());
    size();
    U n;
    note(ReadFile(file, &data, 512, &n, 0));
    note(n);
    note(!data.q[0] && !data.q[63]);
    eof = 5;
    prepare();
    note(SetFileInformationByHandle(file, 6, &eof, 8));
    note(GetLastError());
    size();
    eof = (Q)-5;
    prepare();
    note(SetFileInformationByHandle(file, 6, &eof, 8));
    note(GetLastError());
    size();
    prepare();
    note(SetFileInformationByHandle(file, 6, &eof, 7));
    note(GetLastError());
    note(SetFileAttributesW(path, 1));
    note(GetFileAttributesW(path));
    SetLastError(MARK);
    H h = CreateFileW(path, 0x40000000u, 7, 0, 3, 128, 0);
    note(h != INVALID);
    note(GetLastError());
    if (h != INVALID)
        note(CloseHandle(h));
    SetLastError(MARK);
    note(DeleteFileW(path));
    note(GetLastError());
    CHECK(SetFileAttributesW(path, 32), 95);
    finish();
}
