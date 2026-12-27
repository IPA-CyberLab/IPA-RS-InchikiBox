// The harness provides a new empty working directory for every invocation.
#include "../shellpath/api.h"
static W wide[260];
static char narrow[260];
void start(void) {
    U n = GetCurrentDirectoryW(260, wide);
    CHECK(n && n < 200, 1);
    const W a[] = L"\\IBtree\\one\\two";
    for (U i = 0; i < COUNT(a); ++i)
        wide[n + i] = a[i];
    note(SHCreateDirectoryExW(0, wide, 0));
    note((GetFileAttributesW(wide) & 16) != 0);
    note(SHCreateDirectoryExW(0, wide, 0));
    CHECK(RemoveDirectoryW(wide), 2);
    wide[n + 11] = 0;
    CHECK(RemoveDirectoryW(wide), 3);
    wide[n + 7] = 0;
    CHECK(RemoveDirectoryW(wide), 4);
    U k = GetCurrentDirectoryA(260, narrow);
    CHECK(k && k < 200, 5);
    const char b[] = "\\IBtree\\more";
    for (U i = 0; i < COUNT(b); ++i)
        narrow[k + i] = b[i];
    note(SHCreateDirectoryExA(0, narrow, 0));
    note(SHCreateDirectoryExA(0, narrow, 0));
    CHECK(RemoveDirectoryA(narrow), 6);
    narrow[k + 7] = 0;
    CHECK(RemoveDirectoryA(narrow), 7);
    U failed = SHCreateDirectoryExW(0, L"relative", 0);
    note(failed);
    if (!failed)
        CHECK(RemoveDirectoryW(L"relative"), 8);
    done();
}
