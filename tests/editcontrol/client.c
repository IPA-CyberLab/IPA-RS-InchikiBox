// A control character on either side of the first overflow may stay
// within a line even when the same text would otherwise wrap.
#include "../multiline/field.h"
static W text[128];
static D edge;
static void examine(const W *s, int distance) {
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    D start = edge + distance;
    for (D i = 0; s[i]; i++)
        text[start + i] = s[i];
    CHECK(msg(SetText, 0, (Q)text), 7);
    note(msg(LineIndex, 1, 0) - edge);
    note(msg(LineLength, 0, 0) - edge);
    note(msg(LineIndex, 2, 0) - 2 * edge);
    msg(FmtLines, 1, 0);
    note(msg(LineIndex, 1, 0) - edge);
    note(msg(LineLength, 0, 0) - edge);
    msg(FmtLines, 0, 0);
    note(msg(LineIndex, 1, 0) - edge);
}
void start(void) {
    open_field(0x1040, 120, 130);
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    CHECK(msg(SetText, 0, (Q)text), 8);
    edge = msg(LineIndex, 1, 0);
    CHECK(edge >= 5 && edge < 40, 9);
    examine(L"\r", -2);
    examine(L"\r", -1);
    examine(L"\r", 0);
    examine(L"\r", 1);
    examine(L"\r ", 0);
    examine(L"\r\r", 0);
    examine(L"\r\t", 0);
    examine(L"\r\n\n", 0);
    examine(L"\n", -2);
    examine(L"\n", -1);
    examine(L"\n", 0);
    examine(L"\n", 1);
    examine(L"\n\n", 0);
    examine(L"\n\n", -1);
    examine(L"\n\r\n", 0);
    notifications();
    done();
}
