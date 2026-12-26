#include "../handleinfo/api.h"
static Q serial, index;
static Q id(H h) {
    Q result[3] = {0};
    note(GetFileInformationByHandleEx(h, 18, result, sizeof result));
    note(result[1] != 0 && result[2] == 0);
    if (!serial)
        serial = result[0];
    note(result[0] == serial);
    return result[1];
}
static void name(H h, const W *suffix, U len) {
    prepare();
    note(NtQueryInformationFile(h, &io, &data, sizeof data, 9));
    note(io.status);
    note(io.information == data.x[0] + 4);
    U size = data.x[0] / 2;
    CHECK(size >= len && size < 510, 93);
    U start = size - len;
    U equal = 1;
    for (U i = 0; i < len; i++)
        equal &= data.w[2 + start + i] == suffix[i];
    note(equal);
}
void start(void) {
    begin();
    const W *moved = L"名前変更.txt", *copy = L"写し.bin";
    index = id(file);
    name(file, L"\\書類7.TXT", 8);
    H h = CreateFileW(path, 0x80000000u, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 94);
    note(id(h) == index);
    CHECK(CloseHandle(h), 95);
    note(CopyFileW(path, copy, 1));
    h = CreateFileW(copy, 0x80000000u, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 96);
    Q other = id(h);
    note(other != index);
    CHECK(CloseHandle(h), 97);
    CHECK(CloseHandle(file), 98);
    note(MoveFileW(path, moved));
    file = CreateFileW(moved, ACCESS, 7, 0, 3, 128, 0);
    CHECK(file != INVALID, 99);
    note(id(file) == index);
    name(file, L"\\名前変更.txt", 9);
    CHECK(CloseHandle(file) && DeleteFileW(moved), 101);
    // Removing an earlier file can compact broker storage.
    h = CreateFileW(copy, 0x80000000u, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 102);
    note(id(h) == other);
    CHECK(CloseHandle(h) && DeleteFileW(copy), 103);
    begin();
    Q fresh = id(file);
    note(fresh != index && fresh != other);
    finish();
}
