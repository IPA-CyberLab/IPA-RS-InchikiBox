#include "../childfocus/api.h"
static void check(H a, H b, H c) {
    dirty(a);
    dirty(b);
    dirty(c);
}
void start(void) {
    H r = start_tree(basic, basic), a = shown(r, 10);
    H g = add(a, 20, L"部分", 10, 8, 24, 21, Visible, 0);
    static const Rect far = {56, 10, 112, 45}, inside = {16, 14, 20, 18}, cross = {2, 3, 43, 28},
                      hole = {7, 6, 19, 16};
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(g);
    CHECK(InvalidateRect(r, &far, 1), 9);
    check(r, a, g);
    reset_view(r);
    CHECK(InvalidateRect(r, &inside, 0), 10);
    check(r, a, g);
    reset_view(r);
    CHECK(InvalidateRect(r, &cross, 1), 11);
    check(r, a, g);
    CHECK(ValidateRect(r, 0), 12);
    check(r, a, g);
    reset_view(r);
    CHECK(InvalidateRect(a, &hole, 0), 13);
    check(r, a, g);
    CHECK(ValidateRect(a, &hole), 14);
    check(r, a, g);
    finish_tree(r);
}
