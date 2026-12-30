// The number of digits that fit depends on the font. Express subsequent
// line positions relative to the first wrap of an all-digit paragraph.
#include "../multiline/field.h"
static W text[128];
static D edge;
static void measure(const W *cut) {
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    for (D i = 0; cut[i]; ++i)
        text[edge + i] = cut[i];
    CHECK(msg(SetText, 0, (Q)text), 7);
    note(msg(LineIndex, 1, 0) - edge);
    note(msg(LineLength, 0, 0) - edge);
    note(msg(LineFrom, edge, 0));
    note(msg(LineFrom, edge + 1, 0));
    note(msg(LineFrom, edge + 2, 0));
    msg(FmtLines, 1, 0);
    note(msg(LineIndex, 1, 0) - edge);
    note(msg(LineLength, 0, 0) - edge);
    note(msg(LineFrom, edge + 2, 0));
    msg(FmtLines, 0, 0);
    note(msg(Length, 0, 0));
    note(msg(LineIndex, 1, 0) - edge);
}
void start(void) {
    open_field(0x1040, 120, 130);
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    CHECK(msg(SetText, 0, (Q)text), 8);
    edge = msg(LineIndex, 1, 0);
    CHECK(edge > 2 && edge < 85, 9);
    measure(L" ");
    measure(L"  ");
    measure(L"\r");
    measure(L"\rZ\r\n");
    measure(L"\n");
    measure(L"\t");
    measure(L"\r\n");
    measure(L"\r\r\n");
    measure(L"-");
    notifications();
    done();
}
