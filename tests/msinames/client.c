// Compare ANSI costing calls without running the installation sequence.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiDoActionW(D, const W *);
API D MsiGetComponentStateA(D, const char *, int *, int *);
API D MsiGetFeatureStateA(D, const char *, int *, int *);
API D MsiGetSourcePathA(D, const char *, char *, D *);
API D MsiGetTargetPathA(D, const char *, char *, D *);
static W path[512], folder[512];
static const W file[] = L"NamesCost.msi";
static void field(const char *key, D value) {
    append(key);
    number(value);
}
static void state(D handle, const char *label, const char *name, int feature) {
    int installed = 71, action = 72;
    D status = feature ? MsiGetFeatureStateA(handle, name, &installed, &action)
                       : MsiGetComponentStateA(handle, name, &installed, &action);
    field(label, status);
    field(",", installed);
    field(",", action);
}
static void directory(D h, int source) {
    static char buf[1024];
    D n = sizeof(buf);
    D result = source ? MsiGetSourcePathA(h, "APPDIR", buf, &n)
                      : MsiGetTargetPathA(h, "APPDIR", buf, &n);
    field(source ? " source=" : " target=", result);
    const char child[] = "GuestApp\\";
    D k = sizeof(child) - 1;
    int valid = !result && n >= (source ? 1u : k) && n < sizeof(buf) && !buf[n] && buf[n - 1] == '\\';
    if (valid && !source)
        for (D i = 0; i < k; ++i)
            if (buf[n - k + i] != child[i])
                valid = 0;
    field(",", valid);
    D cap = 1;
    buf[1] = 40;
    result = source ? MsiGetSourcePathA(h, "APPDIR", buf, &cap)
                    : MsiGetTargetPathA(h, "APPDIR", buf, &cap);
    field(",", result);
    field(",", cap == n && buf[1] == 40);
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
    state(h, "before=", "Main", 1);
    field(" init=", MsiDoActionW(h, L"CostInitialize"));
    state(h, " during=", "Documents", 0);
    field(" files=", MsiDoActionW(h, L"FileCost"));
    field(" final=", MsiDoActionW(h, L"CostFinalize"));
    state(h, " feature=", "Main", 1);
    state(h, " component=", "Documents", 0);
    state(h, " missing=", "Unlisted", 1);
    state(h, " absent=", "Unlisted", 0);
    directory(h, 0);
    directory(h, 1);
    if (private_profile()) {
        int installed = 11, action = 12;
        CHECK(MsiGetFeatureStateA(h, "\x81", &installed, &action) == 1113, 14);
        CHECK(installed == 11 && action == 12, 15);
        char buf[512];
        D n = sizeof(buf);
        CHECK(MsiGetTargetPathA(h, "Missing", buf, &n) == 267 && n == 512, 16);
    }
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 13);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    CoUninitialize();
    finish(0);
}
