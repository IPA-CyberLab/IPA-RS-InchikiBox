// No INSTALL, RemoveExistingProducts or package-defined action. Read only
// standard related-product properties in a session with no output volume.
#include "../msipkg/output.h"
API D MsiDoActionW(D, const W *);
API D MsiDoActionA(D, const char *);
API D MsiEnumProductsW(D, W *);
static W value[128];
static int property(D h, const W *key, const W *expected) {
    D n = 128;
    return !MsiGetPropertyW(h, key, value, &n) && n < 128 && same(value, expected);
}
static void check(D h) {
    static W product[39] = {0};
    D state = MsiEnumProductsW(0, product);
    CHECK(!state || state == 259, 20);
    const W *id = state ? L"" : product;
    CHECK(property(h, L"EARLIER", L""), 21);
    CHECK(property(h, L"LATER", L""), 22);
    CHECK(property(h, L"ATMIN", id), 23);
    CHECK(property(h, L"ATMAX", id), 24);
    CHECK(property(h, L"NOTJP", L""), 25);
    CHECK(property(h, L"NOTEN", id), 26);
    CHECK(property(h, L"JAPAN", id), 27);
    CHECK(property(h, L"OTHER", L""), 28);
    CHECK(property(h, L"BOTH", id), 29);
    CHECK(!MsiDoActionA(h, "FindRelatedProducts"), 30);
    CHECK(property(h, L"ATMIN", id), 31);
    CHECK(!MsiSetPropertyW(h, L"JAPAN", L"{1E299431-E68F-4318-ABC0-D884EA4806B5}"), 32);
    CHECK(!MsiDoActionA(h, "FindRelatedProducts"), 33);
    static W list[80] = L"{1E299431-E68F-4318-ABC0-D884EA4806B5}";
    if (!state) {
        list[38] = ';';
        for (D i = 0; i < 39; i++)
            list[i + 39] = product[i];
    }
    CHECK(property(h, L"JAPAN", list), 34);
    append(state ? " matches=0" : " matches=5");
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D h = 0;
    D err = MsiOpenPackageW(L"D:\\Package.msi", &h);
    if (err) {
        append("open=");
        number(err);
        finish(1);
    }
    err = MsiDoActionW(h, L"FindRelatedProducts");
    append("FindRelatedProducts=");
    number(err);
    if (!err) {
        if (private_profile())
            check(h);
        else {
            append(" upgrade=");
            number(!property(h, L"WIX_UPGRADE_DETECTED", L""));
            append(" downgrade=");
            number(!property(h, L"WIX_DOWNGRADE_DETECTED", L""));
        }
    }
    CHECK(!MsiCloseHandle(h), 11);
    CHECK(!MsiOpenPackageExW(L"D:\\Package.msi", 1, &h), 12);
    CHECK(MsiDoActionA(h, "FindRelatedProducts") == 5, 13);
    CHECK(!MsiCloseHandle(h), 14);
    CoUninitialize();
    finish(!!err);
}
