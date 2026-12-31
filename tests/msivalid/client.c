// Compare observations taken at different stages of one cost cycle.
// No execution sequence, external source, deployment or service request.
#include "../msilevel/api.h"
#include "../msipkg/report.h"
#include <fixture.h>
#include "../msipkg/probedone.h"
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetFeatureAttributesW(D, const W *, D);
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API D MsiSetInternalUI(D, void *);
API D MsiGetFeatureValidStatesW(D, const W *, D *);
API D MsiGetFeatureValidStatesA(D, const char *, D *);
static D h;
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
// 9999 denotes an omitted query. An unchanged output word is 900.
static void info(int execute) {
    D flags = 900;
    field(execute ? MsiGetFeatureInfoW(h, L"Main", &flags, 0, 0, 0, 0) : 9999);
    field(flags);
}
static void valid(int execute, int wide) {
    D flags = 900;
    field(!execute ? 9999
          : wide   ? MsiGetFeatureValidStatesW(h, L"Main", &flags)
                   : MsiGetFeatureValidStatesA(h, "Main", &flags));
    field(flags);
}
static void state(int component) {
    int before = -7, selected = -7;
    field(component ? MsiGetComponentStateW(h, L"Documents", &before, &selected)
                    : MsiGetFeatureStateW(h, L"Main", &before, &selected));
    field(before + 8);
    field(selected + 8);
}
// Additional checks on the runtime's read-only mount only. Both
// features are local-only; the parent also forbids the absent choice.
static void mounted(void) {
    CHECK(!MsiOpenPackageExW(L"D:\\Package.msi", 1, &h), 31);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 32);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"off"), 33);
    cost(h);
    D mask = 0;
    CHECK(!MsiGetFeatureValidStatesW(h, L"Main", &mask) && mask == 8, 34);
    CHECK(!MsiGetFeatureValidStatesA(h, "Extras", &mask) && mask == 12, 35);
    CHECK(MsiGetFeatureValidStatesW(h, L"Other", &mask) == 1606 && mask == 12, 36);
    CHECK(MsiGetFeatureValidStatesW(h, L"Main", 0) == 87, 37);
    CHECK(MsiGetFeatureValidStatesA(h, 0, &mask) == 87 && mask == 12, 38);
    CHECK(!MsiCloseHandle(h), 39);
    CHECK(MsiGetFeatureValidStatesA(h, "Main", &mask) == 6 && mask == 12, 40);
    CoUninitialize();
    ExitProcess(0);
}
// One cost cycle in a fresh process for each choice. The parent in
// the reference harness owns the disposable MSI after process exit.
void start(void) {
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        end++;
    if (end >= 8 && same(cmd + end - 8, L" private")) {
        CHECK(!CoInitializeEx(0, 2), 8);
        mounted();
    }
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
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", dir), 11);
    info(step == 1 || step == 9);
    field(step == 8 || step == 9 ? MsiSetFeatureAttributesW(h, L"Main", 17) : 9999);
    info(step == 9);
    valid(step == 5, 1);
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 15);
    field(step == 6 || step == 7 ? MsiSetFeatureAttributesW(h, L"Main", 17) : 9999);
    info(step == 2 || step == 7);
    valid(step == 5 || step == 6, 0);
    CHECK(!MsiDoActionW(h, L"FileCost"), 16);
    info(step == 3);
    valid(step == 5, 1);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 17);
    info(step == 4);
    state(0);
    state(1);
    valid(1, 1);
    valid(1, 0);
    info(1);
    D closed = MsiCloseHandle(h);
    MsiSetInternalUI(ui, 0);
    if (!parent)
        finish_probe(file, closed);
    CoUninitialize();
    finish(closed ? 10000 + closed : 0);
}
