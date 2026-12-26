#include "../handleinfo/api.h"
// Interoperate by persisting the volume serial and 128-bit identifier
// in the contents of the same file. No machine-specific expected value.
static Q identity[3], saved[3];
void start(void) {
    H f = CreateFileW(path, ACCESS, 7, 0, 4, 128, 0);
    U previous = GetLastError();
    CHECK(f != INVALID && (previous == 0 || previous == 183), 1);
    file = f;
    CHECK(GetFileInformationByHandleEx(file, 18, identity, 24), 2);
    CHECK(identity[0] && identity[1], 3);
    U bytes = 0;
    if (previous == 0) {
        CHECK(WriteFile(file, identity, 24, &bytes, 0) && bytes == 24, 4);
        CHECK(CloseHandle(file), 5);
        CHECK(SetFileAttributesW(path, 0x22), 6);
        note(1);
    } else {
        CHECK(ReadFile(file, saved, 24, &bytes, 0) && bytes == 24, 7);
        for (U i = 0; i < 3; i++)
            CHECK(saved[i] == identity[i], 8);
        CHECK(GetFileAttributesW(path) == 0x22, 9);
        prepare();
        CHECK(!NtQueryInformationFile(file, &io, &data, 8, 6) && data.q[0] == saved[1], 10);
        CHECK(CloseHandle(file) && SetFileAttributesW(path, 32) && DeleteFileW(path), 11);
        note(2);
    }
    U sent = 0;
    char c = '0' + output[0];
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &sent, 0) && sent == 1, 12);
    ExitProcess(0);
}
