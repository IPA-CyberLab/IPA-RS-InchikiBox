#include "api.h"
static Word other(H h, U m, Word w, Word l) {
    if (m == Detail)
        return w + l + 23;
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    static Class c;
    H module = owner();
    c.name = L"Inchiki甲";
    c.instance = module;
    c.proc = basic;
    W first = RegisterClassW(&c);
    CHECK(first, 1);
    c.name = L"INCHIKI甲";
    OBS(!!RegisterClassW(&c));
    c.name = L"Inchiki乙";
    c.proc = other;
    W second = RegisterClassW(&c);
    CHECK(second, 2);
    note(first != second);
    Class info = {0};
    OBS(!!GetClassInfoW(module, L"inchiki甲", &info));
    note(info.proc == basic);
    OBS(!!GetClassInfoW(module, ATOM(second), &info));
    note(info.proc == other);
    OBS(!!GetClassInfoW(module, L"Inchiki丙", &info));
    OBS(!!GetClassInfoW(0, L"Inchiki乙", &info));
    H h = make(ATOM(second));
    CHECK(h, 3);
    note(SendMessageW(h, Detail, 12, 11));
    note(GetClassLongPtrW(h, -32) == second);
    note(FindWindowW(ATOM(second), L"隠し窓") == h);
    note(FindWindowW(ATOM(first), 0) == 0);
    OBS(!!UnregisterClassW(c.name, module));
    OBS(!!UnregisterClassW(ATOM(first), module));
    OBS(!!GetClassInfoW(module, ATOM(first), &info));
    OBS(!!UnregisterClassW(L"Inchiki甲", module));
    CHECK(DestroyWindow(h), 4);
    h = make(L"iNcHiKi乙");
    CHECK(h, 5);
    note(SendMessageW(h, Detail, 8, 9));
    CHECK(DestroyWindow(h), 6);
    OBS(!!UnregisterClassW(L"inchiki乙", module));
    OBS(!!GetClassInfoW(module, c.name, &info));
    OBS(!!make(c.name));
    OBS(!!RegisterClassW(&c));
    OBS(!!UnregisterClassW(c.name, module));
    done();
}
