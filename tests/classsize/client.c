#include "../classes/api.h"
static void one(U size, int cbclass, int cbwindow) {
    static ClassEx c;
    c.size = size;
    c.classBytes = cbclass;
    c.windowBytes = cbwindow;
    c.instance = owner();
    c.proc = basic;
    c.name = L"Inchiki寸法";
    SetLastError(MARK);
    W id = RegisterClassExW(&c);
    note(!!id);
    note(GetLastError());
    ClassEx info = {0};
    info.size = sizeof info;
    OBS(!!GetClassInfoExW(c.instance, c.name, &info));
    note(info.classBytes);
    note(info.windowBytes);
    if (id)
        CHECK(UnregisterClassW(c.name, c.instance), 2);
}
void start(void) {
    one(80, 0, 0);
    one(0, 0, 0);
    one(1, 0, 0);
    one(72, 0, 0);
    one(79, 0, 0);
    one(81, 0, 0);
    one(80, -1, 0);
    one(80, 0, -1);
    one(80, 1, 3);
    one(80, 5, 7);
    one(80, 11, 15);
    one(80, 64, 64);
    one(80, 160, 127);
    done();
}
