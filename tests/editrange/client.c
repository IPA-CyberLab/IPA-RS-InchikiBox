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
    limit(10);
    limit(0x7fffffff);
    limit(0x80000000);
    limit(0xffffffffu);
    limit(0);
    type('X');
    type(13);
    type('Y');
    limit(1);
    type('Z');
    msg(SetSel, 0, ~0ull);
    type('Z');
    limit(2);
    type(13);
    limit(3);
    type(13);
    type(13);
    limit(0);
    type('W');
    done();
}
