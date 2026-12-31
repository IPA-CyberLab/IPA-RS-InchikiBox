// Change the defaults of an authored MSI in an isolated session.
// No execution sequence, external source, deployment or service request.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
#include "../msipkg/probedone.h"
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiSetFeatureAttributesW(D, const W *, D);
API D MsiSetFeatureAttributesA(D, const char *, D);
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API D MsiGetFeatureInfoA(D, const char *, D *, char *, D *, char *, D *);
static D h;
static void report(D status) {
    D wide = 100, narrow = 101;
    CHECK(!MsiGetFeatureInfoW(h, L"Main", &wide, 0, 0, 0, 0), 21);
    CHECK(!MsiGetFeatureInfoA(h, "Main", &narrow, 0, 0, 0, 0), 22);
    CHECK(wide == narrow, 23);
    if (pos)
        append("/");
    number(status);
    append(",");
    number(wide);
}
static void edit(void) {
    report(0);
    report(MsiSetFeatureAttributesA(h, "Main", 17));
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 24);
    report(MsiSetFeatureAttributesW(h, L"Main", 17));
    report(MsiSetFeatureAttributesA(h, "Missing", 1));
    report(MsiSetFeatureAttributesA(h, "Main", 1));
    report(MsiSetFeatureAttributesW(h, L"Main", 33));
    report(MsiSetFeatureAttributesW(h, L"Main", 1));
    CHECK(!MsiDoActionW(h, L"FileCost"), 25);
    report(MsiSetFeatureAttributesA(h, "Main", 17));
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 26);
    report(0);
    report(MsiSetFeatureAttributesW(h, L"Main", 1));
    int installed, action;
    CHECK(!MsiGetFeatureStateW(h, L"Main", &installed, &action), 27);
    // Preserve both signed outputs independently, including UNKNOWN.
    // Offset by eight to keep the wire format unsigned.
    append("/");
    number(installed + 8);
    append(",");
    number(action + 8);
}
static void mounted(void) {
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 31);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 32);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"off"), 33);
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 34);
    report(MsiSetFeatureAttributesW(h, L"Main", 1));
    CHECK(MsiSetFeatureAttributesW(h, L"Main", 3) == 87, 35);
    CHECK(MsiSetFeatureAttributesA(h, "Main", 2) == 50, 36);
    CHECK(MsiSetFeatureAttributesW(h, L"Main", 4) == 87, 37);
    report(MsiSetFeatureAttributesW(h, L"Extras", 17));
    CHECK(!MsiDoActionW(h, L"FileCost"), 38);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 39);
    report(0);
    int prior, action;
    CHECK(!MsiGetFeatureStateW(h, L"Extras", &prior, &action) && action == -1, 40);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 41);
    // Keep repeated costing and the independent reopen on the private
    // volume. The Windows observation covers a single costing cycle.
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 42);
    report(0);
    report(MsiSetFeatureAttributesW(h, L"Main", 33));
    CHECK(!MsiCloseHandle(h), 43);
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 44);
    report(0);
}
static void reference(void) {
    static const W file[] = L"PrivateAttributes.msi";
    static W path[512], dir[512];
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; ++i)
        dir[i] = path[i];
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    edit();
    D close = MsiCloseHandle(h);
    h = 0;
    // In the reference harness the parent owns the private directory,
    // checks the file hash and deletes it after this process exits.
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        ++end;
    if (end >= 7 && same(cmd + end - 7, L" parent")) {
        CoUninitialize();
        finish(close ? 10000 + close : 0);
    }
    finish_probe(file, close);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    if (private_profile())
        mounted();
    else
        reference();
    if (h)
        CHECK(!MsiCloseHandle(h), 18);
    CoUninitialize();
    finish(0);
}
