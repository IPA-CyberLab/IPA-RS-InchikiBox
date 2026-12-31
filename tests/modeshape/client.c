// Record relationships between the caller's APIs, not actual adapter,
// monitor names, identifiers, dimensions or display settings.
#include "display.h"
static void field(int yes) {
    if (pos)
        append(",");
    number(!!yes);
}
void start(void) {
    adapterA.size = sizeof adapterA;
    adapterW.size = sizeof adapterW;
    monitorA.size = sizeof monitorA;
    monitorW.size = sizeof monitorW;
    int left = EnumDisplayDevicesA(0, 0, &adapterA, 0);
    int right = EnumDisplayDevicesW(0, 0, &adapterW, 0);
    field(left && right && same(adapterA.name, adapterW.name));
    field(left && right && adapterA.state == adapterW.state);
    field(left && right && EnumDisplayDevicesA(adapterA.name, 0, &monitorA, 0) &&
          EnumDisplayDevicesW(adapterW.name, 0, &monitorW, 0) &&
          same(monitorA.name, monitorW.name));
    a.size = sizeof a;
    w.size = sizeof w;
    int current = EnumDisplaySettingsA(0, -1, &a) && EnumDisplaySettingsW(0, -1, &w);
    field(current);
    field(current && w.bits == a.bits && w.width == a.width && w.height == a.height &&
          w.frequency == a.frequency && w.flags == a.flags);
    field(current && (w.fields & 0x7c0000) == 0x7c0000 && w.fields == a.fields);
    field(current && w.size == sizeof w && a.size == sizeof a);
    Q dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    field(GetDeviceCaps(dc, 2) == 1);
    field(GetDeviceCaps(dc, 8) == GetSystemMetrics(0));
    field(GetDeviceCaps(dc, 10) == GetSystemMetrics(1));
    field(GetDeviceCaps(dc, 88) == GetDeviceCaps(dc, 90) && GetDeviceCaps(dc, 90) > 0);
    field(GetDeviceCaps(dc, 12) == 32 && GetDeviceCaps(dc, 14) == 1 && GetDeviceCaps(dc, 24) == -1);
    field(current && (D)GetDeviceCaps(dc, 118) == w.width && (D)GetDeviceCaps(dc, 117) == w.height);
    CHECK(DeleteDC(dc), 2);
    a.size = sizeof a;
    a.extra = 0;
    w.size = sizeof w;
    w.extra = 0;
    field(left && right && EnumDisplaySettingsExA(adapterA.name, 0, &a, 0) &&
          EnumDisplaySettingsExW(adapterW.name, 0, &w, 0) && a.width == w.width &&
          a.height == w.height && a.bits == w.bits);
    finish(0);
}
