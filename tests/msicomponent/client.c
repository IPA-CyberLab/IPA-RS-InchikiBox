// Fresh self-authored media. Reference mode does not request INSTALL
// or run any custom actions. Report numbers only, never a system path.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiSetComponentStateW(D, const W *, int);
API D MsiSetComponentStateA(D, const char *, int);
API D MsiGetFeatureCostW(D, const W *, D, int, int *);
API D MsiGetFeatureCostA(D, const char *, D, int, int *);
static D h;
static void pair(D code, D value) {
    if (pos)
        append("/");
    number(code);
    append(",");
    number(value);
}
static void snapshot(D result) {
    int prior, feature, action;
    CHECK(!MsiGetFeatureStateW(h, L"Main", &prior, &feature), 21);
    CHECK(!MsiGetComponentStateW(h, L"Documents", &prior, &action), 22);
    // The offset also represents the signed UNKNOWN action without a minus sign.
    pair(result, (feature + 1) * 1000 + (prior + 1) * 100 + (action + 1) * 10 +
                     2 * MsiEvaluateConditionW(h, L"$Documents=3") +
                     MsiEvaluateConditionW(h, L"$Documents=2"));
}
static void amount(const W *key, D tree, int state) {
    int value = 700;
    D code = key ? MsiGetFeatureCostW(h, key, tree, state, &value)
                 : MsiGetFeatureCostA(h, "Main", tree, state, &value);
    pair(code, value);
}
static void mounted(void) {
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 31);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 32);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"off"), 33);
    cost(h);
    amount(L"Main", 0, 3);
    amount(L"Main", 1, 3);
    amount(L"Extras", 0, 3);
    amount(L"Extras", 2, 3);
    amount(L"Main", 1, -1);
    CHECK(!MsiSetInstallLevel(h, 2), 34);
    amount(0, 1, -1);
    CHECK(!MsiSetComponentStateW(h, L"Addendum", 2), 35);
    amount(L"Main", 1, -1);
    amount(L"Main", 1, 3);
    CHECK(!MsiSetComponentStateA(h, "Addendum", 3), 36);
    amount(0, 1, -1);
    CHECK(!MsiSetPropertyW(h, L"OMITDOC", L"1"), 37);
    cost(h);
    CHECK(MsiSetComponentStateA(h, "Addendum", 3) == 1627, 38);
    amount(0, 1, 3);
    CHECK(MsiGetFeatureCostW(h, L"Main", 0, 3, 0) == 87, 39);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 40);
}
static void reference(void) {
    static const W file[] = L"PrivateComponents.msi";
    static W path[512], dir[512];
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; ++i)
        dir[i] = path[i];
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    cost(h);
    snapshot(0);
    amount(L"Main", 0, 3);
    amount(0, 1, 3);
    amount(L"Main", 2, 3);
    amount(L"Main", 0, 2);
    amount(L"Main", 0, 5);
    amount(0, 0, -1);
    amount(L"Missing", 0, 3);
    snapshot(MsiSetComponentStateW(h, L"Documents", 2));
    amount(L"Main", 0, -1);
    amount(0, 0, 3);
    snapshot(MsiSetComponentStateA(h, "Missing", 3));
    snapshot(MsiSetComponentStateA(h, "Documents", 3));
    snapshot(MsiSetFeatureStateA(h, "Main", 2));
    snapshot(MsiSetComponentStateW(h, L"Documents", 3));
    snapshot(MsiSetInstallLevel(h, 1));
    amount(0, 0, -1);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    h = 0;
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    if (private_profile())
        mounted();
    else
        reference();
    if (h)
        CHECK(!MsiCloseHandle(h), 13);
    CoUninitialize();
    finish(0);
}
