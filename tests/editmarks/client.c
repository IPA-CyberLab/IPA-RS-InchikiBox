// Compare soft-break positions to this window's original wrapping.
// Line widths and glyph sizes may differ across Windows fonts.
#include "../multiline/field.h"
static const W original[] = L"alpha beta 123 abcdefghijklmnop qrs\r\nNew line";
static D first, count;
static void report(void) {
    W text[256];
    D n = msg(GetText, COUNT(text), (Q)text);
    CHECK(n < COUNT(text) && !text[n], 7);
    D at = 0, soft = 0;
    for (D i = 2; i < n; ++i)
        if (text[i - 2] == 13 && text[i - 1] == 13 && text[i] == 10) {
            if (!soft)
                at = i - 2;
            ++soft;
        }
    if (!count) {
        first = at;
        count = soft;
    }
    note(!!soft);
    note(soft == count);
    note(at == first);
    note(at == first + 3);
    note(msg(CountLines, 0, 0) == soft + 2);
    note(msg(Length, 0, 0) == n);
    note(n - 3 * soft);
    note(msg(GetSel, 0, 0));
}
void start(void) {
    open_field(0x1040, 120, 126);
    CHECK(msg(SetText, 0, (Q)original), 8);
    msg(FmtLines, 1, 0);
    report();
    msg(SetSel, 1, 1);
    msg(Replace, 1, (Q)L"abc");
    report();
    msg(Undo, 0, 0);
    report();
    msg(Undo, 0, 0);
    report();
    msg(FmtLines, 0, 0);
    report();
    msg(FmtLines, 1, 0);
    report();
    CHECK(msg(SetText, 0, (Q)original), 9);
    report();
    msg(FmtLines, 1, 0);
    report();
    int narrow[] = {4, 2, 48, 114};
    msg(SetRectNP, 0, (Q)narrow);
    report();
    msg(SetRect, 0, (Q)narrow);
    report();
    msg(FmtLines, 1, 0);
    report();
    notifications();
    done();
}
