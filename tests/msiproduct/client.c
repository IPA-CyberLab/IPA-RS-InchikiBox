// Runs as a new process after installation. It cannot rely on a handle,
// session property or mapped installer from the installing process.
#include "../msipkg/output.h"
API D MsiEnumProductsW(D, W *);
API D MsiEnumProductsA(D, char *);
API D MsiEnumRelatedProductsW(const W *, D, D, W *);
API D MsiEnumRelatedProductsA(const char *, D, D, char *);
API int MsiQueryProductStateW(const W *);
API int MsiQueryProductStateA(const char *);
API D MsiGetProductInfoA(const char *, const char *, char *, D *);
API D MsiGetProductInfoW(const W *, const W *, W *, D *);
#define RELATED "{79A232F3-EF29-4790-A677-D396FA26CF55}"
static const W product[2][39] = {L"{B14D613C-6988-47D0-A049-5032302966CF}",
                                 L"{3B3EB349-A61A-442D-9880-6D120F3621ED}"};
static int matchA(const char *s, const W *w) {
    for (D i = 0; i < 128; i++) {
        if ((B)s[i] != w[i])
            return 0;
        if (!w[i])
            return 1;
    }
    return 0;
}
static W value[128];
static void info(const W *id, const W *key, const W *expected, D step) {
    D n = 0;
    CHECK(!MsiGetProductInfoW(id, key, 0, &n) && n && n < 128, step);
    D size = 128;
    CHECK(!MsiGetProductInfoW(id, key, value, &size) && n == size && same(value, expected), step);
}
void start(void) {
    W id[39];
    char narrow[39], other[39];
    D state = MsiEnumProductsW(0, id);
    CHECK(MsiQueryProductStateW(L"bad") == -2, 10);
    CHECK(MsiEnumRelatedProductsA(RELATED, 1, 0, narrow) == 87, 11);
    CHECK(MsiEnumProductsW(0, 0) == 87, 12);
    if (state == 259) {
        CHECK(MsiEnumProductsA(0, narrow) == 259 &&
                  MsiEnumRelatedProductsW(WIDE_LITERAL(RELATED), 0, 0, id) == 259,
              13);
        CHECK(MsiQueryProductStateW(product[0]) == -1 && MsiQueryProductStateW(product[1]) == -1,
              14);
        D n = 128;
        CHECK(MsiGetProductInfoW(product[0], L"VersionString", value, &n) == 1605, 15);
        append("absent");
        finish(0);
    }
    CHECK(!state, 16);
    D arm = same(id, product[1]);
    CHECK(same(id, product[arm]) && MsiQueryProductStateW(product[!arm]) == -1, 17);
    CHECK(!MsiEnumProductsA(0, narrow) && matchA(narrow, id) && MsiEnumProductsW(1, id) == 259, 18);
    CHECK(MsiQueryProductStateW(product[arm]) == 5 && MsiQueryProductStateA(narrow) == 5, 19);
    CHECK(!MsiEnumRelatedProductsA(RELATED, 0, 0, other) && matchA(other, product[arm]), 20);
    CHECK(!MsiEnumRelatedProductsW(WIDE_LITERAL(RELATED), 0, 0, id) && same(id, product[arm]), 21);
    CHECK(MsiEnumRelatedProductsW(WIDE_LITERAL(RELATED), 0, 1, id) == 259, 22);
    CHECK(MsiEnumRelatedProductsA(narrow, 0, 0, other) == 259, 23);
    const W *known = product[arm];
    info(known, L"ProductName", L"InchikiBox Machine Product", 24);
    info(known, L"InstalledProductName", L"InchikiBox Machine Product", 25);
    info(known, L"Publisher", L"InchikiBox", 26);
    info(known, L"Version", L"16908291", 27);
    info(known, L"VersionString", L"1.2.3", 28);
    info(known, L"Language", L"1041", 29);
    info(known, L"PackageCode",
         arm ? L"{AF5FD90D-DD90-418C-A7A3-77257A117890}"
             : L"{EB7126CD-8FB4-4BEE-84C4-C3CDA02FA2B9}",
         30);
    D n = 2;
    CHECK(MsiGetProductInfoA(narrow, "Publisher", other, &n) == 234 && n == 10, 31);
    n = 39;
    CHECK(!MsiGetProductInfoA(narrow, "VersionString", other, &n) && n == 5 &&
              matchA(other, L"1.2.3"),
          32);
    CHECK(MsiGetProductInfoW(known, L"Missing", 0, &n) == 1608, 33);
    info(known, L"LocalPackage", L"C:\\Inchiki\\Installer\\Local.msi", 34);
    CHECK(!CoInitializeEx(0, 0), 35);
    D handle;
    CHECK(!MsiOpenDatabaseW(value, 0, &handle), 36);
    CHECK(!MsiCloseHandle(handle), 37);
    CHECK(!MsiOpenPackageW(value, &handle), 38);
    n = 128;
    CHECK(!MsiGetPropertyW(handle, L"Installed", value, &n) && n == 1 && same(value, L"1"), 39);
    n = 128;
    CHECK(!MsiGetPropertyW(handle, L"ProductCode", value, &n) && same(value, known), 40);
    CHECK(!MsiCloseHandle(handle), 41);
    CoUninitialize();
    append(arm ? "Arm64" : "x64");
    append(" installed=5 related=1 package=local version=1.2.3 language=1041");
    finish(0);
}
