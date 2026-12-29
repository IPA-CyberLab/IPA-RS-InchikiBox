// Independently compare the fresh-session feature, component and condition
// states. Open our own embedded database, never request INSTALL or a write.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiDoActionW(D, const W *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
API D MsiGetFeatureStateW(D, const W *, int *, int *);
static W path[512], folder[512];
static const W file[] = L"SelectState.msi";
static void field(const char *key, D value) {
    append(key);
    number(value);
}
static void state(D handle, const char *label, const W *name, int feature) {
    int installed = 71, action = 72;
    D status = feature ? MsiGetFeatureStateW(handle, name, &installed, &action)
                       : MsiGetComponentStateW(handle, name, &installed, &action);
    field(label, status);
    field(",", installed);
    field(",", action);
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
    state(h, "before=", L"Main", 1);
    field(" init=", MsiDoActionW(h, L"CostInitialize"));
    state(h, " during=", L"Main", 1);
    field(" files=", MsiDoActionW(h, L"FileCost"));
    field(" final=", MsiDoActionW(h, L"CostFinalize"));
    state(h, " feature=", L"Main", 1);
    state(h, " component=", L"Documents", 0);
    state(h, " missing=", L"Unlisted", 1);
    field(" conditions=", MsiEvaluateConditionW(h, L"&Main=3"));
    field(",", MsiEvaluateConditionW(h, L"!Main=2"));
    field(",", MsiEvaluateConditionW(h, L"$Documents=3"));
    field(",", MsiEvaluateConditionW(h, L"?Documents=2"));
    field(",", MsiEvaluateConditionW(h, L"&Main=2"));
    field(",", MsiEvaluateConditionW(h, L"&Unlisted=3"));
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 13);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    CoUninitialize();
    finish(0);
}
