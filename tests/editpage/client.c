// Geometry is relative to the application-selected font and formatting
// rectangle. Record relationships that do not require the Windows font.
#include "../multiline/field.h"
typedef struct {
    int l, t, r, b;
} Rect;
static void viewport(void) {
    Rect r = {0};
    msg(GetRect, 0, (Q)&r);
    note(r.r > r.l && r.b > r.t);
    note(msg(FirstVisible, 0, 0));
    note(msg(CountLines, 0, 0));
}
static void position(D i) {
    D pos = msg(Pos, i, 0);
    note(pos != 0xffffffffu);
    D index = msg(CharAt, 0, pos);
    note((W)index);
    note((W)(index >> 16));
}
void start(void) {
    open_field(0x1040, 228, 92);
    CHECK(msg(SetText, 0,
              (Q)L"One\r\nTwo\r\nABC\r\nFour\r\nFive\r\nSix\r\n7\r\n8\r\n9\r\n10\r\n11\r\n12"),
          7);
    snapshot();
    viewport();
    position(0);
    position(1);
    position(5);
    position(11);
    note((D)msg(Pos, msg(Length, 0, 0), 0));
    note((D)msg(CharAt, 0, ~0ull));
    note(msg(LineScroll, 0, 2));
    viewport();
    position(11);
    note(msg(LineScroll, 0, ~0ull));
    viewport();
    note(msg(LineScroll, 0, -40ll));
    viewport();
    msg(SetSel, msg(Length, 0, 0), msg(Length, 0, 0));
    note(msg(ScrollCaret, 0, 0));
    note(msg(FirstVisible, 0, 0) > 0);
    note(msg(LineFrom, ~0ull, 0));
    msg(SetSel, 0, 0);
    note(msg(ScrollCaret, 0, 0));
    viewport();
    notifications();
    // Soft wrapping must never insert bytes into the underlying string.
    CHECK(msg(SetText, 0, (Q)L"abc 123 def 456 abc 123 def 456 abc 123 def 456 abc 123 def 456"),
          8);
    D original = msg(Length, 0, 0);
    D lines = msg(CountLines, 0, 0);
    note(lines > 1);
    Rect r = {2, 2, 80, 75};
    msg(SetRectNP, 0, (Q)&r);
    D short_lines = msg(CountLines, 0, 0);
    note(short_lines > lines);
    note(msg(Length, 0, 0) == original);
    D previous = 0;
    int consistent = 1;
    for (D i = 0; i < short_lines; i++) {
        D start = msg(LineIndex, i, 0);
        D width = msg(LineLength, start, 0);
        if (start != previous || !width || msg(LineFrom, start, 0) != i)
            consistent = 0;
        previous = start + width;
    }
    note(consistent);
    note(previous == original);
    msg(SetRect, 0, 0);
    note(msg(CountLines, 0, 0) == lines);
    note(msg(Length, 0, 0) == original);
    notifications();
    done();
}
