// Compare margin adjustments to a fixed formatting rectangle. Retain the
// actual measurements because font and DPI settings can vary between hosts.
#include "../multiline/field.h"
enum { SetMargins = 0xd3, GetMargins = 0xd4 };
static void measure(void) {
    int box[4] = {0};
    note(msg(GetRect, 0, (Q)box));
    for (D i = 0; i < 4; i++)
        note(box[i]);
    note(msg(GetMargins, 0, 0));
    D point = msg(Pos, 0, 0);
    note((W)point);
    note(point >> 16);
    note(msg(LineIndex, 1, 0));
    note(msg(LineLength, 0, 0));
}
void start(void) {
    open_field(0x1040, 228, 126);
    CHECK(msg(SetText, 0, (Q)L"0000000000000000000000000000000000000000000000000000000000000000"),
          7);
    int a[4] = {4, 2, 119, 110}, b[4] = {12, 7, 154, 91};
    measure();
    msg(SetRectNP, 0, (Q)a);
    measure();
    msg(SetRect, 0, (Q)a);
    measure();
    msg(SetMargins, 3, 5 | (9 << 16));
    measure();
    msg(SetRect, 0, (Q)b);
    measure();
    msg(SetRectNP, 0, 0);
    measure();
    msg(SetMargins, 3, 0);
    measure();
    msg(SetRectNP, 0, (Q)b);
    measure();
    msg(SetRect, 0, 0);
    measure();
    notifications();
    done();
}
