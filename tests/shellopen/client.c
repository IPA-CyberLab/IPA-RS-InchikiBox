// Runtime only. Reopen the file using the other architecture's legacy API.
#include "../shellpath/api.h"
static W path[260], contents[32];
void start(void) {
    CHECK(SHGetSpecialFolderPathW(0, path, 5, 0), 1);
    U n = len(path);
    const W tail[] = L"\\文書\\予定\\手紙.txt";
    CHECK(n + COUNT(tail) < 260, 2);
    for (U i = 0; i < COUNT(tail); ++i)
        path[n + i] = tail[i];
    H f = CreateFileW(path, 0x80000000, 1, 0, 3, 0, 0);
    CHECK(f != (H)-1, 3);
    U count = 0;
    CHECK(ReadFile(f, contents, sizeof contents, &count, 0) && CloseHandle(f), 4);
    CHECK(count == sizeof L"腕からの手紙", 5);
#ifdef _M_ARM64
    CHECK(same(contents, L"机からの手紙"), 6);
#else
    CHECK(same(contents, L"腕からの手紙"), 6);
#endif
    W *saved = 0;
    CHECK(SHGetKnownFolderPath(&local, 0, 0, &saved) == 0 &&
              same(saved, L"C:\\Inchiki\\AppData\\Local"),
          7);
    CoTaskMemFree(saved);
    CHECK(!SHGetFolderPathW(0, 26, 0, 0, path) && same(path, L"C:\\Inchiki\\AppData\\Roaming"), 8);
    note(count);
    done();
}
