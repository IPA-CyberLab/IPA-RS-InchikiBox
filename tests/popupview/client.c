#include "api.h"
static Q self, cookie = 0x7bbb6666cccddda1ULL;
static D visits, calls;
static Q handler(Q h, D msg, Q wp, Q lp) {
    if (msg == Probe || msg == Zero) {
        CHECK(h == self && wp == cookie && lp == 9, 3);
        ++calls;
        return msg == Probe ? wp + lp : 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static int visit(Q hwnd, Q param) {
    CHECK(param == cookie, 4);
    if (hwnd != self)
        return 1;
    if (++visits == 3) {
        SetLastError(Mark);
        return 0;
    }
    return 1;
}
void start(void) {
    self = create_popup(L"InchikiPopupView", handler);
    CHECK(EnumWindows(visit, cookie) && visits == 1, 5);
    EnumChildWindows(0, visit, cookie);
    CHECK(visits == 2, 6);
    SetLastError(0);
    CHECK(!EnumWindows(visit, cookie) && GetLastError() == Mark && visits == 3, 7);
    Q result = 123;
    CHECK(SendMessageTimeoutW(self, Probe, cookie, 9, 1, 0, &result) && result == cookie + 9, 8);
    CHECK(SendMessageTimeoutW(self, Zero, cookie, 9, 2, 200, &result) && !result, 9);
    CHECK(SendMessageTimeoutW(self, Zero, cookie, 9, 0, 1, 0) && calls == 3, 10);
    CHECK(DestroyWindow(self), 11);
    CHECK(EnumWindows(visit, cookie) && visits == 3, 12);
    if (private_profile()) {
        CHECK(!SendMessageTimeoutW(self, Probe, cookie, 9, 1, 20, &result) &&
                  GetLastError() == 1400,
              13);
        CHECK(!EnumWindows(0, 0) && GetLastError() == 87, 14);
    }
    append("enum=");
    number(visits);
    append(" timeout-calls=");
    number(calls);
    append(" zero=");
    number((D)result);
    finish(0);
}
