// Use the same scoped volume across two different guest architectures.
#include "../msipkg/output.h"
API D GetFileAttributesW(const W *);
API int SetFileAttributesW(const W *, D);
API D GetLastError(void);
API int ReadFile(Q, void *, D, D *, void *);
static const W path[] = L"created.bin";
static const W other[] = L"ordinary.bin";
#define BAD (~(Q)0)
void start(void) {
    Q h;
    D n;
    if (!private_profile()) {
        h = CreateFileW(path, 0xc0000000, 7, 0, 1, 1, 0);
        CHECK(h != BAD && WriteFile(h, "made", 4, &n, 0) && n == 4 && CloseHandle(h), 1);
        CHECK((GetFileAttributesW(path) & 33) == 33, 2);
        h = CreateFileW(other, 0xc0000000, 7, 0, 4, 128, 0);
        CHECK(h != BAD && CloseHandle(h), 3);
        h = CreateFileW(other, 0x80000000, 7, 0, 3, 1, 0);
        CHECK(h != BAD && CloseHandle(h) && !(GetFileAttributesW(other) & 1), 4);
        append("created");
    } else {
        CHECK((GetFileAttributesW(path) & 33) == 33, 5);
        CHECK(CreateFileW(path, 0x40000000, 7, 0, 3, 128, 0) == BAD && GetLastError() == 5, 6);
        CHECK(!DeleteFileW(path) && GetLastError() == 5, 7);
        h = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
        D data = 0;
        CHECK(h != BAD && ReadFile(h, &data, 4, &n, 0) && n == 4 && data == 0x6564616d, 8);
        CHECK(CloseHandle(h), 9);
        CHECK(SetFileAttributesW(path, 128) && DeleteFileW(path), 10);
        h = CreateFileW(other, 0x40000000, 7, 0, 4, 1, 0);
        CHECK(h != BAD && CloseHandle(h) && !(GetFileAttributesW(other) & 1), 11);
        CHECK(DeleteFileW(other), 12);
        append("readback");
    }
    finish(0);
}
