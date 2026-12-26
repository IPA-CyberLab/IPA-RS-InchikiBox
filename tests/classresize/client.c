#include "../classes/api.h"
static void fields(H h, const W *name) {
    Class out = {0};
    OBS(!!GetClassInfoW(owner(), name, &out));
    note(out.classBytes);
    note(out.windowBytes);
    OBS(GetClassLongW(h, -20));
    OBS(GetClassLongW(h, -18));
    OBS(GetWindowLongW(h, 0));
    OBS(GetWindowLongW(h, 4));
    OBS(GetWindowLongW(h, 8));
    OBS(GetWindowLongW(h, 12));
    OBS(GetClassLongW(h, 0));
}
void start(void) {
    const W *name = L"Inchiki割当";
    setup(name, basic, 4, 4);
    H h = make(name);
    CHECK(h, 2);
    OBS(SetWindowLongW(h, 0, 777));
    OBS(SetClassLongW(h, 0, 555));
    fields(h, name);
    OBS(SetClassLongPtrW(h, -18, 16));
    OBS(SetClassLongW(h, -20, 16));
    fields(h, name);
    CHECK(DestroyWindow(h), 3);
    h = make(name);
    CHECK(h, 4);
    fields(h, name);
    OBS(SetWindowLongW(h, 8, 222));
    OBS(SetClassLongW(h, -18, 4));
    fields(h, name);
    CHECK(DestroyWindow(h), 5);
    done();
}
