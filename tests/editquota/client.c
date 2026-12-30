// Exercise ordinary document limits and line breaks within a small selection.
#include "../multiline/field.h"
static void limit(D n) {
    note(msg(Limit, n, 0));
    note(msg(GetLimit, 0, 0));
}
static void type(D ch) {
    msg(Character, ch, 0);
    snapshot();
    notifications();
}
void start(void) {
    open_field(0x1040, 244, 114);
    note(msg(GetLimit, 0, 0));
    limit(64);
    CHECK(msg(SetText, 0, (Q)L"ABCD"), 10);
    msg(SetSel, 4, 4);
    limit(8);
    type('X');
    type(13);
    type('Y');
    type('Z');
    msg(SetSel, 0, 2);
    type('Z');
    limit(9);
    type(13);
    type(13);
    limit(16);
    type('W');
    type(13);
    type('V');
    done();
}
