#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 4; i <= 9; i++) {
        H c = ctrl(p, i + 10, L"static", L"色", i);
        Rect r;
        CHECK(GetClientRect(c, &r), 5);
        bounds(&r);
        CHECK(GetWindowRect(c, &r), 6);
        bounds(&r);
        note(style(c));
        note(GetWindowLongW(c, -20));
        note(number(GetParent(c)));
    }
    finish_tree(p);
}
