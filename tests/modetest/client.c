// Additional checks for our configured station. None of these names or
// error expectations are required of an unrelated Windows machine.
#include "../modeshape/display.h"
API D GetLastError(void);
static int mode(D x, D y, D suffix, D fields) {
    return a.size == 124 + suffix && w.size == 188 + suffix && !a.extra && !w.extra &&
           a.fields == fields && w.fields == fields && a.width == x && w.width == x &&
           a.height == y && w.height == y && !a.x && !w.x && !a.y && !w.y && !a.orientation &&
           !w.orientation && a.bits == 32 && w.bits == 32 && a.frequency == 0 && w.frequency == 0 &&
           !a.flags && !w.flags && same(adapterA.name, w.name) && same(a.name, adapterW.name);
}
void start(void) {
    D x = GetSystemMetrics(0), y = GetSystemMetrics(1);
    adapterA.size = sizeof adapterA;
    adapterW.size = sizeof adapterW;
    monitorA.size = sizeof monitorA;
    monitorW.size = sizeof monitorW;
    CHECK(!EnumDisplayDevicesA(0, 0, 0, 0) && GetLastError() == 87, 1);
    CHECK(!EnumDisplayDevicesW(0, 0, &adapterW, 1) && GetLastError() == 50, 2);
    CHECK(EnumDisplayDevicesA(0, 0, &adapterA, 0) && EnumDisplayDevicesW(0, 0, &adapterW, 0), 3);
    CHECK(adapterA.state == 5 && adapterW.state == 5 && same(adapterA.name, adapterW.name), 4);
    CHECK(EnumDisplayDevicesA(adapterA.name, 0, &monitorA, 0) &&
              EnumDisplayDevicesW(adapterW.name, 0, &monitorW, 0),
          5);
    CHECK(monitorA.state == 1 && monitorW.state == 1 && same(monitorA.name, monitorW.name) &&
              !same(monitorA.name, adapterW.name),
          6);
    CHECK(!EnumDisplayDevicesA(adapterA.name, 1, &monitorA, 0) &&
              !EnumDisplayDevicesW(0, 1, &adapterW, 0) && monitorA.state == 1 &&
              adapterW.state == 5,
          7);
    CHECK(!EnumDisplayDevicesA("test", 0, &monitorA, 0), 8);
    adapterA.size--;
    CHECK(!EnumDisplayDevicesA(0, 0, &adapterA, 0) && GetLastError() == 87, 9);
    CHECK(!EnumDisplaySettingsW(0, -1, &w) && GetLastError() == 87, 10);
    a.size = sizeof a;
    w.size = sizeof w;
    a.suffix[0] = w.suffix[7] = 0xfedcab98;
    CHECK(EnumDisplaySettingsA(0, -1, &a) && EnumDisplaySettingsW(0, -2, &w) &&
              mode(x, y, 0, 0x207c00a0) && a.suffix[0] == 0xfedcab98 && w.suffix[7] == 0xfedcab98,
          11);
    a.width = w.width = 0;
    CHECK(EnumDisplaySettingsExA("\\\\.\\display1", 0, &a, 2) &&
              EnumDisplaySettingsExW(adapterW.name, 0, &w, 4) && mode(x, y, 0, 0x7c0080) &&
              a.suffix[0] == 0xfedcab98 && w.suffix[7] == 0xfedcab98,
          12);
    a.size = sizeof a;
    w.size = sizeof w;
    CHECK(EnumDisplaySettingsExA(0, -2, &a, 0) && EnumDisplaySettingsExW(0, -1, &w, 0) &&
              mode(x, y, 32, 0x207c00a0) && !a.suffix[0] && !w.suffix[7],
          24);
    a.size = 123;
    w.size = 221;
    CHECK(!EnumDisplaySettingsA(0, -1, &a) && GetLastError() == 87 &&
              !EnumDisplaySettingsExW(0, -1, &w, 0) && GetLastError() == 87,
          25);
    a.size = sizeof a;
    w.size = sizeof w;
    w.width = a.width = 71;
    CHECK(!EnumDisplaySettingsA(0, 1, &a) && !EnumDisplaySettingsW(0, -3, &w), 13);
    CHECK(!EnumDisplaySettingsA(monitorA.name, -1, &a) &&
              !EnumDisplaySettingsExW(L"\\\\.\\DISPLAY11", -1, &w, 0),
          14);
    CHECK(!EnumDisplaySettingsExW(0, -1, &w, 8) && GetLastError() == 50, 15);
    a.extra = 1;
    CHECK(!EnumDisplaySettingsA(0, -1, &a) && GetLastError() == 50, 16);
    CHECK(a.width == 71 && w.width == 71, 17);
    Q dc = CreateCompatibleDC(0), peer = CreateCompatibleDC(dc);
    CHECK(dc && peer && DeleteDC(dc), 18);
    CHECK(!GetDeviceCaps(dc, 8) && GetLastError() == 6, 19);
    CHECK(GetDeviceCaps(peer, 2) == 1 && GetDeviceCaps(peer, 8) == (int)x &&
              GetDeviceCaps(peer, 10) == (int)y && GetDeviceCaps(peer, 12) == 32 &&
              GetDeviceCaps(peer, 14) == 1 && GetDeviceCaps(peer, 24) == -1 &&
              GetDeviceCaps(peer, 88) == 96 && GetDeviceCaps(peer, 90) == 96,
          20);
    CHECK(GetDeviceCaps(peer, 116) == 0 && GetDeviceCaps(peer, 118) == (int)x &&
              GetDeviceCaps(peer, 117) == (int)y,
          21);
    CHECK(!GetDeviceCaps(peer, 9999) && GetLastError() == 50, 22);
    CHECK(DeleteDC(peer), 23);
    number(x);
    append("x");
    number(y);
    finish(0);
}
