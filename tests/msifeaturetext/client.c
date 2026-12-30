// Read a fresh, private package only. Record title and description
// independently, before and after costing, without changing the product.
#include "api.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
static D fields[96], used;
static void note(D value) {
    CHECK(used < 95, 20);
    fields[used++] = value;
}
static void wide(D h, const W *key, D n, D m, int output) {
    W title[14], help[4];
    for (D i = 0; i < 14; i++)
        title[i] = '#';
    for (D i = 0; i < 4; i++)
        help[i] = '?';
    D attr = 41;
    note(MsiGetFeatureInfoW(h, key, &attr, output ? title : 0, &n, output ? help : 0, &m));
    note(attr);
    note(n);
    note(m);
    note(title[0]);
    note(title[1]);
    note(title[3]);
    note(title[8]);
    note(title[9]);
    note(title[10]);
    note(help[0]);
    note(help[1]);
}
static void narrow(D h, D n) {
    char title[14];
    for (D i = 0; i < 14; i++)
        title[i] = '#';
    D attr = 42, m = 0;
    note(MsiGetFeatureInfoA(h, "Main", &attr, title, &n, 0, &m));
    note(attr);
    note(n);
    note(m);
    note(title[0]);
    note(title[1]);
    note(title[3]);
    note(title[8]);
    note(title[9]);
    note(title[10]);
}
void start(void) {
    static W path[512], dir[512];
    static const W file[] = L"PrivateFeatureText.msi";
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; i++)
        dir[i] = path[i];
    D h = 0;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    wide(h, L"Main", 14, 4, 1);
    cost(h);
    wide(h, L"Main", 14, 4, 1);
    wide(h, L"Main", 4, 1, 1);
    wide(h, L"Main", 0, 0, 0);
    wide(h, L"Missing", 14, 4, 1);
    narrow(h, 10);
    narrow(h, 4);
    D attr = 45;
    note(MsiGetFeatureInfoW(h, L"Main", &attr, 0, 0, 0, 0));
    note(attr);
    note(MsiGetFeatureInfoA(h, "Main", 0, 0, 0, 0, 0));
    note(MsiGetFeatureInfoA(h, "main", 0, 0, 0, 0, 0));
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 13);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    note(MsiGetFeatureInfoW(h, L"Main", &attr, 0, 0, 0, 0));
    CoUninitialize();
    fields[95] = used;
    D sent = 0;
    CHECK(WriteFile(GetStdHandle(-11), fields, sizeof fields, &sent, 0) && sent == sizeof fields,
          21);
    ExitProcess(0);
}
