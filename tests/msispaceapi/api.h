// Exercise only this package in the temporary directory, with no
// installation sequence, service changes, or open handles on return.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
API D MsiSetInternalUI(D, void *);
API D GetFullPathNameW(const W *, D, W *, W **);
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
#include "../msipkg/probedone.h"
API D MsiGetFeatureCostW(D, const W *, D, int, int *);
static D h;
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static void inspect(Q module, const W *dir);
void start(void) {
#if IGNORE_MACHINE
    static const W file[] = L"ErrorRecords.msi";
#else
    static const W file[] = L"VolumeCost.msi";
#endif
    static W path[512], dir[512];
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; ++i)
        dir[i] = path[i];
    D previous = MsiSetInternalUI(2, 0);
    CHECK(!MsiOpenPackageExW(path, IGNORE_MACHINE, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    Q module = GetModuleHandleW(L"msi.dll");
    CHECK(module, 12);
    inspect(module, dir);
    D closed = MsiCloseHandle(h);
    MsiSetInternalUI(previous, 0);
    finish_probe(file, closed);
}
