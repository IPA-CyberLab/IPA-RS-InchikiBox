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
static const W file[] = L"PrivateCost.msi", child[] = L"GuestApp\\";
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
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D length = GetFullPathNameW(file, 512, path, &base);
    CHECK(length && length < 500 && base && base > path && base < path + length, 9);
    D k = 0;
    for (; path + k < base; k++)
        folder[k] = dest[k] = path[k];
    for (D j = 0; child[j]; j++)
        dest[k++] = child[j];
    D h = 0, n = 512;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", folder), 11);
    if (private_profile()) {
        CHECK(MsiDoActionW(h, L"CostFinalize") == 1627, 30);
        CHECK(MsiDoActionW(h, L"FileCost") == 1627, 31);
        CHECK(MsiDoActionW(h, L"INSTALL") == 5, 32);
        CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 33);
    }
    field("before=", MsiGetTargetPathW(h, L"APPDIR", buf, &n));
    component(h, " old=", L"Documents");
    field(" init=", MsiDoActionW(h, L"CostInitialize"));
    complete(h, " progress=");
    field(" files=", MsiDoActionW(h, L"FileCost"));
    field(" final=", MsiDoActionW(h, L"CostFinalize"));
    complete(h, " complete=");
    compare(h, 0);
    compare(h, 1);
    component(h, " current=", L"Documents");
    component(h, " unknown=", L"NoComponent");
    n = 2;
    D rc = MsiGetTargetPathW(h, L"APPDIR", buf, &n);
    field(" small=", rc);
    field(",", n == k);
    n = 512;
    field(" missing=", MsiGetSourcePathW(h, L"MissingFolder", buf, &n));
    if (private_profile()) {
        CHECK(!MsiSetPropertyW(h, L"INSTALLLEVEL", L"0"), 34);
        n = 512;
        CHECK(!MsiGetTargetPathW(h, L"APPDIR", buf, &n) && same(buf, dest), 35);
        CHECK(!MsiDoActionW(h, L"CostInitialize") && !MsiDoActionW(h, L"FileCost"), 36);
        CHECK(MsiDoActionW(h, L"CostFinalize") != 0, 37);
        CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 38);
    }
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    CoUninitialize();
    finish(0);
}
