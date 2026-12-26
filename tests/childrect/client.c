#include "../childtree/api.h"
static void box(H w) {
    Rect b;
    CHECK(GetWindowRect(w, &b), 4);
    note(b.x);
    note(b.y);
    note(b.right);
    note(b.bottom);
    CHECK(GetClientRect(w, &b), 5);
    note(b.x);
    note(b.y);
    note(b.right);
    note(b.bottom);
}
static void map(H a, H b) {
    Point p[] = {{0, 0}, {-7, -6}};
    note(MapWindowPoints(a, b, p, 2));
    note(p[0].x);
    note(p[0].y);
    note(p[1].x);
    note(p[1].y);
}
void start(void) {
    H r = start_tree(basic, basic);
    H a = add(r, 1, L"内側", 11, 12, 84, 52, 0, 0);
    H b = add(a, 2, L"階層", -2, 4, 36, 28, 0, 0);
    H c = add(r, 3, L"横", 48, -6, 41, 20, 0, 0);
    box(r);
    box(a);
    box(b);
    box(c);
    map(b, r);
    map(r, b);
    map(a, b);
    map(b, c);
    map(b, 0);
    map(0, b);
    Point p = {7, -2};
    CHECK(ClientToScreen(b, &p), 6);
    note(p.x);
    note(p.y);
    CHECK(ScreenToClient(c, &p), 7);
    note(p.x);
    note(p.y);
    CHECK(MoveWindow(r, 22, 18, 128, 72, 0), 8);
    box(b);
    CHECK(MoveWindow(a, 9, 5, 80, 40, 0), 9);
    box(a);
    box(b);
    finish_tree(r);
}
