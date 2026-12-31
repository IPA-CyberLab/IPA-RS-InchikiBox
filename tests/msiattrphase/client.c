// Change the defaults of an authored MSI in an isolated session.
// No execution sequence, external source, deployment or service request.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
#include "../msipkg/probedone.h"
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetFeatureAttributesW(D, const W *, D);
API D MsiSetFeatureAttributesA(D, const char *, D);
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API D MsiSetInternalUI(D, void *);
API D MsiGetLastErrorRecord(void);
typedef D (*ValidW)(D, const W *, D *);
typedef D (*ValidA)(D, const char *, D *);
static D h;
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static void report(D status) {
    D flags = 900;
    field(status);
    field(MsiGetFeatureInfoW(h, L"Main", &flags, 0, 0, 0, 0));
    field(flags);
}
static void state(int component) {
    int before = -7, selected = -7;
    field(component ? MsiGetComponentStateW(h, L"Documents", &before, &selected)
                    : MsiGetFeatureStateW(h, L"Main", &before, &selected));
    field(before + 8);
    field(selected + 8);
}
static void valid(void) {
    Q mod = GetModuleHandleW(L"msi.dll");
    CHECK(mod, 13);
    Q w = GetProcAddress(mod, "MsiGetFeatureValidStatesW");
    Q a = GetProcAddress(mod, "MsiGetFeatureValidStatesA");
    D err = GetLastError(), wi = 0, ai = 0;
    for (D i = 1; i <= 512; ++i) {
        Q ptr = GetProcAddress(mod, (const char *)(Q)i);
        if (ptr && ptr == w)
            wi = wi ? 65535 : i;
        if (ptr && ptr == a)
            ai = ai ? 65535 : i;
    }
    field(wi);
    field(ai);
    if (!w || !a) {
        field(err);
        return;
    }
    D flags = 700;
    field(((ValidW)w)(h, L"Main", &flags));
    field(flags);
    flags = 701;
    field(((ValidA)a)(h, "Main", &flags));
    field(flags);
    flags = 702;
    field(((ValidW)w)(h, L"Other", &flags));
    field(flags);
    D r = MsiGetLastErrorRecord();
    field(r ? (D)MsiRecordGetInteger(r, 1) : 0);
    CHECK(!r || !MsiCloseHandle(r), 14);
}
// One cost cycle in a fresh process for each choice. The parent in
// the reference harness owns the disposable MSI after process exit.
void start(void) {
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        end++;
    CHECK(end >= 7 && cmd[end - 1] >= '0' && cmd[end - 1] <= '9', 1);
    unsigned step = cmd[end - 1] - '0';
    W suffix[] = L" test0", owner[] = L" parent0";
    suffix[5] += step;
    owner[7] += step;
    int parent = end >= 8 && same(cmd + end - 8, owner);
    CHECK(parent || same(cmd + end - 6, suffix), 2);
    field(step);
    CHECK(!CoInitializeEx(0, 2), 8);
    static const W file[] = L"PrivateAttributes.msi";
    static W path[512], dir[512];
    create(file, package, sizeof(package));
    W *base = 0;
    D size = GetFullPathNameW(file, 512, path, &base);
    CHECK(size && size < 512 && base && base > path && base < path + size, 9);
    for (D i = 0; path + i < base; ++i)
        dir[i] = path[i];
    D ui = MsiSetInternalUI(2, 0);
    CHECK(!MsiOpenPackageExW(path, step == 6 || step == 7 ? 0 : 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    report(step == 1 || step == 5 ? MsiSetFeatureAttributesA(h, "Main", 17) : 0);
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 15);
    D result = 0;
    if (step == 2 || step == 5 || step == 7 || step == 9)
        result = MsiSetFeatureAttributesW(h, L"Main", 17);
    if (step == 4)
        result = MsiSetFeatureAttributesW(h, L"Main", 33);
    if (step == 8)
        result = MsiSetFeatureAttributesW(h, L"Other", 1);
    report(result);
    CHECK(!MsiDoActionW(h, L"FileCost"), 16);
    report(step == 3   ? MsiSetFeatureAttributesA(h, "Main", 17)
           : step == 9 ? MsiSetFeatureAttributesW(h, L"Main", 1)
                       : 0);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 17);
    report(0);
    state(0);
    state(1);
    valid();
    D closed = MsiCloseHandle(h);
    MsiSetInternalUI(ui, 0);
    if (!parent)
        finish_probe(file, closed);
    CoUninitialize();
    finish(closed ? 10000 + closed : 0);
}
