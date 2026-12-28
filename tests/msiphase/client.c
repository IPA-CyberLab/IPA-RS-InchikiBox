// Open only our fixture with MSIOPENPACKAGEFLAGS_IGNOREMACHINESTATE.
// Costing has no commit, custom action, reboot request or target write.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiDoActionW(D, const W *);
API D MsiGetTargetPathW(D, const W *, W *, D *);
API D MsiGetSourcePathW(D, const W *, W *, D *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
static W path[512], folder[512], dest[512], buf[512];
static const W file[] = L"PrivatePhase.msi", child[] = L"GuestApp\\";
static void field(const char *key, D v) {
    append(key);
    number(v);
}
static void component(D h, const char *key, const W *name) {
    int a = 71, b = 72;
    D status = MsiGetComponentStateW(h, name, &a, &b);
    field(key, status);
    field(",", a);
    field(",", b);
}
static void compare(D h, int source) {
    D n = 512;
    D status = source ? MsiGetSourcePathW(h, L"APPDIR", buf, &n)
                      : MsiGetTargetPathW(h, L"APPDIR", buf, &n);
    field(source ? " source=" : " target=", status);
    field(",", !status && n < 512 && same(buf, source ? folder : dest));
}
static void complete(D h, const char *label) {
    D n = 512;
    CHECK(!MsiGetPropertyW(h, L"CostingComplete", buf, &n), 14);
    field(label, n == 1 && buf[0] == '1' ? 1 : n == 1 && buf[0] == '0' ? 0 : 2);
}
static void observe(D h, const char *tag) {
    D n = 512;
    field(tag, MsiGetTargetPathW(h, L"APPDIR", buf, &n));
    n = 512;
    field(",", MsiGetSourcePathW(h, L"APPDIR", buf, &n));
    component(h, ",", L"Documents");
    complete(h, ",");
    n = 512;
    CHECK(!MsiGetPropertyW(h, L"APPDIR", buf, &n), 20);
    field(",", (n != 0));
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D length = GetFullPathNameW(file, 512, path, &base);
    CHECK(length && length < 500 && base && base > path && base < path + length, 9);
    for (D k = 0; path + k < base; k++)
        folder[k] = path[k];
    D h = 0;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", folder), 11);
    observe(h, "start=");
    field(" init=", MsiDoActionW(h, L"CostInitialize"));
    observe(h, ",");
    field(" files=", MsiDoActionW(h, L"FileCost"));
    observe(h, ",");
    field(" final=", MsiDoActionW(h, L"CostFinalize"));
    observe(h, ",");
    CHECK(!MsiSetPropertyW(h, L"TESTLABEL", L"new"), 12);
    observe(h, " other=");
    CHECK(!MsiSetPropertyW(h, L"INSTALLLEVEL", L"0"), 13);
    observe(h, " level=");
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 14);
    CoUninitialize();
    finish(0);
}
