// A cached feature/component association must never pin key presence.
#include "../msiuse/api.h"
API D MsiProvideComponentW(const W *, const W *, const W *, D, W *, D *);
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
static const W folder[] = L"{75DC7036-2CE2-40D0-B0EA-FCE0EBE1CE41}";
void start(void) {
    W id[39], path[128];
    D n = 128;
    CHECK(!MsiEnumProductsW(0, id), 1);
    CHECK(!MsiProvideComponentW(id, L"Main", folder, (D)-1, path, &n) && n > 0 && n < 128 &&
              path[n - 1] == '\\',
          2);
    path[n - 1] = 0;
    CHECK(RemoveDirectoryW(path), 3);
    CHECK(MsiProvideComponentW(id, L"Main", folder, (D)-1, 0, 0) == 2, 4);
    CHECK(MsiProvideComponentW(id, L"Main", folder, 0, 0, 0) == 50, 5);
    CHECK(!MsiProvideComponentW(id, L"Main", folder, (D)-2, 0, 0), 6);
    CHECK(CreateDirectoryW(path, 0), 7);
    CHECK(!MsiProvideComponentW(id, L"Main", folder, (D)-1, 0, 0), 8);
    W day = 0;
    CHECK(!MsiGetFeatureUsageW(id, L"Main", &n, &day) && n == 3 && day, 9);
    ExitProcess(0);
}
