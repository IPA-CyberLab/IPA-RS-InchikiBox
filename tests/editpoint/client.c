// Compare the boundary directly above, on and below each row's origin.
#include "../multiline/field.h"
static void check(D left, D top) {
    for (D i = 0; i < 4; i++) {
        D p = msg(Pos, i * 5 + 1, 0);
        int y = (short)(p >> 16);
        note((W)p > left);
        note(y < (int)top ? 0 : y == (int)top ? 1 : 2);
        for (int dy = -1; dy <= 1; dy++)
            note(msg(CharAt, 0, (W)p | ((D)(W)(y + dy) << 16)));
    }
}
void start(void) {
    open_field(0x1040, 228, 92);
    CHECK(msg(SetText, 0, (Q)L"ABC\r\nABC\r\nABC\r\nABC\r\nABC\r\nABC\r\nABC\r\nABC\r\nABC\r\nABC"),
          7);
    int rect[4] = {0};
    note(msg(GetRect, 0, (Q)rect));
    check(rect[0], rect[1]);
    msg(LineScroll, 0, 2);
    check(rect[0], rect[1]);
    msg(LineScroll, 0, ~0ull);
    check(rect[0], rect[1]);
    msg(SetSel, 0, 0);
    note(msg(ScrollCaret, 0, 0));
    note(msg(FirstVisible, 0, 0));
    check(rect[0], rect[1]);
    notifications();
    done();
}
