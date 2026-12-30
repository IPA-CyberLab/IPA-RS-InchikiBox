// All comparisons use the same font within one process.
#include "../multiline/field.h"
enum { SetTabs = 0xcb };
static int x(D at) {
    return (short)msg(Pos, at, 0);
}
static void observe(void) {
    int a = x(0), b = x(1), c = x(2), d = x(3);
    note(b > a);
    note(c > b);
    note(d > c);
    note(b - a == c - b);
    note(d - c == c - b);
    note(x(6) == b);
    note(x(7) == c);
    note((W)msg(CharAt, 0, msg(Pos, 2, 0)));
    snapshot();
}
void start(void) {
    open_field(0xc0, 416, 120);
    CHECK(msg(SetText, 0, (Q)L"\t\t\t\r\n\t\tX"), 7);
    observe();
    int base = x(1) - x(0);
    D spacing = 16;
    note(msg(SetTabs, 1, (Q)&spacing));
    int half = x(1) - x(0);
    note(half < base);
    note(base == 2 * half);
    spacing = 8;
    observe();
    D list[] = {16, 40, 56, 64};
    note(msg(SetTabs, COUNT(list), (Q)list));
    list[0] = 7;
    observe();
    note(x(1) - x(0) == half);
    note(x(2) - x(1) > half);
    note(msg(SetTabs, 0, 0));
    observe();
    note(x(1) - x(0) == base);
    notifications();
    done();
}
