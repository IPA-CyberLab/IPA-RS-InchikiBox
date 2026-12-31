// Compare capacity reporting in two freshly opened sessions, before
// and after validation. There is no InstallInitialize or execution.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
#include "../msipkg/probedone.h"
API D MsiSetInternalUI(D, void *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiGetFeatureCostW(D, const W *, D, int, int *);
static D h;
static void pair(D status, D value) {
    if (pos)
        append("/");
    number(status);
    append(",");
    number(value);
}
static void query(D code) {
    W flag[16];
    D n = 16;
    CHECK(!MsiGetPropertyW(h, L"CostingComplete", flag, &n), 20);
    pair(code, n == 1 && flag[0] >= '0' && flag[0] <= '1' ? flag[0] - '0' : 9);
    for (int state = 2; state <= 6; ++state) {
        int value = 700;
        D result = MsiGetFeatureCostW(h, L"Main", 0, state == 6 ? -1 : state, &value);
        pair(result, value);
    }
}
void start(void) {
    static const W file[] = L"PrivateSpace.msi";
    static W path[512], dir[512];
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; ++i)
        dir[i] = path[i];
    D previous = MsiSetInternalUI(2, 0);
    for (D ignored = 0; ignored <= 1; ++ignored) {
        CHECK(!MsiOpenPackageExW(path, ignored, &h), 10);
        CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
        cost(h);
        query(0);
        query(MsiDoActionW(h, L"InstallValidate"));
        D closed = MsiCloseHandle(h);
        if (closed)
            finish_probe(file, closed);
    }
    MsiSetInternalUI(previous, 0);
    finish_probe(file, 0);
}
