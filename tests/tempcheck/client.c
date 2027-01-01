#include "../filechange/api.h"
#include "../temphold/paths.h"
API Q GetStdHandle(D);
API int GetFileSizeEx(Q, Q *);
static void absent(const W *file) {
    CHECK(CreateFileW(file, 0x80000000, 7, 0, 3, 128, 0) == ~0ull && GetLastError() == 2, 1);
}
void start(void) {
    absent(TEMP);
    absent(RENAMED);
    Q saved = CreateFileW(SAVED, 0x80000000, 7, 0, 3, 128, 0), size;
    unsigned char data[128];
    D n;
    CHECK(saved != ~0ull && GetFileSizeEx(saved, &size) && size == sizeof data, 2);
    CHECK(ReadFile(saved, data, sizeof data, &n, 0) && n == sizeof data && CloseHandle(saved), 3);
    CHECK(WriteFile(GetStdHandle(-11), data, sizeof data, &n, 0) && n == sizeof data, 4);
    ExitProcess(0);
}
