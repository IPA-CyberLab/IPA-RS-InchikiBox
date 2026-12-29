// Put a caller-supplied probe in a newly created child directory.
#include "../msipkg/output.h"
API int CreateDirectoryW(const W *, void *);
API int ReadFile(Q, void *, D, D *, void *);
static B data[1024];
void start(void) {
    Q input = GetStdHandle(-10);
    CHECK(CreateDirectoryW(L"GuestApp\\My Tools", 0), 30);
    Q file = CreateFileW(L"GuestApp\\My Tools\\probe.exe", 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(file != (Q)-1, 31);
    D total = 0;
    for (;;) {
        D count = 0, written = 0;
        CHECK(ReadFile(input, data, sizeof(data), &count, 0), 32);
        if (!count)
            break;
        CHECK(total + count <= 8192 && WriteFile(file, data, count, &written, 0) &&
                  written == count,
              33);
        total += count;
    }
    CHECK(total && CloseHandle(file), 34);
    number(total);
    finish(0);
}
