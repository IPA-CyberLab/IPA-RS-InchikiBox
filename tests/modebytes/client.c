// Isolate dmSize in the two ABIs. Report the public structure layout,
// never the device strings, driver data or the actual display geometry.
#include "../modeshape/display.h"
static void field(D value) {
    append(",");
    number(value);
}
static void probe(D kind) {
    a.size = sizeof a;
    a.extra = 0;
    w.size = sizeof w;
    w.extra = 0;
    int left, right;
    if (!kind) {
        left = EnumDisplaySettingsA(0, -1, &a);
        right = EnumDisplaySettingsW(0, -1, &w);
    } else {
        D index = kind == 1 ? -1 : kind == 2 ? -2 : 0;
        left = EnumDisplaySettingsExA(adapterA.name, index, &a, 0);
        right = EnumDisplaySettingsExW(adapterW.name, index, &w, 0);
    }
    append("/");
    number(!!left);
    field(left ? a.size : 0);
    field(left ? a.extra : 0);
    field(left ? a.spec : 0);
    field(left ? a.fields : 0);
    field(!!right);
    field(right ? w.size : 0);
    field(right ? w.extra : 0);
    field(right ? w.spec : 0);
    field(right ? w.fields : 0);
}
void start(void) {
    adapterA.size = sizeof adapterA;
    adapterW.size = sizeof adapterW;
    monitorA.size = sizeof monitorA;
    monitorW.size = sizeof monitorW;
    int adapter = EnumDisplayDevicesA(0, 0, &adapterA, 0) &&
                  EnumDisplayDevicesW(0, 0, &adapterW, 0) && same(adapterA.name, adapterW.name);
    number(!!adapter);
    field(adapter && EnumDisplayDevicesA(adapterA.name, 0, &monitorA, 0) &&
          EnumDisplayDevicesW(adapterW.name, 0, &monitorW, 0) &&
          same(monitorA.name, monitorW.name));
    for (D i = 0; i < 4; ++i)
        probe(i);
    finish(0);
}
