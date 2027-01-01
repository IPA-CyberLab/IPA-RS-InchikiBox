// Only our synthetic products. One optional file, one empty folder and
// one conditional component that was not installed.
#include "../msiuse/api.h"
#include "../msipkg/report.h"
API D MsiProvideComponentW(const W *, const W *, const W *, D, W *, D *);
API D MsiProvideComponentA(const char *, const char *, const char *, D, char *, D *);
API int MsiGetComponentPathW(const W *, const W *, W *, D *);
API int MsiQueryFeatureStateW(const W *, const W *);
static const W folder[] = L"{75DC7036-2CE2-40D0-B0EA-FCE0EBE1CE41}";
static const W file[] = L"{3CD7E1AC-124E-4DA3-A4EF-CFBE276BED93}";
static const W disabled[] = L"{67DBD4FB-0603-480B-82F8-7090FCF27EE5}";
static const W empty[] = L"C:\\Inchiki\\GuestApp\\Pending\\";
static const W note[] = L"C:\\Inchiki\\GuestApp\\Note.txt";
static W id[39];
static D count(const W *name) {
    D n = 0;
    W d = 0;
    D status = MsiGetFeatureUsageW(id, name, &n, &d);
    CHECK((!status && d && n) || (status == 1603 && !d && !n), 1);
    return n;
}
static int match(const W *value, const W *text, D n) {
    for (D i = 0; i < n; i++)
        if (value[i] != text[i])
            return 0;
    return !value[n] && !text[n];
}
void start(void) {
    CHECK(!MsiEnumProductsW(0, id), 2);
    D main = count(L"Main"), extra = count(L"Extras");
    D present = MsiGetComponentPathW(id, folder, 0, 0);
    D local = MsiQueryFeatureStateW(id, L"Extras");
    CHECK((local == 2 || local == 3) && (present == 2 || present == 3), 3);
    W path[128];
    D n = 128;
    path[0] = 0x4567;
    D status = MsiProvideComponentW(id, L"Main", folder, (D)-1, path, &n);
    if (status == 5) {
        CHECK(n == 128 && path[0] == 0x4567 && count(L"Main") == main, 4);
        ExitProcess(5);
    }
    D len = sizeof(empty) / 2 - 1;
    if (present == 3) {
        CHECK(!status && n == len && match(path, empty, n), 6);
        main++;
    } else
        CHECK(status == 2 && n == 128 && path[0] == 0x4567, 7);
    CHECK(count(L"Main") == main, 8);
    CHECK(MsiProvideComponentW(id, L"Main", folder, 1, 0, 0) == 50, 9);
    CHECK(MsiProvideComponentW(id, L"Main", folder, (D)-2, path, 0) == 87, 10);
    CHECK(MsiProvideComponentW(id, L"main", folder, (D)-1, 0, 0) == 1606, 11);
    CHECK(MsiProvideComponentW(id, L"Main", disabled, (D)-1, 0, 0) == 1634, 12);
    CHECK(MsiProvideComponentW(id, L"Main", file, (D)-2, 0, 0) == 1607, 13);
    n = len;
    path[n] = 0x4567;
    CHECK(MsiProvideComponentW(id, L"Main", folder, (D)-2, path, &n) == 234 && n == len &&
              path[n] == 0x4567,
          14);
    CHECK(count(L"Main") == main, 15);
    char product[39], component[39], out[128];
    narrow(product, id);
    narrow(component, folder);
    n = 128;
    CHECK(!MsiProvideComponentA(product, "Main", component, (D)-2, out, &n) && n == len, 16);
    for (D i = 0; i <= n; i++)
        CHECK(out[i] == empty[i], 17);
    n = 0;
    CHECK(!MsiProvideComponentW(id, L"Main", folder, (D)-3, 0, &n) && n == len, 18);
    CHECK(!MsiProvideComponentW(id, L"Main", folder, (D)-2, 0, 0), 19);
    main += 3;
    status = MsiProvideComponentW(id, L"Main", folder, 0, 0, 0);
    CHECK(status == (present == 3 ? 0 : 50), 20);
    main += present == 3;
    CHECK(count(L"Main") == main, 21);
    n = 128;
    status = MsiProvideComponentW(id, L"Extras", file, (D)-1, path, &n);
    if (local == 3) {
        CHECK(!status && n == sizeof(note) / 2 - 1 && match(path, note, n), 22);
        CHECK(MsiProvideComponentW(id, L"Extras", file, 0, 0, 0) == (present == 3 ? 0 : 50), 23);
        extra += 1 + (present == 3);
    } else
        CHECK(status == 2 && n == 128, 24);
    CHECK(count(L"Extras") == extra && count(L"Main") == main, 25);
    number(main);
    append(",");
    number(extra);
    finish(0);
}
