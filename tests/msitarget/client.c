// Only our embedded MSI, opened ignoring machine state. Never invoke
// INSTALL on a reference system. Do not disclose any host path.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFullPathNameA(const char *, D, char *, char **);
API D GetFileAttributesW(const W *);
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
API D MsiDoActionW(D, const W *);
API D MsiGetTargetPathW(D, const W *, W *, D *);
API D MsiGetSourcePathW(D, const W *, W *, D *);
API D MsiSetTargetPathW(D, const W *, const W *);
API D MsiSetTargetPathA(D, const char *, const char *);
static const W file[] = L"PrivateTarget.msi";
static W root[512], path[512], child[512], base[512], changed[512], answer[512], other[512];
static char narrow[512];
static D h, record;
static void full(W *dest, const W *leaf) {
    D n = 0;
    while (root[n]) {
        dest[n] = root[n];
        ++n;
    }
    for (D i = 0; leaf[i]; ++i) {
        CHECK(n < 511, 1);
        dest[n++] = leaf[i];
    }
    dest[n] = 0;
}
static int state(const W *expected, const W *want) {
    D n = 512;
    int mask = !MsiGetTargetPathW(h, L"TARGETDIR", answer, &n) && n < 512 && same(answer, expected);
    n = 512;
    if (!MsiGetTargetPathW(h, L"APPDIR", answer, &n) && n < 512 && same(answer, want))
        mask |= 2;
    n = 512;
    if (!MsiGetPropertyW(h, L"APPDIR", answer, &n) && n < 512 && same(answer, want))
        mask |= 4;
    n = 512;
    if (!MsiFormatRecordW(h, record, answer, &n) && n < 512 && same(answer, want))
        mask |= 8;
    n = 512;
    if (!MsiGetSourcePathW(h, L"APPDIR", answer, &n) && n < 512 && same(answer, root))
        mask |= 16;
    return mask;
}
static void report(D status, const W *expected, const W *want) {
    if (pos)
        append("/");
    number(status);
    append(",");
    number(state(expected, want));
}
static void rejected(void) {
    CHECK(CreateDirectoryW(L"TargetBlock", 0), 21);
    create(L"TargetBlock\\GuestApp", "x", 1);
    full(other, L"TargetBlock\\");
    CHECK(MsiSetTargetPathW(h, L"TARGETDIR", other) == 267 && state(root, child) == 31, 22);
    CHECK(DeleteFileW(L"TargetBlock\\GuestApp") && RemoveDirectoryW(L"TargetBlock"), 23);
    CHECK(MsiSetTargetPathW(h, L"APPDIR", L"relative\\") == 267, 24);
    CHECK(MsiSetTargetPathW(h, L"TARGETDIR", L"D:\\outside\\") == 267, 25);
    full(other, L"012345678901234567890123456789012345678901234567890123456789\\");
    CHECK(MsiSetTargetPathW(h, L"TARGETDIR", other) == 206 && state(root, child) == 31, 26);
    CHECK(MsiSetTargetPathW(0, L"TARGETDIR", root) == 6, 27);
    CHECK(MsiDoActionW(h, L"INSTALL") == 5, 28);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 2);
    create(file, package, sizeof(package));
    W *name = 0;
    D n = GetFullPathNameW(file, 512, path, &name);
    CHECK(n && n < 412 && name && name > path && name < path + n, 3);
    for (D i = 0; path + i < name; i++)
        root[i] = path[i];
    full(child, L"GuestApp\\");
    full(base, L"ChosenDir\\");
    full(changed, L"ChosenDir\\GuestApp\\");
    CHECK(!MsiOpenPackageExW(path, 1, &h), 4);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", root), 5);
    CHECK(!MsiDoActionW(h, L"CostInitialize") && !MsiDoActionW(h, L"FileCost") &&
              !MsiDoActionW(h, L"CostFinalize"),
          6);
    record = MsiCreateRecord(0);
    CHECK(record && !MsiRecordSetStringW(record, 0, L"[APPDIR]"), 7);
    report(0, root, child);
    if (private_profile())
        rejected();
    report(MsiSetTargetPathW(h, L"TARGETDIR", base), base, changed);
    full(other, L"Alternate\\");
    n = GetFullPathNameA("Alternate\\", 512, narrow, 0);
    CHECK(n && n < 512, 8);
    report(MsiSetTargetPathA(h, "APPDIR", narrow), base, other);
    report(MsiSetTargetPathW(h, L"NoSuchDirectory", base), base, other);
    full(other, L"表 ソ\\");
    report(MsiSetTargetPathW(h, L"APPDIR", other), base, other);
    if (private_profile()) {
        CHECK(!MsiSetTargetPathA(h, "APPDIR", "C:\\Inchiki\\\x95\x5c \x83\x5c\\"), 29);
        CHECK(state(base, other) == 31 && GetFileAttributesW(base) == ~0ul &&
                  GetFileAttributesW(other) == ~0ul,
              30);
    }
    CHECK(!MsiCloseHandle(record) && !MsiCloseHandle(h) && DeleteFileW(file), 9);
    CoUninitialize();
    finish(0);
}
