// Which layout changes reuse row boundaries? Use two different rectangles,
// independently set the left and right margins and request font defaults.
#include "../multiline/field.h"
enum { SetMargins = 0xd3, GetMargins = 0xd4 };
static const W text[] = L"0000000000000000000000000000000000000000000000000000000000000000";
static void measure(void) {
    int box[4] = {0};
    msg(GetRect, 0, (Q)box);
    note(box[0]);
    note(box[2]);
    note(msg(GetMargins, 0, 0));
    note((W)msg(Pos, 0, 0));
    note(msg(LineIndex, 1, 0));
    note(msg(CountLines, 0, 0));
}
void start(void) {
    open_field(0x1040, 228, 126);
    CHECK(msg(SetText, 0, (Q)text), 7);
    measure();
    msg(SetMargins, 1, 16);
    measure();
    msg(SetMargins, 2, 16 << 16);
    measure();
    msg(SetSel, 1, 10);
    measure();
    CHECK(msg(SetText, 0, (Q)text), 8);
    measure();
    msg(SetMargins, 3, 0xffffffffu);
    measure();
    CHECK(msg(SetText, 0, (Q)text), 9);
    measure();
    int box[4] = {12, 7, 154, 91};
    msg(SetMargins, 3, 8 | (8 << 16));
    measure();
    msg(SetRect, 0, (Q)box);
    measure();
    msg(SetMargins, 1, 4);
    measure();
    msg(SetMargins, 2, 16 << 16);
    measure();
    CHECK(msg(SetText, 0, (Q)text), 10);
    measure();
    msg(SetRectNP, 0, 0);
    measure();
    msg(SetMargins, 3, 0);
    measure();
    msg(SetRect, 0, 0);
    measure();
    notifications();
    done();
}
