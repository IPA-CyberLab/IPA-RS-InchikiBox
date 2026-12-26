#include "../childtree/api.h"
static void relatives(H h) {
    for (U i = 0; i <= 5; i++)
        note(number(GetWindow(h, i)));
    note(number(GetTopWindow(h)));
}
static void three(H root, H a, H b, H c) {
    H p = GetTopWindow(root);
    for (U i = 0; i < 4; i++) {
        note(number(p));
        if (p)
            p = GetWindow(p, 2);
    }
    note(number(GetWindow(a, 3)));
    note(number(GetWindow(b, 3)));
    note(number(GetWindow(c, 3)));
}
void start(void) {
    H r = start_tree(basic, basic);
    H a = item(r, 10), b = item(r, 20), c = item(r, 30), sub = item(b, 40);
    note(number(GetTopWindow(r)));
    note(number(GetWindow(r, 5)));
    relatives(a);
    relatives(b);
    relatives(c);
    relatives(sub);
    three(r, a, b, c);
    note(!!SetWindowPos(c, 0, 0, 0, 0, 0, 19));
    three(r, a, b, c);
    note(!!SetWindowPos(a, (H)1, 0, 0, 0, 0, 19));
    three(r, a, b, c);
    note(!!SetWindowPos(a, c, 0, 0, 0, 0, 19));
    three(r, a, b, c);
    note(!!SetWindowPos(b, 0, 0, 0, 0, 0, 19));
    three(r, a, b, c);
    note(!!DestroyWindow(b));
    note(number(GetTopWindow(r)));
    note(number(GetWindow(c, 2)));
    note(number(GetWindow(a, 3)));
    finish_tree(r);
}
