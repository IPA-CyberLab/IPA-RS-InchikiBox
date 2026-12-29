// Only our own two component/product pairs. Query a new process without
// an installation session or any handle to an MSI database.
#include "../msipkg/output.h"
API int MsiGetComponentPathW(const W *, const W *, W *, D *);
API int MsiGetComponentPathA(const char *, const char *, char *, D *);
API int MsiQueryFeatureStateW(const W *, const W *);
API int MsiQueryFeatureStateA(const char *, const char *);
static const W products[][39] = {L"{B14D613C-6988-47D0-A049-5032302966CF}",
                                 L"{3B3EB349-A61A-442D-9880-6D120F3621ED}"};
static const W components[][39] = {L"{166E8884-B96D-4A01-80F2-0EB841CCD024}",
                                   L"{2D21CF4E-052B-4D41-88EF-C1F2835A1DE5}"};
static const W installed[] = L"C:\\Inchiki\\GuestApp\\job.exe";
static void narrow(char dest[39], const W *text) {
    for (D i = 0; i < 39; i++) {
        W c = text[i];
        dest[i] = c >= 'A' && c <= 'F' ? c + 32 : c;
    }
}
static void test(D i) {
    const W *id = products[i], *key = components[i];
    W path[128];
    char product[39], component[39], file[128];
    narrow(product, id);
    narrow(component, key);
    D n = 128;
    int status = MsiGetComponentPathW(id, key, path, &n);
    CHECK(MsiGetComponentPathW(id, components[i ^ 1], 0, 0) == -1, 11);
    CHECK(MsiQueryFeatureStateW(id, L"missing") == -1, 12);
    if (status == -1) {
        CHECK(MsiQueryFeatureStateA(product, "Main") == -1, 13);
        CHECK(MsiGetComponentPathA(product, component, 0, 0) == -1, 14);
        append("-");
        return;
    }
    CHECK(status == 3 && n == sizeof(installed) / 2 - 1 && same(path, installed), 15);
    CHECK(MsiQueryFeatureStateW(id, L"Main") == 3, 16);
    CHECK(MsiQueryFeatureStateA(product, "Main") == 3, 17);
    CHECK(MsiQueryFeatureStateW(id, L"main") == -1, 18);
    CHECK(MsiGetComponentPathW(id, key, 0, 0) == 3, 19);
    D size = 2;
    CHECK(MsiGetComponentPathA(product, component, file, &size) == -3 && size == n, 20);
    size = 128;
    CHECK(MsiGetComponentPathA(product, component, file, &size) == 3 && size == n, 21);
    for (D j = 0; j <= n; j++)
        CHECK(file[j] == installed[j], 22);
    CHECK(MsiGetComponentPathW(id, key, path, 0) == -2, 23);
    append("local");
}
void start(void) {
    append("x64=");
    test(0);
    append(" arm64=");
    test(1);
    finish(0);
}
