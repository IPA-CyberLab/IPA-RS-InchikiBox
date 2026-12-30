// Compare placement and materialization of the first boundary using
// the same length of text before and after the delimiter.
#include "../multiline/field.h"
static W data[128];
static D edge;
static void begin(W unit) {
    open_field(0x1040, 120, 128);
    for (D i = 0; i < 96; i++)
        data[i] = unit;
    CHECK(msg(SetText, 0, (Q)data), 7);
    edge = msg(LineIndex, 1, 0);
    CHECK(edge >= 7 && edge < 64, 8);
}
static void try_break(W unit, D back, const W *marks) {
    D position = edge - back;
    for (D i = 0; i < 96; i++)
        data[i] = unit;
    for (D i = 0; marks[i]; i++)
        data[position + i] = marks[i];
    CHECK(msg(SetText, 0, (Q)data), 9);
    D cut = msg(LineIndex, 1, 0);
    note(cut - position);
    note(msg(LineLength, 0, 0) - position);
    note(msg(LineIndex, 2, 0) - cut);
    msg(FmtLines, 1, 0);
    note(msg(LineIndex, 1, 0) - position);
    msg(FmtLines, 0, 0);
    note(msg(LineIndex, 1, 0) - position);
    note(msg(Length, 0, 0));
}
