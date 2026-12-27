// Runtime only. Create a per-profile tree and a Japanese file. No Windows
// reference test may create files in a real person's profile.
#include "../shellpath/api.h"
static W text[260];
static void verify_env(const W *key, const Folder *id) {
    W *path = 0;
    CHECK(GetEnvironmentVariableW(key, text, 260) > 0, 11);
    CHECK(SHGetKnownFolderPath(id, 0, 0, &path) == 0 && same(path, text), 12);
    CoTaskMemFree(path);
}
void start(void) {
    W *path = 0;
    CHECK(SHGetKnownFolderPath(&personal, NoVerify, 0, &path) == 0 &&
              same(path, L"C:\\Inchiki\\Documents"),
          1);
    CHECK(GetFileAttributesW(path) == ~0u && GetLastError() == 2, 2);
    CoTaskMemFree(path);
    CHECK(SHGetKnownFolderPath(&personal, Create, 0, &path) == 0 && (GetFileAttributesW(path) & 16),
          3);
    U n = len(path);
    const W next[] = L"\\文書\\予定";
    CHECK(n + COUNT(next) < 230, 4);
    W *copy = CoTaskMemRealloc(path, 520);
    CHECK(copy && same(copy, L"C:\\Inchiki\\Documents"), 5);
    for (U i = 0; i < COUNT(next); ++i)
        copy[n + i] = next[i];
    CHECK(!SHCreateDirectoryExW(0, copy, 0), 6);
    CHECK(SHCreateDirectoryExW(0, copy, 0) == 183, 7);
    const W file[] = L"\\手紙.txt";
    n = len(copy);
    for (U i = 0; i < COUNT(file); ++i)
        copy[n + i] = file[i];
    H f = CreateFileW(copy, 0x40000000, 0, 0, 1, 0, 0);
    CHECK(f != (H)-1, 8);
#ifdef _M_ARM64
    W owner[] = L"腕からの手紙";
#else
    W owner[] = L"机からの手紙";
#endif
    U count = 0;
    CHECK(WriteFile(f, owner, sizeof owner, &count, 0) && count == sizeof owner && CloseHandle(f),
          9);
    CoTaskMemFree(copy);
    CHECK(!SHGetFolderPathW(0, 26 | Create, 0, 0, text) &&
              same(text, L"C:\\Inchiki\\AppData\\Roaming"),
          10);
    verify_env(L"APPDATA", &roaming);
    CHECK(SHGetSpecialFolderPathW(0, text, 28, 1) && same(text, L"C:\\Inchiki\\AppData\\Local"),
          13);
    verify_env(L"LOCALAPPDATA", &local);
    CHECK(SHCreateDirectoryExW(0, L"C:\\Windows\\InchikiPrivate", 0) == 5, 14);
    CHECK(SHCreateDirectoryExW(0, L"C:\\Inchiki\\..\\outside", 0) == 5, 15);
    path = (W *)1;
    CHECK(SHGetKnownFolderPath(&personal, 0, (H)123, &path) == 0x80070006u && !path, 16);
    note(count);
    done();
}
