#include "../classes/api.h"
static Word second(H h, U m, Word w, Word l) {
    if (m == Detail)
        return w + l + 19;
    return DefWindowProcW(h, m, w, l);
}
static void check(H h, const W *name) {
    ClassEx info = {0};
    info.size = sizeof info;
    OBS(!!GetClassInfoExW(owner(), name, &info));
    note(info.style);
    note(info.proc == basic);
    note(info.proc == second);
    note(GetClassLongPtrW(h, ClassProc) == (Word)basic);
    note(GetClassLongPtrW(h, ClassProc) == (Word)second);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)basic);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)second);
    note(SendMessageW(h, Detail, 5, 3));
}
void start(void) {
    const W *name = L"Inchiki交換";
    W id = setup(name, basic, 0, 0);
    H h = make(ATOM(id));
    CHECK(h, 2);
    check(h, name);
    OBS(SetClassLongW(h, -26, 3));
    OBS(SetClassLongPtrW(h, ClassProc, (Word)second) == (Word)basic);
    check(h, name);
    CHECK(DestroyWindow(h), 3);
    h = make(name);
    CHECK(h, 4);
    check(h, name);
    OBS(SetClassLongPtrW(h, -26, 0));
    OBS(SetClassLongPtrW(h, ClassProc, (Word)basic) == (Word)second);
    check(h, name);
    CHECK(DestroyWindow(h), 5);
    h = make(name);
    CHECK(h, 6);
    check(h, name);
    OBS(SetClassLongW(h, -18, 17));
    OBS(SetClassLongPtrW(h, -20, 18));
    OBS(SetClassLongPtrW(h, -32, 19));
    OBS(SetClassLongW(h, -5, 3));
    note(GetClassLongW(h, -18));
    note(GetClassLongW(h, -20));
    note(GetClassLongW(h, -32) == id);
    CHECK(DestroyWindow(h), 7);
    done();
}
