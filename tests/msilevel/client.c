// Inspect only a fresh package opened with IGNOREMACHINESTATE. Do not
// run installation, custom actions, or filesystem changes at the target.
#include "api.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
static D words[96], used;
static void note(D value) {
    CHECK(used < 95, 20);
    words[used++] = value;
}
static void snapshot(D h) {
    W value[32];
    D n = 32;
    int installed = 77, action = 78;
    note(MsiGetPropertyW(h, L"INSTALLLEVEL", value, &n));
    note(n);
    note(n && n < 32 ? value[0] : 0);
    note(MsiGetFeatureStateW(h, L"Main", &installed, &action));
    note(installed);
    note(action);
    installed = 77;
    action = 78;
    note(MsiGetComponentStateW(h, L"Documents", &installed, &action));
    note(installed);
    note(action);
    note(MsiEvaluateConditionW(h, L"&Main=3"));
    note(MsiEvaluateConditionW(h, L"$Documents=3"));
}
void start(void) {
    static W path[512], dir[512];
    static const W file[] = L"PrivateLevel.msi";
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
    cost(h);
    note(MsiSetInstallLevel(h, 2));
    snapshot(h);
    note(MsiSetFeatureStateA(h, "Main", 2));
    snapshot(h);
    note(MsiSetInstallLevel(h, 0));
    snapshot(h);
    note(MsiSetFeatureStateW(h, L"Main", 2));
    note(MsiSetFeatureStateW(h, L"Main", 3));
    snapshot(h);
    note(MsiSetFeatureStateA(h, "Missing", 3));
    note(MsiSetInstallLevel(h, -1));
    snapshot(h);
    CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 13);
    CHECK(!MsiCloseHandle(h) && DeleteFileW(file), 12);
    CoUninitialize();
    words[95] = used;
    D sent = 0;
    CHECK(WriteFile(GetStdHandle(-11), words, sizeof words, &sent, 0) && sent == sizeof words, 21);
    ExitProcess(0);
}
